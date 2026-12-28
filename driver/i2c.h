#ifndef AUTOIOT_I2C_DRIVER_H
#define AUTOIOT_I2C_DRIVER_H

#include "autoiot_common.h"

typedef struct {
    autoiot_status_t (*init)(void *context, uint8 controller);
    void (*deinit)(void *context, uint8 controller);
    autoiot_status_t (*write)(void *context,
                              uint8 controller,
                              uint8 address,
                              const uint8 *data,
                              uint32 length);
    autoiot_status_t (*read)(void *context,
                             uint8 controller,
                             uint8 address,
                             uint8 *data,
                             uint32 length);
    autoiot_status_t (*write_read)(void *context,
                                   uint8 controller,
                                   uint8 address,
                                   const uint8 *write_data,
                                   uint32 write_length,
                                   uint8 *read_data,
                                   uint32 read_length);
} autoiot_i2c_bus_ops_t;

typedef struct {
    const char *name;
    uint8 controller;
    const autoiot_i2c_bus_ops_t *ops;
    void *context;
} autoiot_i2c_bus_t;

autoiot_status_t autoiot_i2c_bus_init(autoiot_i2c_bus_t *bus,
                                      const char *name,
                                      uint8 controller,
                                      const autoiot_i2c_bus_ops_t *ops,
                                      void *context);
void autoiot_i2c_bus_deinit(autoiot_i2c_bus_t *bus);

autoiot_status_t autoiot_i2c_bus_write(autoiot_i2c_bus_t *bus,
                                       uint8 address,
                                       const uint8 *data,
                                       uint32 length);
autoiot_status_t autoiot_i2c_bus_read(autoiot_i2c_bus_t *bus,
                                      uint8 address,
                                      uint8 *data,
                                      uint32 length);
autoiot_status_t autoiot_i2c_bus_write_read(autoiot_i2c_bus_t *bus,
                                            uint8 address,
                                            const uint8 *write_data,
                                            uint32 write_length,
                                            uint8 *read_data,
                                            uint32 read_length);

#endif
