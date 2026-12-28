#include "server/server.h"

#define AUTOIOT_SERVER_STACK_SIZE (32u * 1024u)

static int32 server_should_stop(autoiot_server_t *server)
{
    int32 stop;

    if (autoiot_osal_mutex_lock(server->lock) != AUTOIOT_OK) {
        return 1;
    }
    stop = server->stop_requested;
    (void)autoiot_osal_mutex_unlock(server->lock);
    return stop;
}

static void server_thread(void *argument)
{
    autoiot_server_t *server = (autoiot_server_t *)argument;
    uint64 deadline = autoiot_osal_monotonic_ms();

    while (!server_should_stop(server)) {
        uint32 index;
        uint64 now;

        for (index = 0u; index < server->task_count; ++index) {
            if (server_should_stop(server)) {
                break;
            }
            (void)autoiot_task_execute(&server->tasks[index]);
        }
        if (autoiot_osal_mutex_lock(server->lock) == AUTOIOT_OK) {
            server->cycle_count++;
            (void)autoiot_osal_mutex_unlock(server->lock);
        }
        deadline += server->period_ms;
        now = autoiot_osal_monotonic_ms();
        if (deadline <= now) {
            deadline = now + server->period_ms;
        }
        autoiot_osal_sleep_until_ms(deadline);
    }
    if (autoiot_osal_mutex_lock(server->lock) == AUTOIOT_OK) {
        server->running = 0;
        (void)autoiot_osal_mutex_unlock(server->lock);
    }
}

autoiot_status_t autoiot_server_init(void)
{
    uint32 server_index;

    for (server_index = 0u; server_index < autoiot_server_count; ++server_index) {
        autoiot_server_t *server = &autoiot_servers[server_index];
        uint32 task_index;

        if ((server->lock != NULL) || (server->thread != NULL)) {
            return AUTOIOT_EBUSY;
        }
        if ((server->index != server_index) || (server->period_ms == 0u) ||
            (server->task_count == 0u) ||
            (server->task_count > AUTOIOT_SERVER_MAX_TASKS)) {
            return AUTOIOT_EINVAL;
        }
        for (task_index = 0u; task_index < server->task_count; ++task_index) {
            autoiot_task_t *task = &server->tasks[task_index];
            if ((task->body.run == NULL) ||
                (task->body.rte.state == AUTOIOT_TASK_DISABLED)) {
                return AUTOIOT_EINVAL;
            }
        }
    }

    for (server_index = 0u; server_index < autoiot_server_count; ++server_index) {
        autoiot_server_t *server = &autoiot_servers[server_index];

        server->thread = NULL;
        server->stop_requested = 0;
        server->running = 0;
        server->cycle_count = 0u;
        server->lock = autoiot_osal_mutex_create();
        if (server->lock == NULL) {
            autoiot_server_deinit();
            return AUTOIOT_ENOMEM;
        }
    }
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_server_start(void)
{
    uint32 index;

    for (index = 0u; index < autoiot_server_count; ++index) {
        autoiot_server_t *server = &autoiot_servers[index];

        if ((server->thread != NULL) || (server->running != 0)) {
            (void)autoiot_server_stop();
            return AUTOIOT_EBUSY;
        }
        if (autoiot_osal_mutex_lock(server->lock) != AUTOIOT_OK) {
            (void)autoiot_server_stop();
            return AUTOIOT_EIO;
        }
        server->stop_requested = 0;
        server->running = 1;
        (void)autoiot_osal_mutex_unlock(server->lock);
        server->thread = autoiot_osal_thread_create(
            server_thread, server, NULL, AUTOIOT_SERVER_STACK_SIZE);
        if (server->thread == NULL) {
            if (autoiot_osal_mutex_lock(server->lock) == AUTOIOT_OK) {
                server->running = 0;
                (void)autoiot_osal_mutex_unlock(server->lock);
            }
            (void)autoiot_server_stop();
            return AUTOIOT_ENOMEM;
        }
    }
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_server_stop(void)
{
    autoiot_status_t first_error = AUTOIOT_OK;
    uint32 index;

    for (index = 0u; index < autoiot_server_count; ++index) {
        autoiot_server_t *server = &autoiot_servers[index];
        if (autoiot_osal_mutex_lock(server->lock) == AUTOIOT_OK) {
            server->stop_requested = 1;
            (void)autoiot_osal_mutex_unlock(server->lock);
        } else if (first_error == AUTOIOT_OK) {
            first_error = AUTOIOT_EIO;
        }
    }
    for (index = 0u; index < autoiot_server_count; ++index) {
        autoiot_server_t *server = &autoiot_servers[index];
        if (server->thread != NULL) {
            autoiot_status_t result = autoiot_osal_thread_join(server->thread);
            if ((result != AUTOIOT_OK) && (first_error == AUTOIOT_OK)) {
                first_error = result;
            }
            server->thread = NULL;
        }
        if (autoiot_osal_mutex_lock(server->lock) == AUTOIOT_OK) {
            server->running = 0;
            (void)autoiot_osal_mutex_unlock(server->lock);
        }
    }
    return first_error;
}

void autoiot_server_deinit(void)
{
    uint32 index;

    (void)autoiot_server_stop();
    for (index = 0u; index < autoiot_server_count; ++index) {
        autoiot_osal_mutex_destroy(autoiot_servers[index].lock);
        autoiot_servers[index].lock = NULL;
    }
}

autoiot_status_t autoiot_server_get_snapshot(
    autoiot_server_t *server,
    autoiot_server_snapshot_t *snapshot)
{
    if ((server == NULL) || (snapshot == NULL) || (server->lock == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (autoiot_osal_mutex_lock(server->lock) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    snapshot->running = server->running;
    snapshot->cycle_count = server->cycle_count;
    (void)autoiot_osal_mutex_unlock(server->lock);
    return AUTOIOT_OK;
}
