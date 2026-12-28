#include "platform/autoiot_osal.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

struct autoiot_osal_thread {
    pthread_t thread;
    autoiot_osal_thread_entry_t entry;
    void *argument;
};

static void *thread_trampoline(void *argument)
{
    autoiot_osal_thread_t *thread = (autoiot_osal_thread_t *)argument;

    thread->entry(thread->argument);
    return NULL;
}

struct autoiot_osal_mutex {
    pthread_mutex_t mutex;
};

static autoiot_status_t posix_error(int32 error)
{
    switch (error) {
    case 0: return AUTOIOT_OK;
    case EAGAIN: return AUTOIOT_EBUSY;
    case ENOMEM: return AUTOIOT_ENOMEM;
    case EINVAL: return AUTOIOT_EINVAL;
    default: return AUTOIOT_EIO;
    }
}

autoiot_osal_thread_t *autoiot_osal_thread_create(
    autoiot_osal_thread_entry_t entry,
    void *argument,
    const char *name,
    uint32 stack_size)
{
    autoiot_osal_thread_t *thread;
    pthread_attr_t attribute;
    pthread_attr_t *attribute_pointer = NULL;
    int32 result;

    (void)name;
    if (entry == NULL) {
        return NULL;
    }
    thread = (autoiot_osal_thread_t *)calloc(1u, sizeof(*thread));
    if (thread == NULL) {
        return NULL;
    }
    if (stack_size > 0u) {
        if (pthread_attr_init(&attribute) != 0) {
            free(thread);
            return NULL;
        }
        if (pthread_attr_setstacksize(&attribute, stack_size) == 0) {
            attribute_pointer = &attribute;
        }
    }
    thread->entry = entry;
    thread->argument = argument;
    result = pthread_create(&thread->thread, attribute_pointer,
                            thread_trampoline, thread);
    if (attribute_pointer != NULL) {
        (void)pthread_attr_destroy(attribute_pointer);
    } else if (stack_size > 0u) {
        (void)pthread_attr_destroy(&attribute);
    }
    if (result != 0) {
        free(thread);
        return NULL;
    }
    return thread;
}

autoiot_status_t autoiot_osal_thread_join(autoiot_osal_thread_t *thread)
{
    int32 result;

    if (thread == NULL) {
        return AUTOIOT_EINVAL;
    }
    result = pthread_join(thread->thread, NULL);
    if (result != 0) {
        return posix_error(result);
    }
    free(thread);
    return AUTOIOT_OK;
}

autoiot_osal_mutex_t *autoiot_osal_mutex_create(void)
{
    autoiot_osal_mutex_t *mutex =
        (autoiot_osal_mutex_t *)calloc(1u, sizeof(*mutex));

    if (mutex == NULL) {
        return NULL;
    }
    if (pthread_mutex_init(&mutex->mutex, NULL) != 0) {
        free(mutex);
        return NULL;
    }
    return mutex;
}

void autoiot_osal_mutex_destroy(autoiot_osal_mutex_t *mutex)
{
    if (mutex == NULL) {
        return;
    }
    (void)pthread_mutex_destroy(&mutex->mutex);
    free(mutex);
}

autoiot_status_t autoiot_osal_mutex_lock(autoiot_osal_mutex_t *mutex)
{
    if (mutex == NULL) {
        return AUTOIOT_EINVAL;
    }
    return posix_error(pthread_mutex_lock(&mutex->mutex));
}

autoiot_status_t autoiot_osal_mutex_unlock(autoiot_osal_mutex_t *mutex)
{
    if (mutex == NULL) {
        return AUTOIOT_EINVAL;
    }
    return posix_error(pthread_mutex_unlock(&mutex->mutex));
}

uint64 autoiot_osal_monotonic_ms(void)
{
    struct timespec now;

    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return 0u;
    }
    return ((uint64)now.tv_sec * 1000u) + ((uint64)now.tv_nsec / 1000000u);
}

void autoiot_osal_sleep_ms(uint32 milliseconds)
{
    struct timespec delay;

    delay.tv_sec = (time_t)(milliseconds / 1000u);
    delay.tv_nsec = (milliseconds % 1000u) * 1000000u;
    while (nanosleep(&delay, &delay) != 0) {
        if (errno != EINTR) {
            break;
        }
    }
}

void autoiot_osal_sleep_until_ms(uint64 deadline_ms)
{
    for (;;) {
        uint64 now = autoiot_osal_monotonic_ms();
        uint64 remaining;

        if (now >= deadline_ms) {
            return;
        }
        remaining = deadline_ms - now;
        if (remaining > UINT32_MAX) {
            autoiot_osal_sleep_ms(UINT32_MAX);
        } else {
            autoiot_osal_sleep_ms((uint32)remaining);
        }
    }
}
