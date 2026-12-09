#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
const uint LED_PIN = 25;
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

void set_led(bool on)
{
    gpio_put(LED_PIN, on);
    printf("led %s\n", on ? "on" : "off");
}

bool handle_command(int command, bool led)
{
    if (command == 'e') { led = true; set_led(led); }
    else if (command == 'd') { led = false; set_led(led); }
    else { printf("unknown command: %c\n", command); }
    return led;
}

int main(void)
{
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_put(LED_PIN, false);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    bool led = false;
    bool previous = true;
    while (1)
    {
        bool current = get_button_debounce(BUTTON_PIN);
        if (previous == true && current == false)
        {
            led = !led;
            set_led(led);
        }
        previous = current;
        int command = getchar_timeout_us(0);
        if (command == PICO_ERROR_TIMEOUT) { continue; }
        led = handle_command(command, led);
    }
}
