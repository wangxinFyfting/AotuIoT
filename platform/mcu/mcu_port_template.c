/*
 * MCU/RTOS port template. Copy this file into the product BSP and replace
 * every stub with the selected RTOS, monotonic timer and I2C HAL. It is not
 * part of autoiot_core, so these placeholders never enter a firmware image.
 */
#include "platform/mcu/autoiot_mcu_port.h"

autoiot_osal_thread_t *autoiot_osal_thread_create(
    autoiot_osal_thread_entry_t entry,
    void *argument,
    const char *name,
    uint32 stack_size)
{
    (void)entry; (void)argument; (void)name; (void)stack_size;
    return NULL;
}

autoiot_status_t autoiot_osal_thread_join(autoiot_osal_thread_t *thread)
{
    (void)thread;
    return AUTOIOT_ENOTSUP;
}

autoiot_osal_mutex_t *autoiot_osal_mutex_create(void) { return NULL; }
void autoiot_osal_mutex_destroy(autoiot_osal_mutex_t *mutex) { (void)mutex; }
autoiot_status_t autoiot_osal_mutex_lock(autoiot_osal_mutex_t *mutex)
{
    (void)mutex;
    return AUTOIOT_ENOTSUP;
}
autoiot_status_t autoiot_osal_mutex_unlock(autoiot_osal_mutex_t *mutex)
{
    (void)mutex;
    return AUTOIOT_ENOTSUP;
}
uint64 autoiot_osal_monotonic_ms(void) { return 0u; }
void autoiot_osal_sleep_ms(uint32 milliseconds) { (void)milliseconds; }
void autoiot_osal_sleep_until_ms(uint64 deadline_ms) { (void)deadline_ms; }

/* Supply autoiot_mcu_bsp_t::i2c_ops using the MCU HAL in the BSP as well. */
