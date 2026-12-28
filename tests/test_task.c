#include "server/task.h"
#include "tests/test_common.h"

#include <string.h>

typedef struct {
    int32 ready;
} test_status_t;

typedef struct {
    autoiot_task_t *dependency;
    int32 running_count;
} gate_context_t;

static autoiot_task_result_t noop_body(autoiot_task_t *self)
{
    (void)self;
    return AUTOIOT_TASK_RESULT_READY;
}

static autoiot_task_result_t gate_check(autoiot_task_t *self)
{
    gate_context_t *context = (gate_context_t *)self->data;
    test_status_t dependency;

    if (autoiot_task_get_status(context->dependency,
                                0u,
                                &dependency,
                                sizeof(dependency)) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    if (dependency.ready == 0) {
        return AUTOIOT_TASK_RESULT_WAITING;
    }
    return AUTOIOT_TASK_RESULT_READY;
}

static autoiot_task_result_t gate_body(autoiot_task_t *self)
{
    gate_context_t *context = (gate_context_t *)self->data;

    context->running_count++;
    return AUTOIOT_TASK_RESULT_READY;
}

static autoiot_task_result_t error_body(autoiot_task_t *self)
{
    (void)self;
    return AUTOIOT_EIO;
}

static autoiot_task_result_t phase_body(autoiot_task_t *self)
{
    gate_context_t *context = (gate_context_t *)self->data;
    uint32 phase = autoiot_task_get_phase(self);

    context->running_count++;
    if (phase == 0u) {
        CHECK(autoiot_task_set_phase(self, 1u) == AUTOIOT_OK);
        return AUTOIOT_TASK_RESULT_RUNNING;
    }
    CHECK(autoiot_task_set_phase(self, 2u) == AUTOIOT_OK);
    return AUTOIOT_TASK_RESULT_READY;
}

int main(void)
{
    test_status_t statuses[5];
    autoiot_task_status_entry_t status_entries[4][2] = {
        {
            {.size = sizeof(test_status_t)},
            {.data = &statuses[4], .size = sizeof(test_status_t)},
        },
        {{.size = sizeof(test_status_t)}},
        {{.size = sizeof(test_status_t)}},
        {{.size = sizeof(test_status_t)}},
    };
    autoiot_task_t tasks[5] = {
        {
            .index = 10u,
            .status = {.entries = status_entries[0], .count = 2u},
            .body = {.run = noop_body},
        },
        {
            .index = 11u,
            .status = {.entries = status_entries[1], .count = 1u},
            .body = {.check = gate_check, .run = gate_body},
        },
        {
            .index = 12u,
            .status = {.entries = status_entries[2], .count = 1u},
            .body = {.run = error_body},
        },
        {
            .index = 13u,
            .status = {.entries = status_entries[3], .count = 1u},
            .body = {.run = phase_body},
        },
        {
            .index = 14u,
            .body = {.run = noop_body},
        },
    };
    gate_context_t gate = {&tasks[0], 0};
    gate_context_t phased = {NULL, 0};
    autoiot_task_rte_t rte;
    test_status_t ready = {1};
    test_status_t secondary = {0};
    uint32 index;

    memset(statuses, 0, sizeof(statuses));
    CHECK(autoiot_task_init(&tasks[0], NULL, NULL) == AUTOIOT_EINVAL);
    CHECK(autoiot_task_init(&tasks[0], NULL, &statuses[0]) == AUTOIOT_OK);
    CHECK(autoiot_task_init(&tasks[1], &gate, &statuses[1]) == AUTOIOT_OK);
    CHECK(autoiot_task_init(&tasks[2], NULL, &statuses[2]) == AUTOIOT_OK);
    CHECK(autoiot_task_init(&tasks[3], &phased, &statuses[3]) == AUTOIOT_OK);
    CHECK(autoiot_task_init(&tasks[4], NULL, &statuses[0]) == AUTOIOT_EINVAL);
    CHECK(autoiot_task_init(&tasks[4], NULL, NULL) == AUTOIOT_OK);
    CHECK(autoiot_task_execute(&tasks[4]) == AUTOIOT_TASK_RESULT_READY);
    CHECK(autoiot_task_get_status(&tasks[4],
                                  0u, &ready, sizeof(ready)) == AUTOIOT_EINVAL);
    CHECK(autoiot_task_init(&tasks[0], NULL, &statuses[0]) == AUTOIOT_EBUSY);
    CHECK(autoiot_task_get_status(NULL, 0u, &ready, sizeof(ready)) == AUTOIOT_EINVAL);
    CHECK(tasks[0].index == 10u);
    CHECK(tasks[0].body.run == noop_body);
    CHECK(tasks[0].status.count == 2u);
    CHECK(tasks[0].status.entries[0].size == sizeof(test_status_t));
    CHECK(tasks[0].status.entries[1].size == sizeof(test_status_t));

    CHECK(autoiot_task_execute(&tasks[1]) == AUTOIOT_TASK_RESULT_WAITING);
    CHECK(gate.running_count == 0);
    CHECK(autoiot_task_get_rte(&tasks[1], &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_WAITING);
    CHECK(rte.run_count == 1u);

    CHECK(autoiot_task_publish_status(&tasks[0], 0u,
                                      &ready, sizeof(ready)) == AUTOIOT_OK);
    CHECK(autoiot_task_publish_status(&tasks[0], 1u,
                                      &ready, sizeof(ready)) == AUTOIOT_OK);
    CHECK(autoiot_task_get_status(&tasks[0], 1u,
                                  &secondary, sizeof(secondary)) == AUTOIOT_OK);
    CHECK(secondary.ready == 1);
    CHECK(autoiot_task_get_status(&tasks[0], 2u,
                                  &secondary, sizeof(secondary)) == AUTOIOT_EINVAL);
    CHECK(autoiot_task_execute(&tasks[1]) == AUTOIOT_TASK_RESULT_READY);
    CHECK(gate.running_count == 1);
    CHECK(autoiot_task_get_rte(&tasks[1], &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_READY);
    CHECK(rte.run_count == 2u);

    CHECK(autoiot_task_execute(&tasks[2]) == AUTOIOT_EIO);
    CHECK(autoiot_task_get_rte(&tasks[2], &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_ERROR);
    CHECK(rte.last_error == AUTOIOT_EIO);

    CHECK(autoiot_task_execute(&tasks[3]) == AUTOIOT_TASK_RESULT_RUNNING);
    CHECK(autoiot_task_get_rte(&tasks[3], &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_RUNNING);
    CHECK(rte.phase == 1u);
    CHECK(autoiot_task_execute(&tasks[3]) == AUTOIOT_TASK_RESULT_READY);
    CHECK(autoiot_task_get_rte(&tasks[3], &rte) == AUTOIOT_OK);
    CHECK(rte.state == AUTOIOT_TASK_READY);
    CHECK(rte.phase == 2u);
    CHECK(phased.running_count == 2);

    for (index = 0u; index < 5u; ++index) {
        uint32 status_index;

        autoiot_task_deinit(&tasks[index]);
        CHECK(tasks[index].body.rte.state == AUTOIOT_TASK_DISABLED);
        CHECK(tasks[index].data == NULL);
        for (status_index = 0u;
             status_index < tasks[index].status.count;
             ++status_index) {
            CHECK(tasks[index].status.entries[status_index].data == NULL);
        }
        CHECK(tasks[index].body.run != NULL);
        CHECK(tasks[index].index == index + 10u);
    }
    (void)puts("task/RTE tests passed");
    return 0;
}
