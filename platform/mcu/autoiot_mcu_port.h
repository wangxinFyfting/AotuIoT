#ifndef AUTOIOT_MCU_PORT_H
#define AUTOIOT_MCU_PORT_H

#include "cfg_file/config_loader.h"
#include "driver/i2c.h"
#include "platform/autoiot_osal.h"

/* Implement autoiot_osal_* with the selected RTOS and tick timer. */
typedef struct {
    autoiot_i2c_bus_ops_t i2c_ops;
    void *i2c_context;
} autoiot_mcu_bsp_t;

#endif
