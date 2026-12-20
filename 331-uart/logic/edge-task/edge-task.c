#include "edge-task/edge-task.h"
#include "systime/systime.h"
#include <stddef.h>

#define EMPTY_V 0.05f
#define RISE_V 2.0f
#define FULL_V 3.2f
#define FALL_V 1.3f
#define TIMEOUT_US 2000000

typedef enum {
    EDGE_IDLE,
    EDGE_DISCHARGE,
    EDGE_RISE,
    EDGE_CHARGE,
    EDGE_FALL,
} edge_state_t;

static edge_state_t state;
static platform_line_mode_t line_mode;
static edge_task_callback_t done_callback;
static uint64_t phase_start_us;
static uint32_t measured_rise_us;

static void enter(edge_state_t next, bool high)
{
    platform_line_set(line_mode, high);
    phase_start_us = systime_us();
    state = next;
}

static void finish(bool ok, uint32_t fall_us)
{
    edge_task_callback_t callback = done_callback;
    platform_line_mode_t mode = line_mode;
    uint32_t rise_us = measured_rise_us;
    platform_line_set(mode, false);
    done_callback = NULL;
    state = EDGE_IDLE;
    callback(mode, ok, rise_us, fall_us);
}

bool edge_task_start(platform_line_mode_t mode, edge_task_callback_t on_done)
{
    if (state != EDGE_IDLE || on_done == NULL) return false;
    line_mode = mode;
    done_callback = on_done;
    measured_rise_us = 0;
    enter(EDGE_DISCHARGE, false);
    return true;
}

bool edge_task_is_busy(void)
{
    return state != EDGE_IDLE;
}

void edge_task_handle(void)
{
    if (state == EDGE_IDLE) return;
    uint64_t elapsed_us = systime_us() - phase_start_us;
    float voltage = platform_voltage_read();
    if (elapsed_us >= TIMEOUT_US) {
        finish(false, 0);
        return;
    }
    switch (state) {
    case EDGE_DISCHARGE:
        if (voltage < EMPTY_V) enter(EDGE_RISE, true);
        break;
    case EDGE_RISE:
        if (voltage >= RISE_V) {
            measured_rise_us = (uint32_t)elapsed_us;
            enter(EDGE_CHARGE, true);
        }
        break;
    case EDGE_CHARGE:
        if (voltage >= FULL_V) enter(EDGE_FALL, false);
        break;
    case EDGE_FALL:
        if (voltage <= FALL_V) finish(true, (uint32_t)elapsed_us);
        break;
    case EDGE_IDLE:
        break;
    }
}
