#include "pi-task/pi-task.h"
#include "systime/systime.h"
#include <stddef.h>

// 585 cycles/term at 125 MHz: 32 terms take about 150 us.
// Hardware testing of 64 terms reached 530 us including interrupt delays;
// halve the portion to leave room within the 0.5 ms response budget.
#define PI_TERMS_PER_CALL 32u
static pi_state_t state = PI_NOT_STARTED;
static uint32_t term_index;
static uint32_t term_count;
static double sum;
static uint64_t started_us;
static uint64_t finished_us;

bool pi_task_start(uint32_t terms)
{
    if (state == PI_RUNNING || terms == 0) return false;
    term_index = 0;
    term_count = terms;
    sum = 0.0;
    started_us = systime_us();
    finished_us = started_us;
    state = PI_RUNNING;
    return true;
}

void pi_task_handle(void)
{
    if (state != PI_RUNNING) return;
    // Subtract first: the last portion remains safe even for UINT32_MAX terms.
    uint32_t remaining = term_count - term_index;
    uint32_t portion = remaining < PI_TERMS_PER_CALL ? remaining : PI_TERMS_PER_CALL;
    for (uint32_t i = 0; i < portion; ++i, ++term_index) {
        // Compute the denominator in double, avoiding 32-bit integer overflow.
        double term = 1.0 / (2.0 * term_index + 1.0);
        sum += (term_index & 1u) ? -term : term;
    }
    if (term_index == term_count) {
        finished_us = systime_us();
        state = PI_READY;
    }
}

pi_state_t pi_task_get_result(pi_result_t *result)
{
    if (state == PI_READY && result != NULL) {
        result->value = 4.0 * sum;
        result->elapsed_ms = (finished_us - started_us) / 1000;
    }
    return state;
}
