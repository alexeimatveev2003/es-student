#include "profiling/profiling.h"
#include "systime/systime.h"
#include <stddef.h>
#if PROFILING_ENABLED
typedef struct {
    const char *name;
    uint32_t start_us, count, sum_us, max_us;
    bool running;
} stopwatch_t;
static stopwatch_t watches[PROFILING_STOPWATCH_COUNT];
void profiling_stopwatch_init(uint32_t id, const char *name)
{
    if (id < PROFILING_STOPWATCH_COUNT) watches[id] = (stopwatch_t){.name = name};
}
void profiling_start(uint32_t id)
{
    if (id >= PROFILING_STOPWATCH_COUNT || watches[id].name == NULL) return;
    watches[id].start_us = (uint32_t)systime_us();
    watches[id].running = true;
}
void profiling_stop(uint32_t id)
{
    if (id >= PROFILING_STOPWATCH_COUNT || !watches[id].running) return;
    stopwatch_t *w = &watches[id];
    uint32_t elapsed = (uint32_t)systime_us() - w->start_us;
    w->running = false;
    w->count++;
    w->sum_us += elapsed;
    if (elapsed > w->max_us) w->max_us = elapsed;
}
bool profiling_get(uint32_t id, profiling_result_t *result)
{
    if (id >= PROFILING_STOPWATCH_COUNT || result == NULL || watches[id].name == NULL) return false;
    const stopwatch_t *w = &watches[id];
    *result = (profiling_result_t){w->name, w->count,
        w->count ? (float)w->sum_us / w->count : 0, w->max_us};
    return true;
}
void profiling_reset(void)
{
    for (uint32_t i = 0; i < PROFILING_STOPWATCH_COUNT; ++i) {
        watches[i].count = watches[i].sum_us = watches[i].max_us = 0;
        watches[i].running = false;
    }
}
#else
void profiling_stopwatch_init(uint32_t id, const char *name) { (void)id; (void)name; }
bool profiling_get(uint32_t id, profiling_result_t *result) { (void)id; (void)result; return false; }
void profiling_reset(void) {}
#endif
