#!/usr/bin/env python3
"""Generate AutoIot task/server tables and application callback skeletons."""

import argparse
import json
import re
import sys
from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_CONFIG = PROJECT_ROOT / "config" / "task_codegen.json"
DEFAULT_OUTPUT = PROJECT_ROOT / "generated"
MAX_UINT32 = 0xFFFFFFFF
MAX_TASKS_PER_SERVER = 16
NAME_PATTERN = re.compile(r"^[a-z][a-z0-9_]*$")
SYMBOL_PATTERN = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


class ConfigError(ValueError):
    """A configuration or generated-file validation error."""


def fail(path, message):
    raise ConfigError(f"{path}: {message}")


def check_keys(value, allowed, path):
    unknown = sorted(set(value) - set(allowed))
    if unknown:
        fail(path, f"unknown field(s): {', '.join(unknown)}")


def parse_name(value, path):
    if not isinstance(value, str) or NAME_PATTERN.fullmatch(value) is None:
        fail(path, "expected a lower-case C identifier ([a-z][a-z0-9_]*)")
    return value


def parse_symbol(value, path):
    if not isinstance(value, str) or SYMBOL_PATTERN.fullmatch(value) is None:
        fail(path, "expected a valid C identifier")
    return value


def parse_header(value):
    if value is None:
        return None
    if (not isinstance(value, str) or not value or
            any(character in value for character in ('"', '\\', '\n', '\r'))):
        fail("application_header", "expected an include path without quotes")
    return value


def load_config(config_path):
    try:
        with Path(config_path).open(encoding="utf-8") as config_file:
            raw = json.load(config_file)
    except json.JSONDecodeError as error:
        raise ConfigError(
            f"{config_path}:{error.lineno}:{error.colno}: {error.msg}"
        ) from error
    if not isinstance(raw, dict):
        fail("root", "expected a JSON object")
    check_keys(raw, ("application_header", "tasks", "servers"), "root")

    application_header = parse_header(raw.get("application_header"))
    raw_tasks = raw.get("tasks")
    if not isinstance(raw_tasks, list) or not raw_tasks:
        fail("tasks", "expected a non-empty array")

    tasks = []
    task_by_name = {}
    callbacks = {}
    for index, item in enumerate(raw_tasks):
        path = f"tasks[{index}]"
        if not isinstance(item, dict):
            fail(path, "expected an object")
        check_keys(
            item,
            ("name", "status_type", "check", "check_function", "run_function"),
            path,
        )
        if "name" not in item:
            fail(path, "missing name")
        name = parse_name(item["name"], f"{path}.name")
        if name in task_by_name:
            fail(f"{path}.name", f"duplicate task name {name!r}")

        has_check = item.get("check", False)
        if not isinstance(has_check, bool):
            fail(f"{path}.check", "expected true or false")
        run_function = parse_symbol(
            item.get("run_function", f"autoiot_{name}_run"),
            f"{path}.run_function",
        )
        check_function = None
        if has_check:
            check_function = parse_symbol(
                item.get("check_function", f"autoiot_{name}_check"),
                f"{path}.check_function",
            )
        elif "check_function" in item:
            fail(f"{path}.check_function", "requires check=true")

        status_type = item.get("status_type")
        if status_type is not None:
            status_type = parse_symbol(status_type, f"{path}.status_type")

        task = {
            "name": name,
            "index": index,
            "status_type": status_type,
            "check_function": check_function,
            "run_function": run_function,
        }
        for callback_kind in ("check_function", "run_function"):
            callback = task[callback_kind]
            if callback is None:
                continue
            if callback in callbacks:
                fail(
                    f"{path}.{callback_kind}",
                    f"callback {callback!r} is also used by {callbacks[callback]!r}",
                )
            callbacks[callback] = name
        tasks.append(task)
        task_by_name[name] = task

    raw_servers = raw.get("servers")
    if not isinstance(raw_servers, list) or not raw_servers:
        fail("servers", "expected a non-empty array")

    servers = []
    server_names = set()
    assignments = {}
    for index, item in enumerate(raw_servers):
        path = f"servers[{index}]"
        if not isinstance(item, dict):
            fail(path, "expected an object")
        check_keys(item, ("name", "period_ms", "tasks"), path)
        if "name" not in item:
            fail(path, "missing name")
        name = parse_name(item["name"], f"{path}.name")
        if name in server_names:
            fail(f"{path}.name", f"duplicate server name {name!r}")
        server_names.add(name)

        period_ms = item.get("period_ms")
        if (isinstance(period_ms, bool) or not isinstance(period_ms, int) or
                not 1 <= period_ms <= MAX_UINT32):
            fail(f"{path}.period_ms", "expected an integer from 1 to 4294967295")
        member_names = item.get("tasks")
        if not isinstance(member_names, list) or not member_names:
            fail(f"{path}.tasks", "expected a non-empty array")
        if len(member_names) > MAX_TASKS_PER_SERVER:
            fail(
                f"{path}.tasks",
                f"a server supports at most {MAX_TASKS_PER_SERVER} tasks",
            )

        members = []
        for member_index, member_name in enumerate(member_names):
            member_path = f"{path}.tasks[{member_index}]"
            if not isinstance(member_name, str) or member_name not in task_by_name:
                fail(member_path, f"unknown task {member_name!r}")
            if member_name in assignments:
                fail(
                    member_path,
                    f"task {member_name!r} is already assigned to "
                    f"{assignments[member_name]!r}",
                )
            assignments[member_name] = name
            members.append(task_by_name[member_name])
        servers.append({"name": name, "period_ms": period_ms, "tasks": members})

    unassigned = [task["name"] for task in tasks if task["name"] not in assignments]
    if unassigned:
        fail("servers", f"unassigned task(s): {', '.join(unassigned)}")
    return {
        "application_header": application_header,
        "tasks": tasks,
        "servers": servers,
    }


def banner():
    return "/* Generated by tools/generate_tasks.py; do not edit this table. */\n"


def render_task_table_header(config):
    lines = [
        banner(),
        "#ifndef AUTOIOT_TASK_TABLE_H\n",
        "#define AUTOIOT_TASK_TABLE_H\n\n",
        '#include "server/task.h"\n\n',
        f"#define AUTOIOT_GENERATED_TASK_COUNT {len(config['tasks'])}u\n",
    ]
    for task in config["tasks"]:
        macro = f"AUTOIOT_{task['name'].upper()}_TASK_INDEX"
        lines.append(f"#define {macro} {task['index']}u\n")
    lines.append("\n")

    for server in config["servers"]:
        lines.append(f"extern autoiot_task_t autoiot_{server['name']}_tasks[];\n")
    lines.append("\n")
    for server in config["servers"]:
        for position, task in enumerate(server["tasks"]):
            lines.append(
                f"#define autoiot_{task['name']}_task "
                f"(autoiot_{server['name']}_tasks[{position}])\n"
            )
    lines.append("\n")
    for task in config["tasks"]:
        if task["check_function"] is not None:
            lines.append(
                f"autoiot_task_result_t {task['check_function']}"
                "(autoiot_task_t *self);\n"
            )
        lines.append(
            f"autoiot_task_result_t {task['run_function']}"
            "(autoiot_task_t *self);\n"
        )
    lines.extend(["\n", "#endif /* AUTOIOT_TASK_TABLE_H */\n"])
    return "".join(lines)


def render_task_table_source(config):
    lines = [banner(), '#include "server/task_table.h"\n']
    if config["application_header"] is not None:
        lines.extend(["\n", f'#include "{config["application_header"]}"\n'])
    lines.append("\n")
    for task in config["tasks"]:
        if task["status_type"] is None:
            continue
        symbol = f"autoiot_{task['name']}_status"
        lines.extend([
            f"static autoiot_task_status_entry_t {symbol}[] = {{\n",
            f"    {{.size = sizeof({task['status_type']})}},\n",
            "};\n\n",
        ])

    for server in config["servers"]:
        lines.append(f"autoiot_task_t autoiot_{server['name']}_tasks[] = {{\n")
        for task in server["tasks"]:
            name_macro = f"AUTOIOT_{task['name'].upper()}_TASK_INDEX"
            lines.extend(["    {\n", f"        .index = {name_macro},\n"])
            if task["status_type"] is not None:
                status_symbol = f"autoiot_{task['name']}_status"
                lines.extend([
                    "        .status = {\n",
                    f"            .entries = {status_symbol},\n",
                    "            .count = 1u,\n",
                    "        },\n",
                ])
            lines.append("        .body = {\n")
            if task["check_function"] is not None:
                lines.append(f"            .check = {task['check_function']},\n")
            lines.extend([
                f"            .run = {task['run_function']},\n",
                "        },\n",
                "    },\n",
            ])
        lines.append("};\n\n")
    return "".join(lines)


def render_server_table(config):
    lines = [
        banner(),
        '#include "server/server.h"\n',
        '#include "server/task_table.h"\n\n',
        "autoiot_server_t autoiot_servers[] = {\n",
    ]
    for index, server in enumerate(config["servers"]):
        task_array = f"autoiot_{server['name']}_tasks"
        lines.extend([
            "    {\n",
            f"        .index = {index}u,\n",
            f"        .period_ms = {server['period_ms']}u,\n",
            f"        .tasks = {task_array},\n",
            f"        .task_count = {len(server['tasks'])}u,\n",
            "    },\n",
        ])
    lines.extend([
        "};\n\n",
        "const uint32 autoiot_server_count = "
        "sizeof(autoiot_servers) / sizeof(autoiot_servers[0]);\n",
    ])
    return "".join(lines)


def render_application_task(config, task):
    lines = [
        "/* Generated once by tools/generate_tasks.py; application code may be edited. */\n",
        '#include "server/task_table.h"\n',
    ]
    if config["application_header"] is not None:
        lines.append(f'#include "{config["application_header"]}"\n')
    lines.append("\n")
    for callback in (task["check_function"], task["run_function"]):
        if callback is None:
            continue
        lines.extend([
            f"autoiot_task_result_t {callback}(autoiot_task_t *self)\n",
            "{\n",
            "    (void)self;\n",
            "    return AUTOIOT_TASK_RESULT_READY;\n",
            "}\n\n",
        ])
    return "".join(lines).rstrip() + "\n"


def write_output(path, content, check=False, preserve=False):
    if path.exists() and preserve:
        if not path.is_file():
            raise ConfigError(f"{path}: expected a file")
        return "preserved"
    if check:
        if not path.is_file():
            raise ConfigError(f"{path}: missing generated file")
        if path.read_text(encoding="utf-8") != content:
            raise ConfigError(f"{path}: generated file is out of date")
        return "checked"
    if path.exists() and path.read_text(encoding="utf-8") == content:
        return "unchanged"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return "generated"


def generate(config_path, output_dir, force_application=False, check=False):
    config = load_config(config_path)
    output_dir = Path(output_dir)
    outputs = [
        (output_dir / "server" / "task_table.h",
         render_task_table_header(config), False),
        (output_dir / "server" / "task_table.c",
         render_task_table_source(config), False),
        (output_dir / "server" / "server_table.c",
         render_server_table(config), False),
    ]
    for task in config["tasks"]:
        outputs.append((
            output_dir / "application" / f"{task['name']}_task.c",
            render_application_task(config, task),
            not force_application,
        ))

    results = []
    for path, content, preserve in outputs:
        action = write_output(path, content, check=check, preserve=preserve)
        results.append((action, path))
    return results


def parse_arguments(arguments=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, default=DEFAULT_CONFIG,
                        help="JSON configuration (default: %(default)s)")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT,
                        help="independent output directory (default: %(default)s)")
    parser.add_argument(
        "--force-application",
        action="store_true",
        help="overwrite application callback files as well as generated tables",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="check tables without writing; application files only need to exist",
    )
    return parser.parse_args(arguments)


def main(arguments=None):
    options = parse_arguments(arguments)
    try:
        results = generate(
            options.config,
            options.output,
            force_application=options.force_application,
            check=options.check,
        )
    except (ConfigError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    for action, path in results:
        print(f"{action}: {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
