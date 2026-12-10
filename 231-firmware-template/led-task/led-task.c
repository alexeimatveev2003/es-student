#include "led-task.h"
#include "pico/stdlib.h"
#include "systime/systime.h"

#define LED_PIN PICO_DEFAULT_LED_PIN
static led_state_t led_state;
static uint32_t led_period_ms = 1000;
static uint64_t last_us;


void led_task_set_state(led_state_t state)
{
    led_state = state;
    switch (state) {
    case LED_STATE_OFF:
        gpio_put(LED_PIN, false);
        break;
    case LED_STATE_ON:
        gpio_put(LED_PIN, true);
        break;
    case LED_STATE_BLINK:
        gpio_put(LED_PIN, !gpio_get_out_level(LED_PIN));
        last_us = systime_us();
        break;
    }
}

void led_task_init(void)
{
    gpio_init(LED_PIN);
    gpio_put(LED_PIN, false);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    led_period_ms = 1000;
    led_task_set_state(LED_STATE_BLINK);
}

void led_task_handle(void)
{
    switch (led_state) {
    case LED_STATE_OFF:
    case LED_STATE_ON:
        break;
    case LED_STATE_BLINK:
        if (systime_period_elapsed(&last_us, (uint64_t)led_period_ms * 500))
            gpio_put(LED_PIN, !gpio_get_out_level(LED_PIN));
        break;
    }
}

led_state_t led_task_get_state(void) { return led_state; }
uint32_t led_task_get_period_ms(void) { return led_period_ms; }
bool led_task_set_period_ms(uint32_t period_ms)
{
    if (period_ms == 0) return false;
    led_period_ms = period_ms;
    return true;
}

void led_task_next_state(void)
{
    switch (led_state) {
    case LED_STATE_OFF: led_task_set_state(LED_STATE_ON); break;
    case LED_STATE_ON: led_task_set_state(LED_STATE_BLINK); break;
    case LED_STATE_BLINK: led_task_set_state(LED_STATE_OFF); break;
    }
}
