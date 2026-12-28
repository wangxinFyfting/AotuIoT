#ifndef AUTOIOT_I2C_CHANNEL_H
#define AUTOIOT_I2C_CHANNEL_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"
#include "driver/i2c.h"

typedef struct {
    const char *name;
    autoiot_i2c_bus_t *bus;
    uint8 address;
} autoiot_i2c_channel_t;

typedef struct {
    autoiot_i2c_channel_t channels[AUTOIOT_CONFIG_MAX_CHANNELS];
    uint32 count;
} autoiot_i2c_channel_manager_t;

autoiot_status_t autoiot_i2c_channel_manager_init(
    autoiot_i2c_channel_manager_t *manager,
    const autoiot_config_t *config,
    autoiot_i2c_bus_t *buses,
    uint32 bus_count);

autoiot_i2c_channel_t *autoiot_i2c_channel_find(
    autoiot_i2c_channel_manager_t *manager,
    const char *name);

autoiot_status_t autoiot_i2c_channel_write(autoiot_i2c_channel_t *channel,
                                           const uint8 *data,
                                           uint32 length);
autoiot_status_t autoiot_i2c_channel_read(autoiot_i2c_channel_t *channel,
                                          uint8 *data,
                                          uint32 length);
autoiot_status_t autoiot_i2c_channel_write_read(autoiot_i2c_channel_t *channel,
                                                const uint8 *write_data,
                                                uint32 write_length,
                                                uint8 *read_data,
                                                uint32 read_length);

#endif
