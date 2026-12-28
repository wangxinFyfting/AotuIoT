#ifndef AUTOIOT_I2C_SIM_H
#define AUTOIOT_I2C_SIM_H

#include "autoiot_common.h"
#include "driver/i2c.h"
#include "platform/autoiot_osal.h"

#define AUTOIOT_I2C_SIM_MAX_DEVICES     4u
#define AUTOIOT_I2C_SIM_MAX_LCD_WRITES 32u
#define AUTOIOT_I2C_SIM_MAX_WRITE_SIZE 160u

typedef enum {
    AUTOIOT_I2C_SIM_DEVICE_PMIC,
    AUTOIOT_I2C_SIM_DEVICE_LCD
} autoiot_i2c_sim_device_type_t;

typedef struct {
    uint32 length;
    uint8 data[AUTOIOT_I2C_SIM_MAX_WRITE_SIZE];
} autoiot_i2c_sim_write_t;

typedef struct {
    int32 used;
    autoiot_i2c_sim_device_type_t type;
    uint8 controller;
    uint8 address;
    uint8 registers[256];
    uint8 pointer;
    autoiot_status_t next_error;
    autoiot_i2c_sim_write_t writes[AUTOIOT_I2C_SIM_MAX_LCD_WRITES];
    uint32 write_count;
} autoiot_i2c_sim_device_t;

typedef struct {
    autoiot_i2c_sim_device_t devices[AUTOIOT_I2C_SIM_MAX_DEVICES];
    autoiot_osal_mutex_t *lock;
} autoiot_i2c_sim_t;

autoiot_status_t autoiot_i2c_sim_init(autoiot_i2c_sim_t *sim);
void autoiot_i2c_sim_deinit(autoiot_i2c_sim_t *sim);
autoiot_status_t autoiot_i2c_sim_attach(autoiot_i2c_sim_t *sim,
                                        uint8 controller,
                                        uint8 address,
                                        autoiot_i2c_sim_device_type_t type);
const autoiot_i2c_bus_ops_t *autoiot_i2c_sim_get_ops(void);

void autoiot_i2c_sim_set_next_error(autoiot_i2c_sim_t *sim,
                                    uint8 controller,
                                    uint8 address,
                                    autoiot_status_t error);
uint32 autoiot_i2c_sim_lcd_write_count(autoiot_i2c_sim_t *sim,
                                       uint8 controller,
                                       uint8 address);
autoiot_status_t autoiot_i2c_sim_get_lcd_write(autoiot_i2c_sim_t *sim,
                                               uint8 controller,
                                               uint8 address,
                                               uint32 index,
                                               uint8 *data,
                                               uint32 *length);

#endif
