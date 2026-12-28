#include "platform/posix/i2c_sim.h"

#include <string.h>

#define AUTOIOT_PMIC_REG_STATUS 0x12u

static autoiot_i2c_sim_device_t *find_device(autoiot_i2c_sim_t *sim,
                                             uint8 controller,
                                             uint8 address)
{
    uint32 index;

    for (index = 0u; index < AUTOIOT_I2C_SIM_MAX_DEVICES; ++index) {
        autoiot_i2c_sim_device_t *device = &sim->devices[index];
        if ((device->used != 0) && (device->controller == controller) &&
            (device->address == address)) {
            return device;
        }
    }
    return NULL;
}

static autoiot_status_t take_error(autoiot_i2c_sim_device_t *device)
{
    autoiot_status_t error = device->next_error;
    device->next_error = AUTOIOT_OK;
    return error;
}

static autoiot_status_t write_locked(autoiot_i2c_sim_device_t *device,
                                     const uint8 *data,
                                     uint32 length)
{
    if (device->type == AUTOIOT_I2C_SIM_DEVICE_LCD) {
        autoiot_i2c_sim_write_t *write;
        if (length > AUTOIOT_I2C_SIM_MAX_WRITE_SIZE) {
            return AUTOIOT_EINVAL;
        }
        write = &device->writes[device->write_count++ %
                                AUTOIOT_I2C_SIM_MAX_LCD_WRITES];
        write->length = length;
        memcpy(write->data, data, length);
        return AUTOIOT_OK;
    }
    device->pointer = data[0];
    if (length > 1u) {
        uint32 index;
        for (index = 1u; index < length; ++index) {
            device->registers[device->pointer++] = data[index];
        }
    }
    return AUTOIOT_OK;
}

static autoiot_status_t read_locked(autoiot_i2c_sim_device_t *device,
                                    uint8 *data,
                                    uint32 length)
{
    uint32 index;

    if (device->type != AUTOIOT_I2C_SIM_DEVICE_PMIC) {
        return AUTOIOT_ENOTSUP;
    }
    for (index = 0u; index < length; ++index) {
        data[index] = device->registers[device->pointer++];
    }
    return AUTOIOT_OK;
}

static autoiot_status_t sim_write(void *context,
                                  uint8 controller,
                                  uint8 address,
                                  const uint8 *data,
                                  uint32 length)
{
    autoiot_i2c_sim_t *sim = (autoiot_i2c_sim_t *)context;
    autoiot_i2c_sim_device_t *device;
    autoiot_status_t status;

    if ((sim == NULL) || (sim->lock == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    device = find_device(sim, controller, address);
    if (device == NULL) {
        status = AUTOIOT_ENOENT;
    } else {
        status = take_error(device);
        if (status == AUTOIOT_OK) {
            status = write_locked(device, data, length);
        }
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return status;
}

static autoiot_status_t sim_read(void *context,
                                 uint8 controller,
                                 uint8 address,
                                 uint8 *data,
                                 uint32 length)
{
    autoiot_i2c_sim_t *sim = (autoiot_i2c_sim_t *)context;
    autoiot_i2c_sim_device_t *device;
    autoiot_status_t status;

    if ((sim == NULL) || (sim->lock == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    device = find_device(sim, controller, address);
    if (device == NULL) {
        status = AUTOIOT_ENOENT;
    } else {
        status = take_error(device);
        if (status == AUTOIOT_OK) {
            status = read_locked(device, data, length);
        }
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return status;
}

static autoiot_status_t sim_write_read(void *context,
                                       uint8 controller,
                                       uint8 address,
                                       const uint8 *write_data,
                                       uint32 write_length,
                                       uint8 *read_data,
                                       uint32 read_length)
{
    autoiot_i2c_sim_t *sim = (autoiot_i2c_sim_t *)context;
    autoiot_i2c_sim_device_t *device;
    autoiot_status_t status;

    if ((sim == NULL) || (sim->lock == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    device = find_device(sim, controller, address);
    if (device == NULL) {
        status = AUTOIOT_ENOENT;
    } else {
        status = take_error(device);
        if (status == AUTOIOT_OK) {
            status = write_locked(device, write_data, write_length);
        }
        if (status == AUTOIOT_OK) {
            status = read_locked(device, read_data, read_length);
        }
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return status;
}

autoiot_status_t autoiot_i2c_sim_init(autoiot_i2c_sim_t *sim)
{
    if (sim == NULL) {
        return AUTOIOT_EINVAL;
    }
    memset(sim, 0, sizeof(*sim));
    sim->lock = autoiot_osal_mutex_create();
    return sim->lock == NULL ? AUTOIOT_ENOMEM : AUTOIOT_OK;
}

void autoiot_i2c_sim_deinit(autoiot_i2c_sim_t *sim)
{
    if (sim == NULL) {
        return;
    }
    autoiot_osal_mutex_destroy(sim->lock);
    sim->lock = NULL;
}

autoiot_status_t autoiot_i2c_sim_attach(autoiot_i2c_sim_t *sim,
                                        uint8 controller,
                                        uint8 address,
                                        autoiot_i2c_sim_device_type_t type)
{
    autoiot_i2c_sim_device_t *device = NULL;
    uint32 index;

    if ((sim == NULL) || (sim->lock == NULL) || (address > 0x7fu)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    if (find_device(sim, controller, address) != NULL) {
        (void)autoiot_osal_mutex_unlock(sim->lock);
        return AUTOIOT_EBUSY;
    }
    for (index = 0u; index < AUTOIOT_I2C_SIM_MAX_DEVICES; ++index) {
        if (sim->devices[index].used == 0) {
            device = &sim->devices[index];
            break;
        }
    }
    if (device == NULL) {
        (void)autoiot_osal_mutex_unlock(sim->lock);
        return AUTOIOT_ENOMEM;
    }
    memset(device, 0, sizeof(*device));
    device->used = 1;
    device->type = type;
    device->controller = controller;
    device->address = address;
    if (type == AUTOIOT_I2C_SIM_DEVICE_PMIC) {
        device->registers[AUTOIOT_PMIC_REG_STATUS] = 1u;
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return AUTOIOT_OK;
}

const autoiot_i2c_bus_ops_t *autoiot_i2c_sim_get_ops(void)
{
    static const autoiot_i2c_bus_ops_t ops = {
        NULL,
        NULL,
        sim_write,
        sim_read,
        sim_write_read
    };
    return &ops;
}

void autoiot_i2c_sim_set_next_error(autoiot_i2c_sim_t *sim,
                                    uint8 controller,
                                    uint8 address,
                                    autoiot_status_t error)
{
    autoiot_i2c_sim_device_t *device;

    if ((sim == NULL) || (sim->lock == NULL)) {
        return;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return;
    }
    device = find_device(sim, controller, address);
    if (device != NULL) {
        device->next_error = error;
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
}

uint32 autoiot_i2c_sim_lcd_write_count(autoiot_i2c_sim_t *sim,
                                       uint8 controller,
                                       uint8 address)
{
    autoiot_i2c_sim_device_t *device;
    uint32 count = 0u;

    if ((sim == NULL) || (sim->lock == NULL) ||
        (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK)) {
        return 0u;
    }
    device = find_device(sim, controller, address);
    if ((device != NULL) && (device->type == AUTOIOT_I2C_SIM_DEVICE_LCD)) {
        count = device->write_count;
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return count;
}

autoiot_status_t autoiot_i2c_sim_get_lcd_write(autoiot_i2c_sim_t *sim,
                                               uint8 controller,
                                               uint8 address,
                                               uint32 index,
                                               uint8 *data,
                                               uint32 *length)
{
    autoiot_i2c_sim_device_t *device;
    autoiot_i2c_sim_write_t *write;
    autoiot_status_t status = AUTOIOT_OK;

    if ((sim == NULL) || (sim->lock == NULL) || (data == NULL) ||
        (length == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(sim->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    device = find_device(sim, controller, address);
    if ((device == NULL) || (device->type != AUTOIOT_I2C_SIM_DEVICE_LCD)) {
        status = AUTOIOT_ENOENT;
    } else if ((index >= device->write_count) ||
               ((device->write_count > AUTOIOT_I2C_SIM_MAX_LCD_WRITES) &&
                (index < device->write_count - AUTOIOT_I2C_SIM_MAX_LCD_WRITES))) {
        status = AUTOIOT_ENOENT;
    } else {
        write = &device->writes[index % AUTOIOT_I2C_SIM_MAX_LCD_WRITES];
        if (*length < write->length) {
            *length = write->length;
            status = AUTOIOT_ENOMEM;
        } else {
            memcpy(data, write->data, write->length);
            *length = write->length;
        }
    }
    (void)autoiot_osal_mutex_unlock(sim->lock);
    return status;
}
