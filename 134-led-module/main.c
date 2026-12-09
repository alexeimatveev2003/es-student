#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "led.h"
#include "log.h"
#include "device.h"
const uint BUTTON_PIN = 15;
const uint DEBOUNCE_MS = 50;

bool get_button_debounce(uint pin)
{
    static bool stable = true;
    static bool candidate = true;
    static uint64_t changed_at_us = 0;
    bool raw = gpio_get(pin);
    uint64_t now_us = time_us_64();

    if (raw != candidate)
    {
        candidate = raw;
        changed_at_us = now_us;
    }
    // Confirm both press and release only after a stable input interval.
    if (now_us - changed_at_us >= (uint64_t)DEBOUNCE_MS * 1000)
        stable = candidate;
    sleep_ms(1);
    return stable;
}

void handle_command(int command)
{
    if (command == 'e')
    {
        led_set(true);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (command == 'd')
    {
        led_set(false);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (command == 'v') { log_version(); }
    else if (command == 'i') { device_info(); }
    else { LOG_ERR("unknown command: %c\n", command); }
}
int main(void)
{
    stdio_init_all();
    led_init();
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    bool previous = true;
    while (1)
    {
        bool current = get_button_debounce(BUTTON_PIN);
        if (previous == true && current == false)
        {
            led_toggle();
            LOG_INF("led %s\n", led_is_on() ? "on" : "off");
        }
        previous = current;
        int command = getchar_timeout_us(0);
        if (command == PICO_ERROR_TIMEOUT) { continue; }
        LOG_DBG("got %c\n", command);
        handle_command(command);
    }
}
