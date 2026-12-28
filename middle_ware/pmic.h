#ifndef AUTOIOT_PMIC_H
#define AUTOIOT_PMIC_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"
#include "middle_ware/i2c_channel.h"

typedef struct {
    autoiot_i2c_channel_t *channel;
    int32 current_limit_ma;
    int32 current_step_ma;
} autoiot_pmic_t;

autoiot_status_t autoiot_pmic_init(autoiot_pmic_t *pmic,
                                   autoiot_i2c_channel_t *channel,
                                   const autoiot_pmic_config_t *config);
autoiot_status_t autoiot_pmic_set_current(autoiot_pmic_t *pmic,
                                          int32 current_ma);
autoiot_status_t autoiot_pmic_get_current(autoiot_pmic_t *pmic,
                                          int32 *current_ma);
autoiot_status_t autoiot_pmic_get_power_ready(autoiot_pmic_t *pmic,
                                              int32 *ready);

#endif
