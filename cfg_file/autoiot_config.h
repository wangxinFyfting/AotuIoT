#ifndef AUTOIOT_CONFIG_H
#define AUTOIOT_CONFIG_H

#include "autoiot_common.h"

#define AUTOIOT_CONFIG_MAX_SERVICES   8u
#define AUTOIOT_CONFIG_MAX_TASKS     16u
#define AUTOIOT_CONFIG_MAX_BUSES      4u
#define AUTOIOT_CONFIG_MAX_CHANNELS   8u

typedef struct {
    const char *name;
    const char *service;
    const char *dependency;
    int32 parameter;
} autoiot_task_config_t;

typedef struct {
    const char *name;
    uint32 period_ms;
    const char *task_names[AUTOIOT_CONFIG_MAX_TASKS];
    uint32 task_count;
} autoiot_service_config_t;

typedef struct {
    const char *name;
    uint8 controller;
} autoiot_i2c_bus_config_t;

typedef struct {
    const char *name;
    const char *bus;
    uint8 address;
} autoiot_i2c_channel_config_t;

typedef struct {
    const char *channel;
    int32 current_limit_ma;
    int32 current_step_ma;
} autoiot_pmic_config_t;

typedef struct {
    const char *channel;
    uint32 width;
} autoiot_lcd_config_t;

typedef struct {
    const char *model;
    const char *lcd_variant;
} autoiot_product_config_t;

typedef struct {
    autoiot_product_config_t product;
    autoiot_service_config_t services[AUTOIOT_CONFIG_MAX_SERVICES];
    uint32 service_count;
    autoiot_i2c_bus_config_t buses[AUTOIOT_CONFIG_MAX_BUSES];
    uint32 bus_count;
    autoiot_i2c_channel_config_t channels[AUTOIOT_CONFIG_MAX_CHANNELS];
    uint32 channel_count;
    autoiot_pmic_config_t pmic;
    autoiot_lcd_config_t lcd;
    autoiot_task_config_t tasks[AUTOIOT_CONFIG_MAX_TASKS];
    uint32 task_count;
} autoiot_config_t;

const autoiot_service_config_t *autoiot_config_find_service(
    const autoiot_config_t *config,
    const char *name);

const autoiot_task_config_t *autoiot_config_find_task(
    const autoiot_config_t *config,
    const char *name);

const autoiot_i2c_bus_config_t *autoiot_config_find_bus(
    const autoiot_config_t *config,
    const char *name);

const autoiot_i2c_channel_config_t *autoiot_config_find_channel(
    const autoiot_config_t *config,
    const char *name);

#endif
