#include "pico/stdlib.h"
#include "api.h"
#include "button-task.h"
#include "firmware.h"
#include "led-task.h"
#include "logging/log.h"
#include "profiling/profiling.h"
#include "stdio-text-protocol/stdio-text-protocol.h"

int main(void)
{
    stdio_init_all();
    led_task_init();
    button_task_init();
    LOG_INF("%s %s\n", FIRMWARE_NAME, FIRMWARE_VERSION);
    stdio_text_protocol_init();
    profiling_stopwatch_init(0, "loop");
    profiling_stopwatch_init(1, "command");
    profiling_stopwatch_init(2, "led");
    while (true) {
        profiling_start(0);
        profiling_start(2);
        led_task_handle();
        button_task_handle();
        profiling_stop(2);
        profiling_start(1);
        const command_t *command = stdio_text_protocol_handle();
        if (command != NULL) api_handle(command);
        profiling_stop(1);
        profiling_stop(0);
    }
}
