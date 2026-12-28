#ifndef AUTOIOT_LCD_H
#define AUTOIOT_LCD_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"
#include "middle_ware/i2c_channel.h"

typedef struct {
    autoiot_status_t (*pre_init)(void *context,
                                 autoiot_i2c_channel_t *channel);
    autoiot_status_t (*write_variant_init)(void *context,
                                           autoiot_i2c_channel_t *channel);
    uint32 reset_delay_ms;
    void *context;
} autoiot_lcd_port_ops_t;

typedef struct {
    autoiot_i2c_channel_t *channel;
    autoiot_lcd_port_ops_t port;
    uint32 width;
    uint32 refresh_count;
} autoiot_lcd_t;

autoiot_status_t autoiot_lcd_init(autoiot_lcd_t *lcd,
                                  autoiot_i2c_channel_t *channel,
                                  const autoiot_lcd_config_t *config,
                                  const autoiot_lcd_port_ops_t *port);
autoiot_status_t autoiot_lcd_show_status(autoiot_lcd_t *lcd,
                                         uint32 sample_sequence,
                                         int32 current_ma);
uint32 autoiot_lcd_refresh_count(const autoiot_lcd_t *lcd);

#endif
