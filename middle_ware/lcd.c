#include "middle_ware/lcd.h"

#include "platform/autoiot_osal.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define AUTOIOT_LCD_DISPLAY_ON 0xafu
#define AUTOIOT_LCD_TEXT_MAX   160u

autoiot_status_t autoiot_lcd_init(autoiot_lcd_t *lcd,
                                  autoiot_i2c_channel_t *channel,
                                  const autoiot_lcd_config_t *config,
                                  const autoiot_lcd_port_ops_t *port)
{
    uint8 display_on = AUTOIOT_LCD_DISPLAY_ON;
    autoiot_status_t status;

    if ((lcd == NULL) || (channel == NULL) || (config == NULL) ||
        (port == NULL) || (port->pre_init == NULL) ||
        (port->write_variant_init == NULL) || (config->width == 0u) ||
        (config->width > AUTOIOT_LCD_TEXT_MAX)) {
        return AUTOIOT_EINVAL;
    }
    memset(lcd, 0, sizeof(*lcd));
    lcd->channel = channel;
    lcd->port = *port;
    lcd->width = config->width;

    status = lcd->port.pre_init(lcd->port.context, channel);
    if (status != AUTOIOT_OK) {
        return status;
    }
    if (lcd->port.reset_delay_ms > 0u) {
        autoiot_osal_sleep_ms(lcd->port.reset_delay_ms);
    }
    status = lcd->port.write_variant_init(lcd->port.context, channel);
    if (status != AUTOIOT_OK) {
        return status;
    }
    return autoiot_i2c_channel_write(channel, &display_on, 1u);
}

autoiot_status_t autoiot_lcd_show_status(autoiot_lcd_t *lcd,
                                         uint32 sample_sequence,
                                         int32 current_ma)
{
    char text[AUTOIOT_LCD_TEXT_MAX];
    int32 length;
    autoiot_status_t status;

    if ((lcd == NULL) || (lcd->channel == NULL)) {
        return AUTOIOT_EINVAL;
    }
    length = snprintf(text,
                      sizeof(text),
                      "S:%" PRIu32 " I:%" PRId32 "mA",
                      sample_sequence,
                      current_ma);
    if ((length < 0) || ((uint32)length >= sizeof(text))) {
        return AUTOIOT_EIO;
    }
    if ((uint32)length > lcd->width) {
        length = (int32)lcd->width;
    }
    status = autoiot_i2c_channel_write(lcd->channel,
                                       (const uint8 *)text,
                                       (uint32)length);
    if (status == AUTOIOT_OK) {
        lcd->refresh_count++;
    }
    return status;
}

uint32 autoiot_lcd_refresh_count(const autoiot_lcd_t *lcd)
{
    return lcd == NULL ? 0u : lcd->refresh_count;
}
