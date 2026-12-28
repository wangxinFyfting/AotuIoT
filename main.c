#include "application/app_tasks.h"
#include "driver/i2c.h"
#include "middle_ware/i2c_channel.h"
#include "middle_ware/lcd.h"
#include "middle_ware/pmic.h"
#include "platform/posix/config_file_posix.h"
#include "platform/posix/i2c_sim.h"
#include "server/server.h"
#include "user_config/user_config.h"

#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    autoiot_config_file_t config_file;
    autoiot_user_config_t user_config;
    autoiot_i2c_sim_t simulator;
    autoiot_i2c_bus_t buses[AUTOIOT_CONFIG_MAX_BUSES];
    autoiot_i2c_channel_manager_t channels;
    autoiot_pmic_t pmic;
    autoiot_lcd_t lcd;
    autoiot_application_t application;
    uint32 initialized_buses;
    int32 simulator_initialized;
    int32 application_initialized;
    int32 server_initialized;
} runtime_t;

static runtime_t runtime;

static autoiot_status_t attach_device(const autoiot_config_t *config,
                                      const char *channel_name,
                                      autoiot_i2c_sim_device_type_t type)
{
    const autoiot_i2c_channel_config_t *channel =
        autoiot_config_find_channel(config, channel_name);
    const autoiot_i2c_bus_config_t *bus;

    if (channel == NULL) {
        return AUTOIOT_ENOENT;
    }
    bus = autoiot_config_find_bus(config, channel->bus);
    if (bus == NULL) {
        return AUTOIOT_ENOENT;
    }
    return autoiot_i2c_sim_attach(&runtime.simulator,
                                  bus->controller,
                                  channel->address,
                                  type);
}

static autoiot_status_t runtime_init(void)
{
    const autoiot_config_t *config = &runtime.config_file.config;
    autoiot_i2c_channel_t *channel;
    autoiot_status_t status;
    uint32 index;

    status = autoiot_user_config_init(&runtime.user_config, &config->product);
    if (status != AUTOIOT_OK) {
        (void)fprintf(stderr, "unsupported product or LCD variant\n");
        return status;
    }
    status = autoiot_i2c_sim_init(&runtime.simulator);
    if (status != AUTOIOT_OK) {
        return status;
    }
    runtime.simulator_initialized = 1;

    for (index = 0u; index < config->bus_count; ++index) {
        const autoiot_i2c_bus_config_t *bus_config = &config->buses[index];
        status = runtime.user_config.driver_init(bus_config->controller);
        if (status == AUTOIOT_OK) {
            status = autoiot_i2c_bus_init(&runtime.buses[index],
                                          bus_config->name,
                                          bus_config->controller,
                                          autoiot_i2c_sim_get_ops(),
                                          &runtime.simulator);
        }
        if (status != AUTOIOT_OK) {
            return status;
        }
        runtime.initialized_buses++;
    }
    status = attach_device(config,
                           config->pmic.channel,
                           AUTOIOT_I2C_SIM_DEVICE_PMIC);
    if (status == AUTOIOT_OK) {
        status = attach_device(config,
                               config->lcd.channel,
                               AUTOIOT_I2C_SIM_DEVICE_LCD);
    }
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_i2c_channel_manager_init(&runtime.channels,
                                              config,
                                              runtime.buses,
                                              config->bus_count);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&runtime.channels, config->pmic.channel);
    status = autoiot_pmic_init(&runtime.pmic, channel, &config->pmic);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&runtime.channels, config->lcd.channel);
    status = autoiot_lcd_init(&runtime.lcd,
                              channel,
                              &config->lcd,
                              &runtime.user_config.lcd_port);
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_application_init(&runtime.application,
                                      config,
                                      &runtime.pmic,
                                      &runtime.lcd,
                                      runtime.user_config.adjust_parameter);
    if (status != AUTOIOT_OK) {
        return status;
    }
    runtime.application_initialized = 1;
    status = autoiot_server_init();
    if (status != AUTOIOT_OK) {
        return status;
    }
    runtime.server_initialized = 1;
    return autoiot_server_start();
}

static void runtime_deinit(void)
{
    uint32 index;

    if (runtime.server_initialized != 0) {
        autoiot_server_deinit();
    }
    if (runtime.application_initialized != 0) {
        autoiot_application_deinit(&runtime.application);
    }
    for (index = 0u; index < runtime.initialized_buses; ++index) {
        autoiot_i2c_bus_deinit(&runtime.buses[index]);
    }
    if (runtime.simulator_initialized != 0) {
        autoiot_i2c_sim_deinit(&runtime.simulator);
    }
    autoiot_config_file_unload(&runtime.config_file);
    memset(&runtime, 0, sizeof(runtime));
}

static void print_snapshot(void)
{
    uint32 index;

    for (index = 0u; index < AUTOIOT_APPLICATION_TASK_COUNT; ++index) {
        autoiot_task_t *task = autoiot_application_task(&runtime.application,
                                                        index);
        autoiot_task_rte_t rte;
        if ((task != NULL) && (autoiot_task_get_rte(task, &rte) == AUTOIOT_OK)) {
            (void)printf("task[%" PRIu32 "] state=%-7s runs=%" PRIu32
                     " error=%" PRId32 " phase=%" PRIu32 "\n",
                     index,
                     autoiot_task_rte_state_name(rte.state),
                     rte.run_count,
                     rte.last_error,
                     rte.phase);
        }
    }
}

static int32 runtime_has_task_error(void)
{
    uint32 server_index;

    for (server_index = 0u; server_index < autoiot_server_count; ++server_index) {
        autoiot_server_t *server = &autoiot_servers[server_index];
        uint32 task_index;

        for (task_index = 0u; task_index < server->task_count; ++task_index) {
            autoiot_task_rte_t rte;
            if ((autoiot_task_get_rte(&server->tasks[task_index], &rte) ==
                 AUTOIOT_OK) && (rte.state == AUTOIOT_TASK_ERROR)) {
                return 1;
            }
        }
    }
    return 0;
}

static int32 parse_duration(const char *text, uint32 *duration)
{
    char *end = NULL;
    uint64 value;

    errno = 0;
    value = (uint64)strtoul(text, &end, 10);
    if ((errno != 0) || (end == text) || (*end != '\0') || (value > 3600u)) {
        return 0;
    }
    *duration = (uint32)value;
    return 1;
}

static void usage(const char *program)
{
    (void)printf("Usage: %s [--config PATH] [--duration SECONDS]\n", program);
}

int main(int argc, char **argv)
{
    const char *config_path = "config/autoiot.json";
    uint32 duration = 3u;
    uint32 elapsed;
    char error[256];
    autoiot_status_t status;
    int32 result = EXIT_FAILURE;
    int32 index;

    for (index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--config") == 0) {
            if (++index >= argc) {
                usage(argv[0]);
                return EXIT_FAILURE;
            }
            config_path = argv[index];
        } else if (strcmp(argv[index], "--duration") == 0) {
            if ((++index >= argc) || !parse_duration(argv[index], &duration)) {
                usage(argv[0]);
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[index], "--help") == 0) {
            usage(argv[0]);
            return EXIT_SUCCESS;
        } else {
            usage(argv[0]);
            return EXIT_FAILURE;
        }
    }

    status = autoiot_config_load_file(config_path,
                                      &runtime.config_file,
                                      error,
                                      sizeof(error));
    if (status != AUTOIOT_OK) {
        (void)fprintf(stderr, "configuration error: %s\n", error);
        autoiot_config_file_unload(&runtime.config_file);
        return EXIT_FAILURE;
    }
    (void)printf("AutoIot model=%s lcd=%s config=%s\n",
                 runtime.config_file.config.product.model,
                 runtime.config_file.config.product.lcd_variant,
                 config_path);
    status = runtime_init();
    if (status != AUTOIOT_OK) {
        (void)fprintf(stderr, "initialization failed: %" PRId32 "\n", status);
        goto cleanup;
    }
    for (elapsed = 0u; elapsed < duration; ++elapsed) {
        autoiot_osal_sleep_ms(1000u);
        (void)printf("[%" PRIu32 "s]\n", elapsed + 1u);
        print_snapshot();
    }
    status = autoiot_server_stop();
    if (status == AUTOIOT_OK) {
        autoiot_display_status_t display;
        status = autoiot_task_get_status(
            autoiot_application_task(&runtime.application,
                                     AUTOIOT_DISPLAY_TASK_INDEX),
            0u,
            &display,
            sizeof(display));
        if (status == AUTOIOT_OK) {
            (void)printf("display refreshes=%" PRIu32
                         " last_sample=%" PRIu32 " current=%" PRId32 "mA\n",
                         display.refresh_count,
                         display.displayed_sample_sequence,
                         display.current_ma);
        }
    }
    if ((status == AUTOIOT_OK) && (runtime_has_task_error() == 0)) {
        result = EXIT_SUCCESS;
    } else {
        (void)fprintf(stderr, "runtime failed: %" PRId32 "\n", status);
    }

cleanup:
    runtime_deinit();
    return result;
}
