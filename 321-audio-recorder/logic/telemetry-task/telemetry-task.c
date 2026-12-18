#include "telemetry-task/telemetry-task.h"
#include "platform/platform.h"
#include "systime/systime.h"
#include <stddef.h>

static telemetry_state_t state;
static telemetry_task_callback_t record_callback;
static uint32_t telemetry_period_ms;
static uint64_t last_us;
static bool first_record_pending;

void telemetry_task_init(telemetry_task_callback_t on_record)
{
    record_callback = on_record;
    state = TELEMETRY_STATE_IDLE;
    telemetry_period_ms = 100;
    last_us = 0;
    first_record_pending = false;
}

bool telemetry_task_start(uint32_t period_ms)
{
    if (period_ms < 10) return false;
    telemetry_period_ms = period_ms;
    last_us = systime_us();
    first_record_pending = true;
    state = TELEMETRY_STATE_RUN;
    return true;
}

void telemetry_task_stop(void)
{
    state = TELEMETRY_STATE_IDLE;
}

void telemetry_task_handle(void)
{
    switch (state) {
    case TELEMETRY_STATE_IDLE:
        break;
    case TELEMETRY_STATE_RUN:
        if (first_record_pending ||
            systime_period_elapsed(&last_us, (uint64_t)telemetry_period_ms * 1000)) {
            first_record_pending = false;
            telemetry_record_t record;
            record.time_us = systime_us();
            record.voltage_v = platform_voltage_read();
            record.temp_c = platform_temp_read();
            if (record_callback != NULL) record_callback(&record);
        }
        break;
    }
}

telemetry_state_t telemetry_task_get_state(void) { return state; }
uint32_t telemetry_task_get_period_ms(void) { return telemetry_period_ms; }
