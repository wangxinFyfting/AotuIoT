#include "middle_ware/i2c_channel.h"
#include "middle_ware/lcd.h"
#include "middle_ware/pmic.h"
#include "platform/posix/config_file_posix.h"
#include "platform/posix/i2c_sim.h"
#include "tests/test_common.h"
#include "user_config/user_config.h"

#include <stdio.h>
#include <string.h>

typedef struct {
    autoiot_i2c_sim_t sim;
    autoiot_i2c_bus_t buses[AUTOIOT_CONFIG_MAX_BUSES];
    autoiot_i2c_channel_manager_t channels;
    autoiot_pmic_t pmic;
    autoiot_lcd_t lcd;
    autoiot_user_config_t user;
    uint32 bus_count;
} fixture_t;

static autoiot_status_t fixture_init(fixture_t *fixture, autoiot_config_t *config)
{
    autoiot_status_t status;
    uint32 index;
    const autoiot_i2c_channel_config_t *channel_config;
    const autoiot_i2c_bus_config_t *bus_config;
    autoiot_i2c_channel_t *channel;

    memset(fixture, 0, sizeof(*fixture));
    status = autoiot_user_config_init(&fixture->user, &config->product);
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_i2c_sim_init(&fixture->sim);
    if (status != AUTOIOT_OK) {
        return status;
    }
    for (index = 0u; index < config->bus_count; ++index) {
        status = autoiot_i2c_bus_init(&fixture->buses[index],
                                      config->buses[index].name,
                                      config->buses[index].controller,
                                      autoiot_i2c_sim_get_ops(),
                                      &fixture->sim);
        if (status != AUTOIOT_OK) {
            return status;
        }
        fixture->bus_count++;
    }
    for (index = 0u; index < 2u; ++index) {
        channel_config = &config->channels[index];
        bus_config = autoiot_config_find_bus(config, channel_config->bus);
        status = autoiot_i2c_sim_attach(&fixture->sim,
                                        bus_config->controller,
                                        channel_config->address,
                                        index == 0u
                                            ? AUTOIOT_I2C_SIM_DEVICE_PMIC
                                            : AUTOIOT_I2C_SIM_DEVICE_LCD);
        if (status != AUTOIOT_OK) {
            return status;
        }
    }
    status = autoiot_i2c_channel_manager_init(&fixture->channels,
                                              config,
                                              fixture->buses,
                                              fixture->bus_count);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&fixture->channels, config->pmic.channel);
    status = autoiot_pmic_init(&fixture->pmic, channel, &config->pmic);
    if (status != AUTOIOT_OK) {
        return status;
    }
    channel = autoiot_i2c_channel_find(&fixture->channels, config->lcd.channel);
    return autoiot_lcd_init(&fixture->lcd,
                            channel,
                            &config->lcd,
                            &fixture->user.lcd_port);
}

static void fixture_deinit(fixture_t *fixture)
{
    uint32 index;
    for (index = 0u; index < fixture->bus_count; ++index) {
        autoiot_i2c_bus_deinit(&fixture->buses[index]);
    }
    autoiot_i2c_sim_deinit(&fixture->sim);
}

static int32 check_write(fixture_t *fixture,
                       uint32 index,
                       const uint8 *expected,
                       uint32 expected_length)
{
    uint8 data[AUTOIOT_I2C_SIM_MAX_WRITE_SIZE];
    uint32 length = sizeof(data);

    CHECK(autoiot_i2c_sim_get_lcd_write(&fixture->sim, 1u, 60u, index,
                                        data, &length) == AUTOIOT_OK);
    CHECK(length == expected_length);
    CHECK(memcmp(data, expected, length) == 0);
    return 0;
}

static int32 test_variant(autoiot_config_t *config, const char *variant)
{
    fixture_t fixture;
    const uint8 type_a_reset[] = {0xa0u};
    const uint8 type_a_init[] = {0x01u, 0x02u};
    const uint8 type_b_reset[] = {0xb0u, 0xb1u};
    const uint8 type_b_init[] = {0x11u, 0x22u, 0x33u};
    const uint8 display_on[] = {0xafu};
    int32 current = 0;
    int32 ready = 0;

    config->product.lcd_variant = variant;
    CHECK(fixture_init(&fixture, config) == AUTOIOT_OK);
    CHECK(strcmp(fixture.channels.channels[0].name, "power") == 0);
    CHECK(fixture.channels.channels[0].bus->controller == 0u);
    CHECK(fixture.channels.channels[0].address == 64u);
    CHECK(fixture.channels.channels[1].bus->controller == 1u);
    CHECK(fixture.channels.channels[1].address == 60u);

    CHECK(autoiot_pmic_set_current(&fixture.pmic, 250) == AUTOIOT_OK);
    CHECK(autoiot_pmic_get_current(&fixture.pmic, &current) == AUTOIOT_OK);
    CHECK(current == 250);
    CHECK(autoiot_pmic_get_power_ready(&fixture.pmic, &ready) == AUTOIOT_OK);
    CHECK(ready == 1);
    autoiot_i2c_sim_set_next_error(&fixture.sim, 0u, 64u, AUTOIOT_ETIME);
    CHECK(autoiot_pmic_set_current(&fixture.pmic, 100) == AUTOIOT_ETIME);
    CHECK(autoiot_pmic_get_current(&fixture.pmic, &current) == AUTOIOT_OK);
    CHECK(current == 250);

    CHECK(autoiot_i2c_sim_lcd_write_count(&fixture.sim, 1u, 60u) == 3u);
    if (strcmp(variant, "lcd_type_a") == 0) {
        CHECK(check_write(&fixture, 0u, type_a_reset, sizeof(type_a_reset)) == 0);
        CHECK(check_write(&fixture, 1u, type_a_init, sizeof(type_a_init)) == 0);
    } else {
        CHECK(check_write(&fixture, 0u, type_b_reset, sizeof(type_b_reset)) == 0);
        CHECK(check_write(&fixture, 1u, type_b_init, sizeof(type_b_init)) == 0);
    }
    CHECK(check_write(&fixture, 2u, display_on, sizeof(display_on)) == 0);
    CHECK(autoiot_lcd_show_status(&fixture.lcd, 7u, 250) == AUTOIOT_OK);
    CHECK(autoiot_lcd_refresh_count(&fixture.lcd) == 1u);
    CHECK(autoiot_i2c_sim_lcd_write_count(&fixture.sim, 1u, 60u) == 4u);
    fixture_deinit(&fixture);
    return 0;
}

int main(void)
{
    autoiot_config_file_t file;
    autoiot_user_config_t user;
    autoiot_product_config_t unsupported = {"unknown", "lcd_type_a"};
    autoiot_product_config_t unsupported_lcd = {"demo_a", "lcd_unknown"};
    char error[256];
    const char *path = AUTOIOT_SOURCE_DIR "/config/autoiot.json";

    CHECK(autoiot_config_load_file(path, &file, error, sizeof(error)) == AUTOIOT_OK);
    CHECK(test_variant(&file.config, "lcd_type_a") == 0);
    CHECK(test_variant(&file.config, "lcd_type_b") == 0);
    CHECK(autoiot_user_config_init(&user, &unsupported) == AUTOIOT_ENOTSUP);
    CHECK(autoiot_user_config_init(&user, &unsupported_lcd) == AUTOIOT_ENOTSUP);
    autoiot_config_file_unload(&file);
    (void)puts("middleware/user_config tests passed");
    return 0;
}
