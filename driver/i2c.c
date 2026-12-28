#include "driver/i2c.h"

#include <string.h>

autoiot_status_t autoiot_i2c_bus_init(autoiot_i2c_bus_t *bus,
                                      const char *name,
                                      uint8 controller,
                                      const autoiot_i2c_bus_ops_t *ops,
                                      void *context)
{
    autoiot_status_t status;

    if ((bus == NULL) || (name == NULL) || (ops == NULL) ||
        (ops->write == NULL) || (ops->read == NULL) ||
        (ops->write_read == NULL)) {
        return AUTOIOT_EINVAL;
    }
    memset(bus, 0, sizeof(*bus));
    bus->name = name;
    bus->controller = controller;
    bus->ops = ops;
    bus->context = context;
    if (ops->init != NULL) {
        status = ops->init(context, controller);
        if (status != AUTOIOT_OK) {
            memset(bus, 0, sizeof(*bus));
            return status;
        }
    }
    return AUTOIOT_OK;
}

void autoiot_i2c_bus_deinit(autoiot_i2c_bus_t *bus)
{
    if ((bus != NULL) && (bus->ops != NULL) && (bus->ops->deinit != NULL)) {
        bus->ops->deinit(bus->context, bus->controller);
    }
}

autoiot_status_t autoiot_i2c_bus_write(autoiot_i2c_bus_t *bus,
                                       uint8 address,
                                       const uint8 *data,
                                       uint32 length)
{
    if ((bus == NULL) || (bus->ops == NULL) || (address > 0x7fu) ||
        (data == NULL) || (length == 0u)) {
        return AUTOIOT_EINVAL;
    }
    return bus->ops->write(bus->context, bus->controller, address, data, length);
}

autoiot_status_t autoiot_i2c_bus_read(autoiot_i2c_bus_t *bus,
                                      uint8 address,
                                      uint8 *data,
                                      uint32 length)
{
    if ((bus == NULL) || (bus->ops == NULL) || (address > 0x7fu) ||
        (data == NULL) || (length == 0u)) {
        return AUTOIOT_EINVAL;
    }
    return bus->ops->read(bus->context, bus->controller, address, data, length);
}

autoiot_status_t autoiot_i2c_bus_write_read(autoiot_i2c_bus_t *bus,
                                            uint8 address,
                                            const uint8 *write_data,
                                            uint32 write_length,
                                            uint8 *read_data,
                                            uint32 read_length)
{
    if ((bus == NULL) || (bus->ops == NULL) || (address > 0x7fu) ||
        (write_data == NULL) || (write_length == 0u) ||
        (read_data == NULL) || (read_length == 0u)) {
        return AUTOIOT_EINVAL;
    }
    return bus->ops->write_read(bus->context,
                                bus->controller,
                                address,
                                write_data,
                                write_length,
                                read_data,
                                read_length);
}
