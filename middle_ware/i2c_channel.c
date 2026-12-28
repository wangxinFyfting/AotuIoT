#include "middle_ware/i2c_channel.h"

#include <string.h>

autoiot_status_t autoiot_i2c_channel_manager_init(
    autoiot_i2c_channel_manager_t *manager,
    const autoiot_config_t *config,
    autoiot_i2c_bus_t *buses,
    uint32 bus_count)
{
    uint32 index;

    if ((manager == NULL) || (config == NULL) || (buses == NULL) ||
        (bus_count < config->bus_count)) {
        return AUTOIOT_EINVAL;
    }
    memset(manager, 0, sizeof(*manager));
    for (index = 0u; index < config->channel_count; ++index) {
        const autoiot_i2c_channel_config_t *channel_config =
            &config->channels[index];
        const autoiot_i2c_bus_config_t *bus_config = autoiot_config_find_bus(
            config, channel_config->bus);
        autoiot_i2c_channel_t *channel = &manager->channels[index];
        uint32 bus_index;

        if (bus_config == NULL) {
            return AUTOIOT_ENOENT;
        }
        channel->bus = NULL;
        for (bus_index = 0u; bus_index < config->bus_count; ++bus_index) {
            if (strcmp(buses[bus_index].name, bus_config->name) == 0) {
                channel->bus = &buses[bus_index];
                break;
            }
        }
        if (channel->bus == NULL) {
            return AUTOIOT_ENOENT;
        }
        channel->name = channel_config->name;
        channel->address = channel_config->address;
    }
    manager->count = config->channel_count;
    return AUTOIOT_OK;
}

autoiot_i2c_channel_t *autoiot_i2c_channel_find(
    autoiot_i2c_channel_manager_t *manager,
    const char *name)
{
    uint32 index;

    if ((manager == NULL) || (name == NULL)) {
        return NULL;
    }
    for (index = 0u; index < manager->count; ++index) {
        if (strcmp(manager->channels[index].name, name) == 0) {
            return &manager->channels[index];
        }
    }
    return NULL;
}

autoiot_status_t autoiot_i2c_channel_write(autoiot_i2c_channel_t *channel,
                                           const uint8 *data,
                                           uint32 length)
{
    if (channel == NULL) {
        return AUTOIOT_EINVAL;
    }
    return autoiot_i2c_bus_write(channel->bus, channel->address, data, length);
}

autoiot_status_t autoiot_i2c_channel_read(autoiot_i2c_channel_t *channel,
                                          uint8 *data,
                                          uint32 length)
{
    if (channel == NULL) {
        return AUTOIOT_EINVAL;
    }
    return autoiot_i2c_bus_read(channel->bus, channel->address, data, length);
}

autoiot_status_t autoiot_i2c_channel_write_read(autoiot_i2c_channel_t *channel,
                                                const uint8 *write_data,
                                                uint32 write_length,
                                                uint8 *read_data,
                                                uint32 read_length)
{
    if (channel == NULL) {
        return AUTOIOT_EINVAL;
    }
    return autoiot_i2c_bus_write_read(channel->bus,
                                      channel->address,
                                      write_data,
                                      write_length,
                                      read_data,
                                      read_length);
}
