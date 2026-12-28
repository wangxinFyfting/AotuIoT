#ifndef AUTOIOT_SERVER_H
#define AUTOIOT_SERVER_H

#include "autoiot_common.h"
#include "platform/autoiot_osal.h"
#include "server/task.h"

#define AUTOIOT_SERVER_MAX_TASKS 16u

typedef struct {
    uint32 index;
    uint32 period_ms;
    autoiot_task_t *const tasks;
    uint32 task_count;
    autoiot_osal_thread_t *thread;
    autoiot_osal_mutex_t *lock;
    int32 stop_requested;
    int32 running;
    uint64 cycle_count;
} autoiot_server_t;

typedef struct {
    int32 running;
    uint64 cycle_count;
} autoiot_server_snapshot_t;

/* The product service table and all task memberships are fixed at compile time. */
extern autoiot_server_t autoiot_servers[];
extern const uint32 autoiot_server_count;

autoiot_status_t autoiot_server_init(void);
autoiot_status_t autoiot_server_start(void);
autoiot_status_t autoiot_server_stop(void);
void autoiot_server_deinit(void);

autoiot_status_t autoiot_server_get_snapshot(
    autoiot_server_t *server,
    autoiot_server_snapshot_t *snapshot);

#endif
