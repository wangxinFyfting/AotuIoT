#include "middle_ware/pmic.h"

#include <string.h>

#define AUTOIOT_PMIC_REG_CURRENT  0x10u
#define AUTOIOT_PMIC_REG_STATUS   0x12u

static autoiot_status_t read_register16(autoiot_pmic_t *pmic,
                                        uint8 reg,
                                        uint16 *value)
{
    uint8 data[2];
    autoiot_status_t status = autoiot_i2c_channel_write_read(
        pmic->channel, &reg, 1u, data, sizeof(data));

    if (status != AUTOIOT_OK) {
        return status;
    }
    *value = ((uint16)data[0] << 8u) | (uint16)data[1];
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_pmic_init(autoiot_pmic_t *pmic,
                                   autoiot_i2c_channel_t *channel,
                                   const autoiot_pmic_config_t *config)
{
    if ((pmic == NULL) || (channel == NULL) || (config == NULL) ||
        (config->current_limit_ma <= 0) || (config->current_step_ma <= 0) ||
        (config->current_step_ma > config->current_limit_ma)) {
        return AUTOIOT_EINVAL;
    }
    pmic->channel = channel;
    pmic->current_limit_ma = config->current_limit_ma;
    pmic->current_step_ma = config->current_step_ma;
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_pmic_set_current(autoiot_pmic_t *pmic,
                                          int32 current_ma)
{
    uint32 raw;
    uint8 data[3];

    if ((pmic == NULL) || (current_ma < 0) ||
        (current_ma > pmic->current_limit_ma)) {
        return AUTOIOT_EINVAL;
    }
    raw = (uint32)(current_ma / pmic->current_step_ma);
    if (raw > UINT16_MAX) {
        return AUTOIOT_EINVAL;
    }
    data[0] = AUTOIOT_PMIC_REG_CURRENT;
    data[1] = (uint8)(raw >> 8u);
    data[2] = (uint8)(raw & 0xffu);
    return autoiot_i2c_channel_write(pmic->channel, data, sizeof(data));
}

autoiot_status_t autoiot_pmic_get_current(autoiot_pmic_t *pmic,
                                          int32 *current_ma)
{
    uint16 raw;
    autoiot_status_t status;

    if ((pmic == NULL) || (current_ma == NULL)) {
        return AUTOIOT_EINVAL;
    }
    status = read_register16(pmic, AUTOIOT_PMIC_REG_CURRENT, &raw);
    if (status != AUTOIOT_OK) {
        return status;
    }
    *current_ma = (int32)raw * pmic->current_step_ma;
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_pmic_get_power_ready(autoiot_pmic_t *pmic,
                                              int32 *ready)
{
    uint8 reg = AUTOIOT_PMIC_REG_STATUS;
    uint8 status_value;
    autoiot_status_t status;

    if ((pmic == NULL) || (ready == NULL)) {
        return AUTOIOT_EINVAL;
    }
    status = autoiot_i2c_channel_write_read(
        pmic->channel, &reg, 1u, &status_value, 1u);
    if (status != AUTOIOT_OK) {
        return status;
    }
    *ready = (status_value & 1u) != 0u;
    return AUTOIOT_OK;
}
