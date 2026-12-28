#include "server/task.h"

#include "platform/autoiot_osal.h"

#include <string.h>

static int32 task_is_initialized(const autoiot_task_t *task)
{
    return (task != NULL) &&
           (task->body.rte.state != AUTOIOT_TASK_DISABLED);
}

autoiot_status_t autoiot_task_init(autoiot_task_t *task,
                                   void *data,
                                   void *status)
{
    uint32 index;

    if ((task == NULL) || (task->body.run == NULL)) {
        return AUTOIOT_EINVAL;
    }
    if (((status == NULL) && (task->status.count != 0u)) ||
        ((status != NULL) && (task->status.count == 0u)) ||
        ((task->status.count != 0u) && (task->status.entries == NULL)) ||
        ((task->status.count == 0u) && (task->status.entries != NULL))) {
        return AUTOIOT_EINVAL;
    }
    if (task->body.rte.state != AUTOIOT_TASK_DISABLED) {
        return AUTOIOT_EBUSY;
    }
    for (index = 0u; index < task->status.count; ++index) {
        if ((task->status.entries[index].size == 0u) ||
            ((index != 0u) && (task->status.entries[index].data == NULL))) {
            return AUTOIOT_EINVAL;
        }
    }
    task->data = data;
    if (task->status.count != 0u) {
        task->status.entries[0].data = status;
    }
    memset(&task->body.rte, 0, sizeof(task->body.rte));
    task->body.rte.state = AUTOIOT_TASK_IDLE;
    return AUTOIOT_OK;
}

void autoiot_task_deinit(autoiot_task_t *task)
{
    uint32 index;

    if (task == NULL) {
        return;
    }
    task->data = NULL;
    for (index = 0u; index < task->status.count; ++index) {
        task->status.entries[index].data = NULL;
    }
    memset(&task->body.rte, 0, sizeof(task->body.rte));
}

autoiot_status_t autoiot_task_publish_status(autoiot_task_t *task,
                                             uint32 status_index,
                                             const void *status,
                                             uint32 status_size)
{
    autoiot_task_status_entry_t *entry;

    if (!task_is_initialized(task) ||
        (status_index >= task->status.count) ||
        (task->status.entries == NULL) ||
        (status == NULL) || (status_size == 0u)) {
        return AUTOIOT_EINVAL;
    }
    entry = &task->status.entries[status_index];
    if ((entry->data == NULL) || (status_size != entry->size)) {
        return AUTOIOT_EINVAL;
    }
    memcpy(entry->data, status, status_size);
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_task_get_status(const autoiot_task_t *task,
                                         uint32 status_index,
                                         void *status,
                                         uint32 status_size)
{
    const autoiot_task_status_entry_t *entry;

    if (!task_is_initialized(task) ||
        (status_index >= task->status.count) ||
        (task->status.entries == NULL) ||
        (status == NULL) || (status_size == 0u)) {
        return AUTOIOT_EINVAL;
    }
    entry = &task->status.entries[status_index];
    if ((entry->data == NULL) || (status_size != entry->size)) {
        return AUTOIOT_EINVAL;
    }
    memcpy(status, entry->data, status_size);
    return AUTOIOT_OK;
}

autoiot_status_t autoiot_task_get_rte(autoiot_task_t *task,
                                      autoiot_task_rte_t *rte)
{
    if (!task_is_initialized(task) || (rte == NULL)) {
        return AUTOIOT_EINVAL;
    }
    *rte = task->body.rte;
    return AUTOIOT_OK;
}

uint32 autoiot_task_get_phase(autoiot_task_t *task)
{
    uint32 phase = 0u;

    if (!task_is_initialized(task)) {
        return 0u;
    }
    phase = task->body.rte.phase;
    return phase;
}

autoiot_status_t autoiot_task_set_phase(autoiot_task_t *task, uint32 phase)
{
    if (!task_is_initialized(task)) {
        return AUTOIOT_EINVAL;
    }
    task->body.rte.phase = phase;
    return AUTOIOT_OK;
}

autoiot_task_result_t autoiot_task_execute(autoiot_task_t *task)
{
    autoiot_task_result_t body_result;
    autoiot_task_rte_state_t new_state;

    if (!task_is_initialized(task) || (task->body.run == NULL)) {
        return AUTOIOT_EINVAL;
    }
    body_result = AUTOIOT_TASK_RESULT_READY;
    if (task->body.check != NULL) {
        body_result = task->body.check(task);
    }
    if (body_result == AUTOIOT_TASK_RESULT_READY) {
        task->body.rte.state = AUTOIOT_TASK_RUNNING;
        body_result = task->body.run(task);
    }
    if (body_result == AUTOIOT_TASK_RESULT_WAITING) {
        new_state = AUTOIOT_TASK_WAITING;
    } else if (body_result == AUTOIOT_TASK_RESULT_RUNNING) {
        new_state = AUTOIOT_TASK_RUNNING;
    } else if (body_result == AUTOIOT_TASK_RESULT_READY) {
        new_state = AUTOIOT_TASK_READY;
    } else {
        new_state = AUTOIOT_TASK_ERROR;
        if (body_result >= 0) {
            body_result = AUTOIOT_EINVAL;
        }
    }

    task->body.rte.state = new_state;
    task->body.rte.last_error = body_result < 0 ? body_result : 0;
    task->body.rte.run_count++;
    task->body.rte.last_run_ms = autoiot_osal_monotonic_ms();
    return body_result;
}

const char *autoiot_task_rte_state_name(autoiot_task_rte_state_t state)
{
    switch (state) {
    case AUTOIOT_TASK_DISABLED: return "disabled";
    case AUTOIOT_TASK_IDLE: return "idle";
    case AUTOIOT_TASK_WAITING: return "waiting";
    case AUTOIOT_TASK_RUNNING: return "running";
    case AUTOIOT_TASK_READY: return "ready";
    case AUTOIOT_TASK_ERROR: return "error";
    default: return "unknown";
    }
}
