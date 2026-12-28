#ifndef AUTOIOT_APP_TASKS_H
#define AUTOIOT_APP_TASKS_H

#include "autoiot_common.h"
#include "cfg_file/autoiot_config.h"
#include "middle_ware/lcd.h"
#include "middle_ware/pmic.h"
#include "server/task.h"

typedef struct {
    uint32 sample_sequence;
    int32 sample_value;
} autoiot_sample_status_t;

typedef struct {
    uint32 sample_sequence;
    int32 current_ma;
    int32 power_ready;
} autoiot_power_status_t;

typedef struct {
    uint32 displayed_sample_sequence;
    uint32 refresh_count;
    int32 current_ma;
} autoiot_display_status_t;

typedef autoiot_status_t (*autoiot_application_parameter_hook_t)(
    const char *task_name,
    int32 *parameter);

typedef struct {
    int32 step;
    int32 current_value;
    autoiot_sample_status_t status;
} sample_context_t;

typedef struct {
    autoiot_task_t *dependency;
    autoiot_pmic_t *pmic;
    int32 target_current_ma;
    uint32 last_sample_sequence;
    autoiot_sample_status_t sample;
    autoiot_power_status_t status;
} power_context_t;

typedef struct {
    autoiot_task_t *dependency;
    autoiot_lcd_t *lcd;
    uint32 last_sample_sequence;
    autoiot_power_status_t power;
    autoiot_display_status_t status;
} display_context_t;

#define AUTOIOT_SAMPLE_TASK_INDEX       0u
#define AUTOIOT_POWER_TASK_INDEX        1u
#define AUTOIOT_DISPLAY_TASK_INDEX      2u
#define AUTOIOT_APPLICATION_TASK_COUNT  3u

autoiot_task_result_t autoiot_sample_body(autoiot_task_t *self);
autoiot_task_result_t autoiot_power_check(autoiot_task_t *self);
autoiot_task_result_t autoiot_power_body(autoiot_task_t *self);
autoiot_task_result_t autoiot_display_check(autoiot_task_t *self);
autoiot_task_result_t autoiot_display_body(autoiot_task_t *self);

typedef struct {
    sample_context_t sample_context;
    power_context_t power_context;
    display_context_t display_context;
} autoiot_application_t;

autoiot_status_t autoiot_application_init(
    autoiot_application_t *application,
    const autoiot_config_t *config,
    autoiot_pmic_t *pmic,
    autoiot_lcd_t *lcd,
    autoiot_application_parameter_hook_t parameter_hook);
void autoiot_application_deinit(autoiot_application_t *application);

autoiot_task_t *autoiot_application_task(autoiot_application_t *application,
                                         uint32 task_index);

#endif
