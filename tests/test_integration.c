#include "application/app_tasks.h"
#include "platform/posix/config_file_posix.h"
#include "platform/posix/i2c_sim.h"
#include "server/server.h"
#include "tests/test_common.h"
#include "user_config/user_config.h"

#include <string.h>

typedef struct {
    autoiot_user_config_t user;
    autoiot_i2c_sim_t sim;
    autoiot_i2c_bus_t buses[AUTOIOT_CONFIG_MAX_BUSES];
    autoiot_i2c_channel_manager_t channels;
    autoiot_pmic_t pmic;
    autoiot_lcd_t lcd;
    autoiot_application_t application;
    uint32 bus_count;
    int32 sim_initialized;
    int32 app_initialized;
    int32 server_initialized;
} system_fixture_t;

static system_fixture_t system_fixture;

static autoiot_status_t system_init(autoiot_config_t *config)
{
    autoiot_status_t status;
    uint32 index;
    autoiot_i2c_channel_t *channel;

    memset(&system_fixture, 0, sizeof(system_fixture));
    status = autoiot_user_config_init(&system_fixture.user, &config->product);
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_i2c_sim_init(&system_fixture.sim);
    if (status != AUTOIOT_OK) {
        return status;
    }
    system_fixture.sim_initialized = 1;
    for (index = 0u; index < config->bus_count; ++index) {
        status = system_fixture.user.driver_init(config->buses[index].controller);
        if (status == AUTOIOT_OK) {
            status = autoiot_i2c_bus_init(&system_fixture.buses[index],
                                          config->buses[index].name,
                                          config->buses[index].controller,
                                          autoiot_i2c_sim_get_ops(),
                                          &system_fixture.sim);
        }
        if (status != AUTOIOT_OK) {
            return status;
        }
        system_fixture.bus_count++;
    }
    for (index = 0u; index < config->channel_count; ++index) {
        const autoiot_i2c_channel_config_t *channel_config = &config->channels[index];
        const autoiot_i2c_bus_config_t *bus_config =
            autoiot_config_find_bus(config, channel_config->bus);
        autoiot_i2c_sim_device_type_t type =
            strcmp(channel_config->name, config->pmic.channel) == 0
                ? AUTOIOT_I2C_SIM_DEVICE_PMIC
                : AUTOIOT_I2C_SIM_DEVICE_LCD;
        status = autoiot_i2c_sim_attach(&system_fixture.sim,
                                        bus_config->controller,
                                        channel_config->address,
                                        type);
        if (status != AUTOIOT_OK) {
            return status;
        }
    }
    status = autoiot_i2c_channel_manager_init(&system_fixture.channels,
                                              config,
                                              system_fixture.buses,
                                              system_fixture.bus_count);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&system_fixture.channels,
                                       config->pmic.channel);
    status = autoiot_pmic_init(&system_fixture.pmic, channel, &config->pmic);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&system_fixture.channels,
                                       config->lcd.channel);
    status = autoiot_lcd_init(&system_fixture.lcd,
                              channel,
                              &config->lcd,
                              &system_fixture.user.lcd_port);
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_application_init(&system_fixture.application,
                                      config,
                                      &system_fixture.pmic,
                                      &system_fixture.lcd,
                                      system_fixture.user.adjust_parameter);
    if (status != AUTOIOT_OK) {
        return status;
    }
    system_fixture.app_initialized = 1;
    status = autoiot_server_init();
    if (status != AUTOIOT_OK) {
        return status;
    }
    system_fixture.server_initialized = 1;
    return AUTOIOT_OK;
}

static void system_deinit(void)
{
    uint32 index;

    if (system_fixture.server_initialized != 0) {
        autoiot_server_deinit();
    }
    if (system_fixture.app_initialized != 0) {
        autoiot_application_deinit(&system_fixture.application);
    }
    for (index = 0u; index < system_fixture.bus_count; ++index) {
        autoiot_i2c_bus_deinit(&system_fixture.buses[index]);
    }
    if (system_fixture.sim_initialized != 0) {
        autoiot_i2c_sim_deinit(&system_fixture.sim);
    }
}

int main(void)
{
    autoiot_config_file_t file;
    autoiot_task_t *sample_task;
    autoiot_task_t *power_task;
    autoiot_task_t *display_task;
    autoiot_task_rte_t rte;
    autoiot_sample_status_t sample;
    autoiot_power_status_t power;
    autoiot_display_status_t display;
    autoiot_server_snapshot_t server_snapshot;
    char error[256];
    uint32 index;
    uint32 lcd_writes;
    const char *path = AUTOIOT_SOURCE_DIR "/config/autoiot.json";

    CHECK(autoiot_config_load_file(path, &file, error, sizeof(error)) == AUTOIOT_OK);
    CHECK(system_init(&file.config) == AUTOIOT_OK);
    sample_task = autoiot_application_task(&system_fixture.application,
                                           AUTOIOT_SAMPLE_TASK_INDEX);
    power_task = autoiot_application_task(&system_fixture.application,
                                          AUTOIOT_POWER_TASK_INDEX);
    display_task = autoiot_application_task(&system_fixture.application,
                                            AUTOIOT_DISPLAY_TASK_INDEX);
    CHECK(sample_task != NULL);
    CHECK(power_task != NULL);
    CHECK(display_task != NULL);
    CHECK(system_fixture.application.power_context.dependency == sample_task);
    CHECK(system_fixture.application.display_context.dependency == power_task);
    CHECK(autoiot_application_task(&system_fixture.application, 99u) == NULL);

    CHECK(autoiot_task_execute(power_task) == AUTOIOT_TASK_RESULT_WAITING);
    CHECK(autoiot_task_execute(display_task) == AUTOIOT_TASK_RESULT_WAITING);
    CHECK(autoiot_task_get_rte(power_task, &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_WAITING);
    CHECK(autoiot_lcd_refresh_count(&system_fixture.lcd) == 0u);

    CHECK(autoiot_server_start() == AUTOIOT_OK);
    autoiot_osal_sleep_ms(2400u);
    CHECK(autoiot_server_stop() == AUTOIOT_OK);

    CHECK(autoiot_task_get_status(sample_task,
                                  0u,
                                  &sample,
                                  sizeof(sample)) == AUTOIOT_OK);
    CHECK(autoiot_task_get_status(power_task,
                                  0u,
                                  &power,
                                  sizeof(power)) == AUTOIOT_OK);
    CHECK(autoiot_task_get_status(display_task,
                                  0u,
                                  &display,
                                  sizeof(display)) == AUTOIOT_OK);
    CHECK(sample.sample_sequence >= 150u);
    CHECK(power.power_ready == 1);
    CHECK(power.current_ma == 250);
    CHECK(power.sample_sequence > 0u);
    CHECK(display.refresh_count >= 1u);
    CHECK(display.displayed_sample_sequence > 0u);
    CHECK(display.current_ma == 250);
    CHECK(autoiot_lcd_refresh_count(&system_fixture.lcd) == display.refresh_count);

    lcd_writes = autoiot_i2c_sim_lcd_write_count(&system_fixture.sim, 1u, 60u);
    CHECK(lcd_writes == 3u + display.refresh_count);
    CHECK(autoiot_server_count == 3u);
    CHECK(autoiot_server_get_snapshot(&autoiot_servers[0],
                                      &server_snapshot) == AUTOIOT_OK);
    CHECK(server_snapshot.running == 0);
    CHECK(server_snapshot.cycle_count >= 150u);
    CHECK(autoiot_server_get_snapshot(&autoiot_servers[1],
                                      &server_snapshot) == AUTOIOT_OK);
    CHECK(server_snapshot.cycle_count >= 15u);
    CHECK(autoiot_server_get_snapshot(&autoiot_servers[2],
                                      &server_snapshot) == AUTOIOT_OK);
    CHECK(server_snapshot.cycle_count >= 2u);

    for (index = 0u; index < autoiot_server_count; ++index) {
        autoiot_server_t *server = &autoiot_servers[index];
        uint32 task_index;

        for (task_index = 0u; task_index < server->task_count; ++task_index) {
            CHECK(autoiot_task_get_rte(&server->tasks[task_index], &rte) == AUTOIOT_OK);
            CHECK(rte.state != AUTOIOT_TASK_ERROR);
            CHECK(rte.run_count > 0u);
        }
    }
    system_fixture.application.sample_context.current_value = INT32_MAX;
    system_fixture.application.sample_context.step = 1;
    CHECK(autoiot_task_execute(sample_task) ==
          AUTOIOT_TASK_RESULT_READY);
    CHECK(autoiot_task_get_status(sample_task,
                                  0u,
                                  &sample,
                                  sizeof(sample)) == AUTOIOT_OK);
    CHECK(sample.sample_value == INT32_MIN);

    system_fixture.application.sample_context.current_value = INT32_MIN;
    system_fixture.application.sample_context.step = -1;
    CHECK(autoiot_task_execute(sample_task) ==
          AUTOIOT_TASK_RESULT_READY);
    CHECK(autoiot_task_get_status(sample_task,
                                  0u,
                                  &sample,
                                  sizeof(sample)) == AUTOIOT_OK);
    CHECK(sample.sample_value == INT32_MAX);

    system_deinit();
    autoiot_config_file_unload(&file);
    (void)puts("three-service integration test passed");
    return 0;
}
