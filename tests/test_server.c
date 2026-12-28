#include "application/app_tasks.h"
#include "server/server.h"
#include "server/task_table.h"
#include "tests/test_common.h"

int main(void)
{
    autoiot_task_t *sample = &autoiot_servers[0].tasks[0];
    autoiot_task_t *power = &autoiot_servers[1].tasks[0];
    autoiot_task_t *display = &autoiot_servers[2].tasks[0];
    autoiot_sample_status_t sample_status = {0};
    autoiot_power_status_t power_status = {0};
    autoiot_display_status_t display_status = {0};
    uint32 index;

    CHECK(autoiot_servers[0].tasks == &autoiot_sample_task);
    CHECK(autoiot_servers[1].tasks == &autoiot_power_task);
    CHECK(autoiot_servers[2].tasks == &autoiot_display_task);
    CHECK(sample->index == AUTOIOT_SAMPLE_TASK_INDEX);
    CHECK(power->index == AUTOIOT_POWER_TASK_INDEX);
    CHECK(display->index == AUTOIOT_DISPLAY_TASK_INDEX);
    CHECK(sample->body.check == NULL);
    CHECK(sample->body.run == autoiot_sample_body);
    CHECK(power->body.check == autoiot_power_check);
    CHECK(power->body.run == autoiot_power_body);
    CHECK(display->body.check == autoiot_display_check);
    CHECK(display->body.run == autoiot_display_body);
    CHECK(sample->status.count == 1u);
    CHECK(power->status.count == 1u);
    CHECK(display->status.count == 1u);
    CHECK(sample->status.entries[0].size == sizeof(autoiot_sample_status_t));
    CHECK(power->status.entries[0].size == sizeof(autoiot_power_status_t));
    CHECK(display->status.entries[0].size == sizeof(autoiot_display_status_t));

    CHECK(autoiot_server_count == 3u);
    CHECK(autoiot_servers[0].index == 0u);
    CHECK(autoiot_servers[0].period_ms == 10u);
    CHECK(autoiot_servers[0].task_count == 1u);
    CHECK(autoiot_servers[1].index == 1u);
    CHECK(autoiot_servers[1].period_ms == 100u);
    CHECK(autoiot_servers[1].task_count == 1u);
    CHECK(autoiot_servers[2].index == 2u);
    CHECK(autoiot_servers[2].period_ms == 1000u);
    CHECK(autoiot_servers[2].task_count == 1u);

    for (index = 0u; index < autoiot_server_count; ++index) {
        CHECK(autoiot_servers[index].thread == NULL);
        CHECK(autoiot_servers[index].lock == NULL);
    }

    /* Registered tasks must be initialized before their servers can run. */
    CHECK(autoiot_server_init() == AUTOIOT_EINVAL);

    CHECK(autoiot_task_init(sample, NULL, &sample_status) == AUTOIOT_OK);
    CHECK(autoiot_task_init(power, NULL, &power_status) == AUTOIOT_OK);
    CHECK(autoiot_task_init(display, NULL, &display_status) == AUTOIOT_OK);

    autoiot_servers[1].index = 3u;
    CHECK(autoiot_server_init() == AUTOIOT_EINVAL);
    autoiot_servers[1].index = 1u;
    CHECK(autoiot_server_init() == AUTOIOT_OK);
    autoiot_server_deinit();

    autoiot_task_deinit(sample);
    autoiot_task_deinit(power);
    autoiot_task_deinit(display);
    CHECK(sample->body.rte.state == AUTOIOT_TASK_DISABLED);
    CHECK(power->body.rte.state == AUTOIOT_TASK_DISABLED);
    CHECK(display->body.rte.state == AUTOIOT_TASK_DISABLED);
    (void)puts("compile-time server table test passed");
    return 0;
}
