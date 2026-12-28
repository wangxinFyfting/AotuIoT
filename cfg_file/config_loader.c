#include "cfg_file/config_loader.h"

#include "cfg_file/json_parser.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    char *error;
    uint32 error_size;
} loader_t;

static autoiot_status_t fail(loader_t *loader, const char *format, ...)
{
    va_list args;

    if ((loader->error != NULL) && (loader->error_size > 0u) &&
        (loader->error[0] == '\0')) {
        va_start(args, format);
        (void)vsnprintf(loader->error, loader->error_size, format, args);
        va_end(args);
    }
    return AUTOIOT_EINVAL;
}

static const autoiot_json_value_t *required_value(
    loader_t *loader,
    const autoiot_json_value_t *object,
    const char *path,
    const char *key,
    autoiot_json_type_t type)
{
    const autoiot_json_value_t *value = autoiot_json_object_get(object, key);

    if (value == NULL) {
        (void)fail(loader, "%s.%s: required field is missing", path, key);
        return NULL;
    }
    if (value->type != type) {
        (void)fail(loader, "%s.%s: unexpected JSON type", path, key);
        return NULL;
    }
    return value;
}

static const char *required_string(loader_t *loader,
                                   const autoiot_json_value_t *object,
                                   const char *path,
                                   const char *key)
{
    const autoiot_json_value_t *value = required_value(
        loader, object, path, key, AUTOIOT_JSON_STRING);

    if (value == NULL) {
        return NULL;
    }
    if (value->u.string[0] == '\0') {
        (void)fail(loader, "%s.%s: string must not be empty", path, key);
        return NULL;
    }
    return value->u.string;
}

static int32 read_integer(loader_t *loader,
                        const autoiot_json_value_t *value,
                        const char *path,
                        int32 minimum,
                        int32 maximum,
                        int32 *result)
{
    int32 converted;

    if (value->type != AUTOIOT_JSON_NUMBER) {
        (void)fail(loader, "%s: expected an integer", path);
        return 0;
    }
    if ((value->u.number < (double)minimum) ||
        (value->u.number > (double)maximum)) {
        (void)fail(loader,
                   "%s: value is outside [%d, %d]",
                   path,
                   minimum,
                   maximum);
        return 0;
    }
    converted = (int32)value->u.number;
    if ((double)converted != value->u.number) {
        (void)fail(loader, "%s: fractional values are not allowed", path);
        return 0;
    }
    *result = converted;
    return 1;
}

static int32 required_integer(loader_t *loader,
                            const autoiot_json_value_t *object,
                            const char *path,
                            const char *key,
                            int32 minimum,
                            int32 maximum,
                            int32 *result)
{
    const autoiot_json_value_t *value = autoiot_json_object_get(object, key);
    char field_path[160];

    if (value == NULL) {
        (void)fail(loader, "%s.%s: required field is missing", path, key);
        return 0;
    }
    (void)snprintf(field_path, sizeof(field_path), "%s.%s", path, key);
    return read_integer(loader, value, field_path, minimum, maximum, result);
}

static int32 name_is_unique(const char *const *names,
                          uint32 count,
                          const char *candidate)
{
    uint32 index;

    for (index = 0u; index < count; ++index) {
        if (strcmp(names[index], candidate) == 0) {
            return 0;
        }
    }
    return 1;
}

static autoiot_status_t load_product(loader_t *loader,
                                     const autoiot_json_value_t *root,
                                     autoiot_config_t *config)
{
    const autoiot_json_value_t *product = required_value(
        loader, root, "root", "product", AUTOIOT_JSON_OBJECT);

    if (product == NULL) {
        return AUTOIOT_EINVAL;
    }
    config->product.model = required_string(loader, product, "product", "model");
    config->product.lcd_variant = required_string(
        loader, product, "product", "lcd_variant");
    if ((config->product.model == NULL) || (config->product.lcd_variant == NULL)) {
        return AUTOIOT_EINVAL;
    }
    return AUTOIOT_OK;
}

static autoiot_status_t load_buses(loader_t *loader,
                                   const autoiot_json_value_t *root,
                                   autoiot_config_t *config)
{
    const autoiot_json_value_t *driver = required_value(
        loader, root, "root", "driver", AUTOIOT_JSON_OBJECT);
    const autoiot_json_value_t *buses;
    const char *names[AUTOIOT_CONFIG_MAX_BUSES];
    uint32 index;

    if (driver == NULL) {
        return AUTOIOT_EINVAL;
    }
    buses = required_value(loader, driver, "driver", "buses", AUTOIOT_JSON_ARRAY);
    if (buses == NULL) {
        return AUTOIOT_EINVAL;
    }
    if ((buses->u.array.count == 0u) ||
        (buses->u.array.count > AUTOIOT_CONFIG_MAX_BUSES)) {
        return fail(loader, "driver.buses: invalid array length");
    }
    for (index = 0u; index < buses->u.array.count; ++index) {
        const autoiot_json_value_t *item = buses->u.array.items[index];
        autoiot_i2c_bus_config_t *bus = &config->buses[index];
        int32 controller;
        char path[80];
        uint32 previous;

        (void)snprintf(path, sizeof(path), "driver.buses[%" PRIu32 "]",
                       index);
        if (item->type != AUTOIOT_JSON_OBJECT) {
            return fail(loader, "%s: expected object", path);
        }
        bus->name = required_string(loader, item, path, "name");
        if (bus->name == NULL) {
            return AUTOIOT_EINVAL;
        }
        if (!name_is_unique(names, index, bus->name)) {
            return fail(loader, "%s.name: duplicate bus name", path);
        }
        if (!required_integer(loader, item, path, "controller", 0, 255,
                              &controller)) {
            return AUTOIOT_EINVAL;
        }
        bus->controller = (uint8)controller;
        for (previous = 0u; previous < index; ++previous) {
            if (config->buses[previous].controller == bus->controller) {
                return fail(loader, "%s.controller: duplicate controller", path);
            }
        }
        names[index] = bus->name;
    }
    config->bus_count = buses->u.array.count;
    return AUTOIOT_OK;
}

static autoiot_status_t load_channels(loader_t *loader,
                                      const autoiot_json_value_t *middle_ware,
                                      autoiot_config_t *config)
{
    const autoiot_json_value_t *channels = required_value(
        loader, middle_ware, "middle_ware", "channels", AUTOIOT_JSON_ARRAY);
    const char *names[AUTOIOT_CONFIG_MAX_CHANNELS];
    uint32 index;

    if (channels == NULL) {
        return AUTOIOT_EINVAL;
    }
    if ((channels->u.array.count == 0u) ||
        (channels->u.array.count > AUTOIOT_CONFIG_MAX_CHANNELS)) {
        return fail(loader, "middle_ware.channels: invalid array length");
    }
    for (index = 0u; index < channels->u.array.count; ++index) {
        const autoiot_json_value_t *item = channels->u.array.items[index];
        autoiot_i2c_channel_config_t *channel = &config->channels[index];
        int32 address;
        char path[96];

        (void)snprintf(path, sizeof(path), "middle_ware.channels[%" PRIu32 "]",
                       index);
        if (item->type != AUTOIOT_JSON_OBJECT) {
            return fail(loader, "%s: expected object", path);
        }
        channel->name = required_string(loader, item, path, "name");
        channel->bus = required_string(loader, item, path, "bus");
        if ((channel->name == NULL) || (channel->bus == NULL)) {
            return AUTOIOT_EINVAL;
        }
        if (!name_is_unique(names, index, channel->name)) {
            return fail(loader, "%s.name: duplicate channel name", path);
        }
        if (!required_integer(loader, item, path, "address", 0, 127, &address)) {
            return AUTOIOT_EINVAL;
        }
        channel->address = (uint8)address;
        names[index] = channel->name;
    }
    config->channel_count = channels->u.array.count;
    return AUTOIOT_OK;
}

static autoiot_status_t load_middle_ware(loader_t *loader,
                                         const autoiot_json_value_t *root,
                                         autoiot_config_t *config)
{
    const autoiot_json_value_t *middle_ware = required_value(
        loader, root, "root", "middle_ware", AUTOIOT_JSON_OBJECT);
    const autoiot_json_value_t *pmic;
    const autoiot_json_value_t *lcd;
    int32 number;

    if (middle_ware == NULL) {
        return AUTOIOT_EINVAL;
    }
    if (load_channels(loader, middle_ware, config) != AUTOIOT_OK) {
        return AUTOIOT_EINVAL;
    }
    pmic = required_value(loader, middle_ware, "middle_ware", "pmic",
                          AUTOIOT_JSON_OBJECT);
    lcd = required_value(loader, middle_ware, "middle_ware", "lcd",
                         AUTOIOT_JSON_OBJECT);
    if ((pmic == NULL) || (lcd == NULL)) {
        return AUTOIOT_EINVAL;
    }
    config->pmic.channel = required_string(
        loader, pmic, "middle_ware.pmic", "channel");
    if ((config->pmic.channel == NULL) ||
        !required_integer(loader, pmic, "middle_ware.pmic", "current_limit_ma",
                          1, 1000000, &number)) {
        return AUTOIOT_EINVAL;
    }
    config->pmic.current_limit_ma = (int32)number;
    if (!required_integer(loader, pmic, "middle_ware.pmic", "current_step_ma",
                          1, config->pmic.current_limit_ma, &number)) {
        return AUTOIOT_EINVAL;
    }
    config->pmic.current_step_ma = (int32)number;
    config->lcd.channel = required_string(
        loader, lcd, "middle_ware.lcd", "channel");
    if ((config->lcd.channel == NULL) ||
        !required_integer(loader, lcd, "middle_ware.lcd", "width", 1, 128,
                          &number)) {
        return AUTOIOT_EINVAL;
    }
    config->lcd.width = (uint32)number;
    return AUTOIOT_OK;
}

static autoiot_status_t load_tasks(loader_t *loader,
                                   const autoiot_json_value_t *root,
                                   autoiot_config_t *config)
{
    const autoiot_json_value_t *application = required_value(
        loader, root, "root", "application", AUTOIOT_JSON_OBJECT);
    const autoiot_json_value_t *tasks;
    const char *names[AUTOIOT_CONFIG_MAX_TASKS];
    uint32 index;

    if (application == NULL) {
        return AUTOIOT_EINVAL;
    }
    tasks = required_value(loader, application, "application", "tasks",
                           AUTOIOT_JSON_ARRAY);
    if (tasks == NULL) {
        return AUTOIOT_EINVAL;
    }
    if ((tasks->u.array.count == 0u) ||
        (tasks->u.array.count > AUTOIOT_CONFIG_MAX_TASKS)) {
        return fail(loader, "application.tasks: invalid array length");
    }
    for (index = 0u; index < tasks->u.array.count; ++index) {
        const autoiot_json_value_t *item = tasks->u.array.items[index];
        const autoiot_json_value_t *optional;
        autoiot_task_config_t *task = &config->tasks[index];
        char path[96];

        (void)snprintf(path, sizeof(path), "application.tasks[%" PRIu32 "]",
                       index);
        if (item->type != AUTOIOT_JSON_OBJECT) {
            return fail(loader, "%s: expected object", path);
        }
        task->name = required_string(loader, item, path, "name");
        if (task->name == NULL) {
            return AUTOIOT_EINVAL;
        }
        if (!name_is_unique(names, index, task->name)) {
            return fail(loader, "%s.name: duplicate task name", path);
        }
        names[index] = task->name;
        task->service = required_string(loader, item, path, "service");
        if (task->service == NULL) {
            return AUTOIOT_EINVAL;
        }
        optional = autoiot_json_object_get(item, "dependency");
        if (optional != NULL) {
            char dependency_path[128];
            if (optional->type != AUTOIOT_JSON_STRING) {
                return fail(loader, "%s.dependency: expected string", path);
            }
            task->dependency = optional->u.string;
            (void)snprintf(dependency_path, sizeof(dependency_path),
                           "%s.dependency", path);
            if (task->dependency[0] == '\0') {
                return fail(loader, "%s: string must not be empty", dependency_path);
            }
        }
        optional = autoiot_json_object_get(item, "parameter");
        if (optional != NULL) {
            int32 parameter;
            char parameter_path[128];
            (void)snprintf(parameter_path, sizeof(parameter_path),
                           "%s.parameter", path);
            if (!read_integer(loader, optional, parameter_path,
                              INT32_MIN, INT32_MAX, &parameter)) {
                return AUTOIOT_EINVAL;
            }
            task->parameter = (int32)parameter;
        }
    }
    config->task_count = tasks->u.array.count;
    return AUTOIOT_OK;
}

static autoiot_status_t load_services(loader_t *loader,
                                      const autoiot_json_value_t *root,
                                      autoiot_config_t *config)
{
    const autoiot_json_value_t *services = required_value(
        loader, root, "root", "services", AUTOIOT_JSON_ARRAY);
    const char *names[AUTOIOT_CONFIG_MAX_SERVICES];
    uint32 index;

    if (services == NULL) {
        return AUTOIOT_EINVAL;
    }
    if ((services->u.array.count == 0u) ||
        (services->u.array.count > AUTOIOT_CONFIG_MAX_SERVICES)) {
        return fail(loader, "services: invalid array length");
    }
    for (index = 0u; index < services->u.array.count; ++index) {
        const autoiot_json_value_t *item = services->u.array.items[index];
        const autoiot_json_value_t *tasks;
        autoiot_service_config_t *service = &config->services[index];
        int32 period;
        char path[80];
        uint32 task_index;

        (void)snprintf(path, sizeof(path), "services[%" PRIu32 "]", index);
        if (item->type != AUTOIOT_JSON_OBJECT) {
            return fail(loader, "%s: expected object", path);
        }
        service->name = required_string(loader, item, path, "name");
        if (service->name == NULL) {
            return AUTOIOT_EINVAL;
        }
        if (!name_is_unique(names, index, service->name)) {
            return fail(loader, "%s.name: duplicate service name", path);
        }
        names[index] = service->name;
        if (!required_integer(loader, item, path, "period_ms", 1, 86400000,
                              &period)) {
            return AUTOIOT_EINVAL;
        }
        service->period_ms = (uint32)period;
        tasks = required_value(loader, item, path, "tasks", AUTOIOT_JSON_ARRAY);
        if (tasks == NULL) {
            return AUTOIOT_EINVAL;
        }
        if ((tasks->u.array.count == 0u) ||
            (tasks->u.array.count > AUTOIOT_CONFIG_MAX_TASKS)) {
            return fail(loader, "%s.tasks: invalid array length", path);
        }
        for (task_index = 0u; task_index < tasks->u.array.count; ++task_index) {
            const autoiot_json_value_t *task_name = tasks->u.array.items[task_index];
            uint32 previous;
            if (task_name->type != AUTOIOT_JSON_STRING) {
                return fail(loader, "%s.tasks[%" PRIu32 "]: expected string", path,
                            task_index);
            }
            for (previous = 0u; previous < task_index; ++previous) {
                if (strcmp(service->task_names[previous],
                           task_name->u.string) == 0) {
                    return fail(loader, "%s.tasks: duplicate task reference", path);
                }
            }
            service->task_names[task_index] = task_name->u.string;
        }
        service->task_count = tasks->u.array.count;
    }
    config->service_count = services->u.array.count;
    return AUTOIOT_OK;
}

static autoiot_status_t validate_references(loader_t *loader,
                                            const autoiot_config_t *config)
{
    uint32 index;
    uint32 service_index;
    uint32 task_index;
    uint32 assigned_count = 0u;

    for (index = 0u; index < config->channel_count; ++index) {
        if (autoiot_config_find_bus(config, config->channels[index].bus) == NULL) {
            return fail(loader,
                        "middle_ware.channels[%" PRIu32 "].bus: unknown bus '%s'",
                        index, config->channels[index].bus);
        }
    }
    if (autoiot_config_find_channel(config, config->pmic.channel) == NULL) {
        return fail(loader, "middle_ware.pmic.channel: unknown channel '%s'",
                    config->pmic.channel);
    }
    if (autoiot_config_find_channel(config, config->lcd.channel) == NULL) {
        return fail(loader, "middle_ware.lcd.channel: unknown channel '%s'",
                    config->lcd.channel);
    }
    for (index = 0u; index < config->task_count; ++index) {
        const char *dependency = config->tasks[index].dependency;
        if (dependency == NULL) {
            continue;
        }
        if (autoiot_config_find_task(config, dependency) == NULL) {
            return fail(loader,
                        "application.tasks[%" PRIu32 "].dependency: unknown task '%s'",
                        index, dependency);
        }
        if (strcmp(dependency, config->tasks[index].name) == 0) {
            return fail(loader,
                        "application.tasks[%" PRIu32 "].dependency: self dependency",
                        index);
        }
    }
    for (service_index = 0u; service_index < config->service_count;
         ++service_index) {
        const autoiot_service_config_t *service = &config->services[service_index];
        for (task_index = 0u; task_index < service->task_count; ++task_index) {
            const char *name = service->task_names[task_index];
            if (autoiot_config_find_task(config, name) == NULL) {
                return fail(loader, "services[%" PRIu32 "].tasks: unknown task '%s'",
                            service_index, name);
            }
            assigned_count++;
        }
    }
    if (assigned_count != config->task_count) {
        return fail(loader,
                    "services: every application task must be assigned exactly once");
    }
    for (index = 0u; index < config->task_count; ++index) {
        uint32 references = 0u;
        uint32 declared_references = 0u;
        const autoiot_service_config_t *declared_service =
            autoiot_config_find_service(config, config->tasks[index].service);
        if (declared_service == NULL) {
            return fail(loader,
                        "application.tasks[%" PRIu32 "].service: unknown service '%s'",
                        index, config->tasks[index].service);
        }
        for (service_index = 0u; service_index < config->service_count;
             ++service_index) {
            const autoiot_service_config_t *service = &config->services[service_index];
            for (task_index = 0u; task_index < service->task_count; ++task_index) {
                if (strcmp(config->tasks[index].name,
                           service->task_names[task_index]) == 0) {
                    references++;
                    if (service == declared_service) {
                        declared_references++;
                    }
                }
            }
        }
        if (references != 1u) {
            return fail(loader, "services: task '%s' is assigned %" PRIu32 " times",
                        config->tasks[index].name, references);
        }
        if (declared_references != 1u) {
            return fail(loader,
                        "application.tasks[%" PRIu32 "].service: task is not assigned "
                        "to declared service '%s'",
                        index, config->tasks[index].service);
        }
    }
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_config_load_memory(const char *json,
                                            uint32 length,
                                            void *arena_buffer,
                                            uint32 arena_size,
                                            autoiot_config_t *config,
                                            char *error,
                                            uint32 error_size)
{
    autoiot_json_arena_t arena;
    autoiot_json_value_t *root;
    loader_t loader;
    autoiot_status_t status;

    if ((error != NULL) && (error_size > 0u)) {
        error[0] = '\0';
    }
    if ((json == NULL) || (arena_buffer == NULL) || (config == NULL)) {
        loader.error = error;
        loader.error_size = error_size;
        return fail(&loader, "config: invalid loader argument");
    }
    memset(config, 0, sizeof(*config));
    autoiot_json_arena_init(&arena, arena_buffer, arena_size);
    root = autoiot_json_parse(json, length, &arena, error, error_size);
    if (root == NULL) {
        return AUTOIOT_EINVAL;
    }
    loader.error = error;
    loader.error_size = error_size;
    if (root->type != AUTOIOT_JSON_OBJECT) {
        return fail(&loader, "root: expected object");
    }
    status = load_product(&loader, root, config);
    if (status == AUTOIOT_OK) {
        status = load_buses(&loader, root, config);
    }
    if (status == AUTOIOT_OK) {
        status = load_middle_ware(&loader, root, config);
    }
    if (status == AUTOIOT_OK) {
        status = load_tasks(&loader, root, config);
    }
    if (status == AUTOIOT_OK) {
        status = load_services(&loader, root, config);
    }
    if (status == AUTOIOT_OK) {
        status = validate_references(&loader, config);
    }
    if (status != AUTOIOT_OK) {
        memset(config, 0, sizeof(*config));
    }
    return status;
}
