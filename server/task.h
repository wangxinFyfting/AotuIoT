#ifndef AUTOIOT_TASK_H
#define AUTOIOT_TASK_H

#include "autoiot_common.h"

typedef enum {
    AUTOIOT_TASK_DISABLED,
    AUTOIOT_TASK_IDLE,
    AUTOIOT_TASK_WAITING,
    AUTOIOT_TASK_RUNNING,
    AUTOIOT_TASK_READY,
    AUTOIOT_TASK_ERROR
} autoiot_task_rte_state_t;

typedef struct {
    autoiot_task_rte_state_t state;
    uint32 phase;
    uint32 run_count;
    int32 last_error;
    uint64 last_run_ms;
} autoiot_task_rte_t;

typedef int32 autoiot_task_result_t;

#define AUTOIOT_TASK_RESULT_READY    0
#define AUTOIOT_TASK_RESULT_WAITING  1
#define AUTOIOT_TASK_RESULT_RUNNING  2

typedef struct autoiot_task autoiot_task_t;
typedef autoiot_task_result_t (*autoiot_task_check_t)(autoiot_task_t *self);
typedef autoiot_task_result_t (*autoiot_task_run_t)(autoiot_task_t *self);

typedef struct {
    void *data;
    const uint32 size;
} autoiot_task_status_entry_t;

typedef struct {
    autoiot_task_status_entry_t *const entries;
    const uint32 count;
} autoiot_task_status_t;

/* check returns READY to run, WAITING to skip, or a negative error. */
typedef struct {
    autoiot_task_check_t const check;
    autoiot_task_run_t const run;
    autoiot_task_rte_t rte;
} autoiot_task_body_t;

/* Task bodies are non-blocking; each server runs its task list sequentially. */
struct autoiot_task {
    const uint32 index;
    autoiot_task_status_t status;
    autoiot_task_body_t body;
    void *data;
};

autoiot_status_t autoiot_task_init(autoiot_task_t *task,
                                   void *data,
                                   void *status);
void autoiot_task_deinit(autoiot_task_t *task);

autoiot_status_t autoiot_task_publish_status(autoiot_task_t *task,
                                             uint32 status_index,
                                             const void *status,
                                             uint32 status_size);
autoiot_status_t autoiot_task_get_status(const autoiot_task_t *task,
                                         uint32 status_index,
                                         void *status,
                                         uint32 status_size);
autoiot_status_t autoiot_task_get_rte(autoiot_task_t *task,
                                      autoiot_task_rte_t *rte);

uint32 autoiot_task_get_phase(autoiot_task_t *task);
autoiot_status_t autoiot_task_set_phase(autoiot_task_t *task, uint32 phase);

autoiot_task_result_t autoiot_task_execute(autoiot_task_t *task);
const char *autoiot_task_rte_state_name(autoiot_task_rte_state_t state);

#endif
