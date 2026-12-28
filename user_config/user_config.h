#ifndef AUTOIOT_USER_CONFIG_H
#define AUTOIOT_USER_CONFIG_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"
#include "middle_ware/lcd.h"

typedef autoiot_status_t (*autoiot_user_driver_init_t)(uint8 controller);
typedef autoiot_status_t (*autoiot_user_adjust_parameter_t)(
    const char *task_name,
    int32 *parameter);

typedef struct {
    const char *model;
    const char *lcd_variant;
    autoiot_lcd_port_ops_t lcd_port;
    autoiot_user_driver_init_t driver_init;
    autoiot_user_adjust_parameter_t adjust_parameter;
} autoiot_user_config_t;

autoiot_status_t autoiot_user_config_init(
    autoiot_user_config_t *user_config,
    const autoiot_product_config_t *product);

#endif
