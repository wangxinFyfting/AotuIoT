#include "application/app_tasks.h"
#include "server/task_table.h"

#include <limits.h>
#include <string.h>

autoiot_task_result_t autoiot_sample_body(autoiot_task_t *self)
{
    sample_context_t *context = (sample_context_t *)self->data;
    autoiot_sample_status_t status;
    int32 next;

    /* Produce a new sample with explicit int32 wrap-around. */
    if ((context->step > 0) &&
        (context->current_value > INT32_MAX - context->step)) {
        next = INT32_MIN;
    } else if ((context->step < 0) &&
               (context->current_value < INT32_MIN - context->step)) {
        next = INT32_MAX;
    } else {
        next = context->current_value + context->step;
    }
    context->current_value = next;
    status.sample_sequence = context->status.sample_sequence + 1u;
    status.sample_value = context->current_value;

    /* Publish an atomic snapshot; autoiot_task_execute updates the RTE. */
    if (autoiot_task_publish_status(self, 0u, &status, sizeof(status)) != AUTOIOT_OK) {
        return AUTOIOT_EIO;
    }
    context->status = status;
    return AUTOIOT_TASK_RESULT_READY;
}

autoiot_task_result_t autoiot_power_check(autoiot_task_t *self)
{
    power_context_t *context = (power_context_t *)self->data;
    autoiot_status_t status;

    status = autoiot_task_get_status(context->dependency,
                                     0u,
                                     &context->sample,
                                     sizeof(context->sample));
    if (status != AUTOIOT_OK) {
        return status;
    }
    if ((context->sample.sample_sequence == 0u) ||
        (context->sample.sample_sequence == context->last_sample_sequence)) {
        return AUTOIOT_TASK_RESULT_WAITING;
    }
    return AUTOIOT_TASK_RESULT_READY;
}

autoiot_task_result_t autoiot_power_body(autoiot_task_t *self)
{
    power_context_t *context = (power_context_t *)self->data;
    autoiot_power_status_t power;
    autoiot_status_t status;
    int32 ready;

    /* Use only the PMIC functional interface. */
    status = autoiot_pmic_set_current(context->pmic, context->target_current_ma);
    if (status != AUTOIOT_OK) {
        return status;
    }
    memset(&power, 0, sizeof(power));
    status = autoiot_pmic_get_current(context->pmic, &power.current_ma);
    if (status != AUTOIOT_OK) {
        return status;
    }
    status = autoiot_pmic_get_power_ready(context->pmic, &ready);
    if (status != AUTOIOT_OK) {
        return status;
    }
    if (ready == 0) {
        return AUTOIOT_TASK_RESULT_WAITING;
    }
    power.sample_sequence = context->sample.sample_sequence;
    power.power_ready = 1;
    context->last_sample_sequence = context->sample.sample_sequence;

    status = autoiot_task_publish_status(self, 0u, &power, sizeof(power));
    if (status != AUTOIOT_OK) {
        return status;
    }
    context->status = power;
    return AUTOIOT_TASK_RESULT_READY;
}

autoiot_task_result_t autoiot_display_check(autoiot_task_t *self)
{
    display_context_t *context = (display_context_t *)self->data;
    autoiot_status_t status;

    status = autoiot_task_get_status(context->dependency,
                                     0u,
                                     &context->power,
                                     sizeof(context->power));
    if (status != AUTOIOT_OK) {
        return status;
    }
    if ((context->power.power_ready == 0) ||
        (context->power.sample_sequence == 0u) ||
        (context->power.sample_sequence == context->last_sample_sequence)) {
        return AUTOIOT_TASK_RESULT_WAITING;
    }
    return AUTOIOT_TASK_RESULT_READY;
}

autoiot_task_result_t autoiot_display_body(autoiot_task_t *self)
{
    display_context_t *context = (display_context_t *)self->data;
    autoiot_display_status_t display;
    autoiot_status_t status;

    /* The application knows neither bus nor device address. */
    status = autoiot_lcd_show_status(context->lcd,
                                     context->power.sample_sequence,
                                     context->power.current_ma);
    if (status != AUTOIOT_OK) {
        return status;
    }
    context->last_sample_sequence = context->power.sample_sequence;
    display.displayed_sample_sequence = context->power.sample_sequence;
    display.refresh_count = context->status.refresh_count + 1u;
    display.current_ma = context->power.current_ma;

    status = autoiot_task_publish_status(self, 0u, &display, sizeof(display));
    if (status != AUTOIOT_OK) {
        return status;
    }
    context->status = display;
    return AUTOIOT_TASK_RESULT_READY;
}

static autoiot_status_t adjust_parameter(
    autoiot_application_parameter_hook_t hook,
    const autoiot_task_config_t *task_config,
    int32 *parameter)
{
    *parameter = task_config->parameter;
    if (hook != NULL) {
        return hook(task_config->name, parameter);
    }
    return AUTOIOT_OK;
}

static autoiot_status_t resolve_dependency(
    autoiot_application_t *application,
    const autoiot_config_t *config,
    const autoiot_task_config_t *task_config,
    autoiot_task_t **dependency_task)
{
    const autoiot_task_config_t *dependency;

    if (task_config->dependency == NULL) {
        return AUTOIOT_EINVAL;
    }
    dependency = autoiot_config_find_task(config, task_config->dependency);
    if (dependency == NULL) {
        return AUTOIOT_EINVAL;
    }
    *dependency_task = autoiot_application_task(
        application, (uint32)(dependency - config->tasks));
    return (*dependency_task == NULL) ? AUTOIOT_EINVAL : AUTOIOT_OK;
}

autoiot_status_t autoiot_application_init(
    autoiot_application_t *application,
    const autoiot_config_t *config,
    autoiot_pmic_t *pmic,
    autoiot_lcd_t *lcd,
    autoiot_application_parameter_hook_t parameter_hook)
{
    uint32 index;

    if ((application == NULL) || (config == NULL) || (pmic == NULL) ||
        (lcd == NULL) || (config->task_count != AUTOIOT_APPLICATION_TASK_COUNT)) {
        return AUTOIOT_EINVAL;
    }
    memset(application, 0, sizeof(*application));

    for (index = 0u; index < AUTOIOT_APPLICATION_TASK_COUNT; ++index) {
        autoiot_task_t *task = autoiot_application_task(application, index);
        const autoiot_task_config_t *task_config = &config->tasks[index];
        void *context;
        void *status;
        int32 parameter;
        autoiot_status_t result;

        if ((task == NULL) || (task->index != index)) {
            autoiot_application_deinit(application);
            return AUTOIOT_EINVAL;
        }
        result = adjust_parameter(parameter_hook, task_config, &parameter);
        if (result != AUTOIOT_OK) {
            autoiot_application_deinit(application);
            return result;
        }
        if (index == AUTOIOT_SAMPLE_TASK_INDEX) {
            if (parameter == 0) {
                autoiot_application_deinit(application);
                return AUTOIOT_EINVAL;
            }
            application->sample_context.step = parameter;
            context = &application->sample_context;
            status = &application->sample_context.status;
        } else if (index == AUTOIOT_POWER_TASK_INDEX) {
            result = resolve_dependency(application, config, task_config,
                                        &application->power_context.dependency);
            if (result != AUTOIOT_OK) {
                autoiot_application_deinit(application);
                return result;
            }
            application->power_context.pmic = pmic;
            application->power_context.target_current_ma = parameter != 0
                ? parameter
                : config->pmic.current_limit_ma;
            if ((application->power_context.target_current_ma <= 0) ||
                (application->power_context.target_current_ma >
                 config->pmic.current_limit_ma)) {
                autoiot_application_deinit(application);
                return AUTOIOT_EINVAL;
            }
            context = &application->power_context;
            status = &application->power_context.status;
        } else {
            result = resolve_dependency(application, config, task_config,
                                        &application->display_context.dependency);
            if (result != AUTOIOT_OK) {
                autoiot_application_deinit(application);
                return result;
            }
            application->display_context.lcd = lcd;
            context = &application->display_context;
            status = &application->display_context.status;
        }
        result = autoiot_task_init(task, context, status);
        if (result != AUTOIOT_OK) {
            autoiot_application_deinit(application);
            return result;
        }
    }
    return AUTOIOT_OK;
}

void autoiot_application_deinit(autoiot_application_t *application)
{
    uint32 index;

    if (application == NULL) {
        return;
    }
    for (index = 0u; index < AUTOIOT_APPLICATION_TASK_COUNT; ++index) {
        autoiot_task_deinit(autoiot_application_task(application, index));
    }
}

autoiot_task_t *autoiot_application_task(autoiot_application_t *application,
                                         uint32 task_index)
{
    if (application == NULL) {
        return NULL;
    }
    switch (task_index) {
    case AUTOIOT_SAMPLE_TASK_INDEX: return &autoiot_sample_task;
    case AUTOIOT_POWER_TASK_INDEX: return &autoiot_power_task;
    case AUTOIOT_DISPLAY_TASK_INDEX: return &autoiot_display_task;
    default: return NULL;
    }
}
