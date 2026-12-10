#include "pico/stdlib.h"
#include "api.h"
#include "device.h"
#include "led.h"
#include "log.h"
#include "profiling.h"
#include "stdio-text-protocol.h"

int main(void)
{
    stdio_init_all();
    led_init();
    LOG_INF("%s %s\n", DEVICE_NAME, FIRMWARE_VERSION);
    stdio_text_protocol_init();
    profiling_init();
    uint64_t last_toggle = time_us_64();
    while (true) {
        profiling_iteration();
        uint64_t now = time_us_64();
        if (now - last_toggle >= 500000) {
            led_toggle();
            last_toggle = now;
        }
        const command_t *command = stdio_text_protocol_handle();
        if (command != NULL) api_handle(command);
    }
}
