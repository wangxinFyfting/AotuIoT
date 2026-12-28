#!/usr/bin/env python3
"""Tests for the task/server table generator."""

import copy
import importlib.util
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


PROJECT_ROOT = Path(__file__).resolve().parents[1]
GENERATOR_PATH = PROJECT_ROOT / "tools" / "generate_tasks.py"
PROJECT_CONFIG = PROJECT_ROOT / "config" / "task_codegen.json"
SPEC = importlib.util.spec_from_file_location("generate_tasks", GENERATOR_PATH)
generator = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(generator)


class TaskGeneratorTest(unittest.TestCase):
    def setUp(self):
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary_directory.cleanup)
        self.output = Path(self.temporary_directory.name) / "generated"

    def write_config(self, config):
        path = Path(self.temporary_directory.name) / "tasks.json"
        path.write_text(json.dumps(config), encoding="utf-8")
        return path

    @staticmethod
    def minimal_config():
        return {
            "tasks": [
                {"name": "sensor", "check": True},
                {"name": "control"},
                {"name": "display"},
            ],
            "servers": [
                {
                    "name": "fast_server",
                    "period_ms": 10,
                    "tasks": ["sensor", "control"],
                },
                {
                    "name": "slow_server",
                    "period_ms": 1000,
                    "tasks": ["display"],
                },
            ],
        }

    def test_project_configuration_generates_expected_layout(self):
        results = generator.generate(PROJECT_CONFIG, self.output)
        self.assertEqual(len(results), 6)
        expected = {
            "server/task_table.c",
            "server/task_table.h",
            "server/server_table.c",
            "application/sample_task.c",
            "application/power_task.c",
            "application/display_task.c",
        }
        actual = {
            str(path.relative_to(self.output))
            for path in self.output.rglob("*")
            if path.is_file()
        }
        self.assertEqual(actual, expected)
        header = (self.output / "server" / "task_table.h").read_text(
            encoding="utf-8"
        )
        self.assertIn("#define AUTOIOT_SAMPLE_TASK_INDEX 0u", header)
        self.assertIn("#define AUTOIOT_DISPLAY_TASK_INDEX 2u", header)
        table = (self.output / "server" / "task_table.c").read_text(
            encoding="utf-8"
        )
        self.assertIn(".check = autoiot_power_check,", table)
        self.assertNotIn(".check = autoiot_sample_check,", table)

    def test_multiple_tasks_share_a_contiguous_server_array(self):
        config_path = self.write_config(self.minimal_config())
        generator.generate(config_path, self.output)
        header = (self.output / "server" / "task_table.h").read_text(
            encoding="utf-8"
        )
        table = (self.output / "server" / "task_table.c").read_text(
            encoding="utf-8"
        )
        servers = (self.output / "server" / "server_table.c").read_text(
            encoding="utf-8"
        )
        self.assertIn(
            "#define autoiot_sensor_task (autoiot_fast_server_tasks[0])",
            header,
        )
        self.assertIn(
            "#define autoiot_control_task (autoiot_fast_server_tasks[1])",
            header,
        )
        self.assertIn("autoiot_task_t autoiot_fast_server_tasks[] = {", table)
        self.assertIn("        .task_count = 2u,", servers)
        self.assertIn("autoiot_task_result_t autoiot_sensor_check", header)
        self.assertNotIn("autoiot_sensor_check", table.split(".check = ")[0])

        compiler = shutil.which(os.environ.get("CC", "cc"))
        if compiler is None:
            self.skipTest("no C compiler available")
        sources = sorted(str(path) for path in self.output.rglob("*.c"))
        subprocess.run(
            [
                compiler,
                "-std=c11",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Werror",
                f"-I{self.output}",
                f"-I{PROJECT_ROOT}",
                "-fsyntax-only",
                *sources,
            ],
            check=True,
            capture_output=True,
            text=True,
        )

    def test_application_files_are_preserved_unless_forced(self):
        config_path = self.write_config(self.minimal_config())
        generator.generate(config_path, self.output)
        application_file = self.output / "application" / "sensor_task.c"
        original = application_file.read_text(encoding="utf-8")
        application_file.write_text(
            original.replace("(void)self;", "/* application implementation */"),
            encoding="utf-8",
        )
        edited = application_file.read_text(encoding="utf-8")

        generator.generate(config_path, self.output)
        self.assertEqual(application_file.read_text(encoding="utf-8"), edited)
        generator.generate(config_path, self.output, check=True)
        generator.generate(config_path, self.output, force_application=True)
        self.assertEqual(application_file.read_text(encoding="utf-8"), original)

    def test_check_detects_stale_tables(self):
        config_path = self.write_config(self.minimal_config())
        generator.generate(config_path, self.output)
        table = self.output / "server" / "server_table.c"
        table.write_text("stale\n", encoding="utf-8")
        with self.assertRaisesRegex(generator.ConfigError, "out of date"):
            generator.generate(config_path, self.output, check=True)

    def test_invalid_memberships_and_periods_are_rejected(self):
        cases = []
        duplicate = self.minimal_config()
        duplicate["servers"][1]["tasks"].append("sensor")
        cases.append((duplicate, "already assigned"))

        unknown = self.minimal_config()
        unknown["servers"][0]["tasks"][0] = "missing"
        cases.append((unknown, "unknown task"))

        unassigned = self.minimal_config()
        unassigned["servers"][0]["tasks"] = ["sensor"]
        unassigned["servers"][1]["tasks"] = ["display"]
        cases.append((unassigned, "unassigned task"))

        bad_period = self.minimal_config()
        bad_period["servers"][0]["period_ms"] = 0
        cases.append((bad_period, "period_ms"))

        too_many = self.minimal_config()
        too_many["servers"][0]["tasks"] = ["sensor"] * 17
        cases.append((too_many, "at most 16 tasks"))

        for config, message in cases:
            with self.subTest(message=message):
                path = self.write_config(copy.deepcopy(config))
                with self.assertRaisesRegex(generator.ConfigError, message):
                    generator.generate(path, self.output)


if __name__ == "__main__":
    unittest.main()
