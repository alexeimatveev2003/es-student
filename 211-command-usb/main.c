#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "led.h"
#include "log.h"
#include "device.h"

const uint BUTTON_PIN = 15;
const uint DEBOUNCE_MS = 50;
#define LINE_SIZE 32
char line[LINE_SIZE];
uint line_length = 0;
static bool line_overflow = false;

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

void handle_command(const char *command)
{
    if (strcmp(command, "enable") == 0)
    {
        led_set(true);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (strcmp(command, "disable") == 0)
    {
        led_set(false);
        LOG_INF("led %s\n", led_is_on() ? "on" : "off");
    }
    else if (strcmp(command, "info") == 0) { device_info(); }
    else if (strcmp(command, "version") == 0) { log_version(); }
    else { LOG_ERR("unknown command: %s\n", command); }
}

void read_line(void)
{
    int symbol = getchar_timeout_us(0);
    if (symbol == PICO_ERROR_TIMEOUT) { return; }
    if (symbol == '\r' || symbol == '\n')
    {
        putchar('\n');
        line[line_length] = '\0';
        if (line_overflow)
        {
            LOG_ERR("command too long\n");
        }
        else if (line_length > 0)
        {
            LOG_DBG("got %s\n", line);
            handle_command(line);
        }
        line_length = 0;
        line_overflow = false;
        return;
    }
    // Reject a whole oversized command rather than execute a truncated prefix.
    if (line_overflow) { return; }
    if (line_length + 1 < LINE_SIZE)
    {
        line[line_length] = (char)symbol;
        line_length = line_length + 1;
        putchar(symbol);
    }
    else { line_overflow = true; }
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
        read_line();
    }
}
