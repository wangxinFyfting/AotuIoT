#ifndef AUTOIOT_OSAL_H
#define AUTOIOT_OSAL_H

#include "autoiot_common.h"

typedef struct autoiot_osal_thread autoiot_osal_thread_t;
typedef struct autoiot_osal_mutex autoiot_osal_mutex_t;
typedef void (*autoiot_osal_thread_entry_t)(void *argument);

autoiot_osal_thread_t *autoiot_osal_thread_create(
    autoiot_osal_thread_entry_t entry,
    void *argument,
    const char *name,
    uint32 stack_size);

/* A successful join also releases the thread object. */
autoiot_status_t autoiot_osal_thread_join(autoiot_osal_thread_t *thread);

autoiot_osal_mutex_t *autoiot_osal_mutex_create(void);
void autoiot_osal_mutex_destroy(autoiot_osal_mutex_t *mutex);
autoiot_status_t autoiot_osal_mutex_lock(autoiot_osal_mutex_t *mutex);
autoiot_status_t autoiot_osal_mutex_unlock(autoiot_osal_mutex_t *mutex);

uint64 autoiot_osal_monotonic_ms(void);
void autoiot_osal_sleep_ms(uint32 milliseconds);
void autoiot_osal_sleep_until_ms(uint64 deadline_ms);

#endif
