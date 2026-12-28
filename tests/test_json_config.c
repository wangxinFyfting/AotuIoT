#include "cfg_file/config_loader.h"
#include "cfg_file/json_parser.h"
#include "platform/posix/config_file_posix.h"
#include "tests/test_common.h"

#include <stdio.h>
#include <string.h>

static const char valid_config[] =
    "{\"product\":{\"model\":\"demo_a\",\"lcd_variant\":\"lcd_type_a\"},"
    "\"services\":["
    "{\"name\":\"10ms_tasks\",\"period_ms\":10,\"tasks\":[\"task1_sample\"]},"
    "{\"name\":\"100ms_tasks\",\"period_ms\":100,\"tasks\":[\"task2_power\"]},"
    "{\"name\":\"1000ms_tasks\",\"period_ms\":1000,\"tasks\":[\"task3_display\"]}"
    "],"
    "\"driver\":{\"buses\":["
    "{\"name\":\"i2c0\",\"controller\":0},"
    "{\"name\":\"i2c1\",\"controller\":1}]},"
    "\"middle_ware\":{\"channels\":["
    "{\"name\":\"power\",\"bus\":\"i2c0\",\"address\":64},"
    "{\"name\":\"lcd\",\"bus\":\"i2c1\",\"address\":60}],"
    "\"pmic\":{\"channel\":\"power\",\"current_limit_ma\":500,\"current_step_ma\":1},"
    "\"lcd\":{\"channel\":\"lcd\",\"width\":32}},"
    "\"application\":{\"tasks\":["
    "{\"name\":\"task1_sample\",\"service\":\"10ms_tasks\",\"parameter\":1},"
    "{\"name\":\"task2_power\",\"service\":\"100ms_tasks\",\"dependency\":\"task1_sample\",\"parameter\":250},"
    "{\"name\":\"task3_display\",\"service\":\"1000ms_tasks\",\"dependency\":\"task2_power\"}]}}";

static int32 load_valid(autoiot_config_t *config, char *error, uint32 error_size)
{
    static uint8 arena[32768];
    return autoiot_config_load_memory(valid_config,
                                      sizeof(valid_config) - 1u,
                                      arena,
                                      sizeof(arena),
                                      config,
                                      error,
                                      error_size) == AUTOIOT_OK;
}

static int32 expect_invalid_json(const char *json,
                               const char *needle,
                               const char *replacement,
                               const char *error_fragment)
{
    char modified[4096];
    char error[256];
    autoiot_config_t config;
    static uint8 arena[32768];
    const char *match = strstr(json, needle);
    uint32 prefix;
    autoiot_status_t status;

    CHECK(match != NULL);
    prefix = (uint32)(match - json);
    CHECK(strlen(json) + strlen(replacement) - strlen(needle) < sizeof(modified));
    memcpy(modified, json, prefix);
    modified[prefix] = '\0';
    (void)strcat(modified, replacement);
    (void)strcat(modified, match + strlen(needle));
    status = autoiot_config_load_memory(modified,
                                        strlen(modified),
                                        arena,
                                        sizeof(arena),
                                        &config,
                                        error,
                                        sizeof(error));
    CHECK(status == AUTOIOT_EINVAL);
    CHECK(strstr(error, error_fragment) != NULL);
    return 0;
}

static int32 test_json_tree(void)
{
    const char json[] =
        "{\"text\":\"A\\n\\u4e2d\\ud83d\\ude00\",\"number\":-12.5e1,"
        "\"array\":[true,false,null]}";
    static uint8 arena_buffer[8192];
    autoiot_json_arena_t arena;
    autoiot_json_value_t *root;
    const autoiot_json_value_t *value;
    const autoiot_json_value_t *array;
    char error[128];

    autoiot_json_arena_init(&arena, arena_buffer, sizeof(arena_buffer));
    root = autoiot_json_parse(json, sizeof(json) - 1u, &arena,
                              error, sizeof(error));
    CHECK(root != NULL);
    CHECK(root->type == AUTOIOT_JSON_OBJECT);
    value = autoiot_json_object_get(root, "text");
    CHECK(value != NULL);
    CHECK(strcmp(value->u.string,
                 "A\n\xe4\xb8\xad\xf0\x9f\x98\x80") == 0);
    value = autoiot_json_object_get(root, "number");
    CHECK(value != NULL);
    CHECK(value->u.number == -125.0);
    array = autoiot_json_object_get(root, "array");
    CHECK(array != NULL);
    CHECK(array->u.array.count == 3u);
    CHECK(autoiot_json_array_get(array, 0u)->u.boolean == 1);
    CHECK(autoiot_json_array_get(array, 1u)->u.boolean == 0);
    CHECK(autoiot_json_array_get(array, 2u)->type == AUTOIOT_JSON_NULL);

    autoiot_json_arena_init(&arena, arena_buffer, sizeof(arena_buffer));
    root = autoiot_json_parse("{\"n\":01}", 8u, &arena, error, sizeof(error));
    CHECK(root == NULL);
    CHECK(strstr(error, "leading zero") != NULL);
    return 0;
}

static int32 test_file_and_valid_schema(void)
{
    autoiot_config_file_t file;
    autoiot_config_t config;
    char error[256];
    const char *path = AUTOIOT_SOURCE_DIR "/config/autoiot.json";

    CHECK(autoiot_config_load_file(path, &file, error, sizeof(error)) == AUTOIOT_OK);
    CHECK(file.config.service_count == 3u);
    CHECK(file.config.bus_count == 2u);
    CHECK(file.config.channel_count == 2u);
    CHECK(file.config.task_count == 3u);
    CHECK(file.config.channels[0].address == 64u);
    CHECK(autoiot_config_find_service(&file.config, "100ms_tasks")->period_ms == 100u);
    CHECK(autoiot_config_find_task(&file.config, "task2_power")->parameter == 250);
    CHECK(strcmp(autoiot_config_find_task(&file.config, "task2_power")->service,
                 "100ms_tasks") == 0);
    autoiot_config_file_unload(&file);

    CHECK(load_valid(&config, error, sizeof(error)));
    CHECK(strcmp(config.product.model, "demo_a") == 0);
    return 0;
}

static int32 test_schema_errors(void)
{
    CHECK(expect_invalid_json(valid_config,
                              "\"period_ms\":10",
                              "\"period_ms\":\"10\"",
                              "services[0].period_ms") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"model\":\"demo_a\",",
                              "",
                              "product.model") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"address\":64",
                              "\"address\":128",
                              "address") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"bus\":\"i2c0\"",
                              "\"bus\":\"i2c9\"",
                              "unknown bus") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"service\":\"10ms_tasks\"",
                              "\"service\":\"missing\"",
                              "unknown service") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"service\":\"10ms_tasks\"",
                              "\"service\":\"100ms_tasks\"",
                              "not assigned to declared service") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"dependency\":\"task1_sample\"",
                              "\"dependency\":\"task9\"",
                              "unknown task") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"tasks\":[\"task1_sample\"]",
                              "\"tasks\":[\"missing\"]",
                              "unknown task") == 0);
    CHECK(expect_invalid_json(valid_config,
                              "\"width\":32",
                              "\"width\":1.5",
                              "fractional") == 0);
    return 0;
}

int main(void)
{
    CHECK(test_json_tree() == 0);
    CHECK(test_file_and_valid_schema() == 0);
    CHECK(test_schema_errors() == 0);
    (void)puts("json/config tests passed");
    return 0;
}
