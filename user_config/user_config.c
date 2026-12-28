#include "user_config/user_config.h"

#include <limits.h>
#include <string.h>

static autoiot_status_t lcd_type_a_pre_init(void *context,
                                            autoiot_i2c_channel_t *channel)
{
    const uint8 reset_sequence[] = {0xa0u};
    (void)context;
    return autoiot_i2c_channel_write(channel,
                                     reset_sequence,
                                     sizeof(reset_sequence));
}

static autoiot_status_t lcd_type_a_init(void *context,
                                        autoiot_i2c_channel_t *channel)
{
    const uint8 init_sequence[] = {0x01u, 0x02u};
    (void)context;
    return autoiot_i2c_channel_write(channel, init_sequence, sizeof(init_sequence));
}

static autoiot_status_t lcd_type_b_pre_init(void *context,
                                            autoiot_i2c_channel_t *channel)
{
    const uint8 reset_sequence[] = {0xb0u, 0xb1u};
    (void)context;
    return autoiot_i2c_channel_write(channel,
                                     reset_sequence,
                                     sizeof(reset_sequence));
}

static autoiot_status_t lcd_type_b_init(void *context,
                                        autoiot_i2c_channel_t *channel)
{
    const uint8 init_sequence[] = {0x11u, 0x22u, 0x33u};
    (void)context;
    return autoiot_i2c_channel_write(channel, init_sequence, sizeof(init_sequence));
}

static autoiot_status_t board_driver_init(uint8 controller)
{
    return controller <= 1u ? AUTOIOT_OK : AUTOIOT_ENOTSUP;
}

static autoiot_status_t adjust_parameter(const char *task_name,
                                         int32 *parameter,
                                         const char *model)
{
    if ((task_name == NULL) || (parameter == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if ((strcmp(model, "demo_b") == 0) &&
        (strcmp(task_name, "task1_sample") == 0)) {
        if ((*parameter > INT32_MAX / 2) || (*parameter < INT32_MIN / 2)) {
            return AUTOIOT_EINVAL;
        }
        *parameter *= 2;
    }
    return AUTOIOT_OK;
}

static autoiot_status_t adjust_parameter_a(const char *task_name,
                                           int32 *parameter)
{
    return adjust_parameter(task_name, parameter, "demo_a");
}

static autoiot_status_t adjust_parameter_b(const char *task_name,
                                           int32 *parameter)
{
    return adjust_parameter(task_name, parameter, "demo_b");
}

autoiot_status_t autoiot_user_config_init(
    autoiot_user_config_t *user_config,
    const autoiot_product_config_t *product)
{
    if ((user_config == NULL) || (product == NULL) ||
        (product->model == NULL) || (product->lcd_variant == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if ((strcmp(product->model, "demo_a") != 0) &&
        (strcmp(product->model, "demo_b") != 0)) {
        return AUTOIOT_ENOTSUP;
    }
    memset(user_config, 0, sizeof(*user_config));
    user_config->model = product->model;
    user_config->lcd_variant = product->lcd_variant;
    user_config->driver_init = board_driver_init;
    user_config->adjust_parameter = strcmp(product->model, "demo_b") == 0
        ? adjust_parameter_b
        : adjust_parameter_a;

    if (strcmp(product->lcd_variant, "lcd_type_a") == 0) {
        user_config->lcd_port.pre_init = lcd_type_a_pre_init;
        user_config->lcd_port.write_variant_init = lcd_type_a_init;
        user_config->lcd_port.reset_delay_ms = 2u;
    } else if (strcmp(product->lcd_variant, "lcd_type_b") == 0) {
        user_config->lcd_port.pre_init = lcd_type_b_pre_init;
        user_config->lcd_port.write_variant_init = lcd_type_b_init;
        user_config->lcd_port.reset_delay_ms = 5u;
    } else {
        memset(user_config, 0, sizeof(*user_config));
        return AUTOIOT_ENOTSUP;
    }
    return AUTOIOT_OK;
}
