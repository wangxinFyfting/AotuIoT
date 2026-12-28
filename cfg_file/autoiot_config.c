#include "cfg_file/autoiot_config.h"

#include <string.h>

const autoiot_service_config_t *autoiot_config_find_service(
    const autoiot_config_t *config,
    const char *name)
{
    uint32 index;

    if ((config == NULL) || (name == NULL)) {
        return NULL;
    }
    for (index = 0u; index < config->service_count; ++index) {
        if (strcmp(config->services[index].name, name) == 0) {
            return &config->services[index];
        }
    }
    return NULL;
}

const autoiot_task_config_t *autoiot_config_find_task(
    const autoiot_config_t *config,
    const char *name)
{
    uint32 index;

    if ((config == NULL) || (name == NULL)) {
        return NULL;
    }
    for (index = 0u; index < config->task_count; ++index) {
        if (strcmp(config->tasks[index].name, name) == 0) {
            return &config->tasks[index];
        }
    }
    return NULL;
}

const autoiot_i2c_bus_config_t *autoiot_config_find_bus(
    const autoiot_config_t *config,
    const char *name)
{
    uint32 index;

    if ((config == NULL) || (name == NULL)) {
        return NULL;
    }
    for (index = 0u; index < config->bus_count; ++index) {
        if (strcmp(config->buses[index].name, name) == 0) {
            return &config->buses[index];
        }
    }
    return NULL;
}

const autoiot_i2c_channel_config_t *autoiot_config_find_channel(
    const autoiot_config_t *config,
    const char *name)
{
    uint32 index;

    if ((config == NULL) || (name == NULL)) {
        return NULL;
    }
    for (index = 0u; index < config->channel_count; ++index) {
        if (strcmp(config->channels[index].name, name) == 0) {
            return &config->channels[index];
        }
    }
    return NULL;
}
