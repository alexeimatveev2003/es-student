#include "platform/platform.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"

// Вход АЦП: GP26, канал 0; опорное напряжение и число уровней кода.
#define ADC_PIN 26
#define ADC_CHANNEL 0
#define ADC_TEMP_CHANNEL 4
#define ADC_VREF_V 3.3f
#define ADC_LEVELS 4096

// Выход заряда RC-цепи через внешний резистор.
#define CHARGE_PIN 22

static const uint LED_PIN = PICO_DEFAULT_LED_PIN;
static const uint BUTTON_PIN = 15;

static repeating_timer_t blink_timer;
static bool blink_running;
static volatile bool blink_on;
static volatile uint32_t blink_toggles;

typedef enum {
    ADC_FREE,
    ADC_CAPTURE,
} adc_user_t;

static volatile adc_user_t adc_user;
static repeating_timer_t capture_timer;
static uint16_t capture_samples[PLATFORM_CAPTURE_MAX];
static uint32_t capture_times[PLATFORM_CAPTURE_MAX];
static uint32_t capture_count;
static uint32_t capture_period_us;
static volatile uint32_t capture_index;
static volatile uint32_t capture_handler_us;

static bool on_capture(repeating_timer_t *timer)
{
    (void)timer;
    uint32_t start_us = time_us_32();
    uint32_t index = capture_index;
    capture_times[index] = start_us;
    capture_samples[index] = adc_read();
    capture_index = index + 1;
    capture_handler_us += time_us_32() - start_us;
    if (capture_index < capture_count) return true;
    adc_user = ADC_FREE;
    return false;
}

bool platform_adc_busy(void) { return adc_user != ADC_FREE; }

bool platform_capture_start(uint32_t count, uint32_t period_us)
{
    if (platform_adc_busy() || count == 0 || count > PLATFORM_CAPTURE_MAX || period_us < 10)
        return false;
    adc_select_input(ADC_CHANNEL);
    capture_count = count;
    capture_period_us = period_us;
    capture_index = 0;
    capture_handler_us = 0;
    adc_user = ADC_CAPTURE;
    if (!add_repeating_timer_us(-(int64_t)period_us, on_capture, NULL, &capture_timer)) {
        adc_user = ADC_FREE;
        return false;
    }
    return true;
}

bool platform_capture_done(void)
{
    return capture_count > 0 && !platform_adc_busy() && capture_index == capture_count;
}

void platform_capture_get(platform_capture_t *capture)
{
    *capture = (platform_capture_t){0};
    if (!platform_capture_done()) return;
    capture->samples = capture_samples;
    capture->count = capture_count;
    capture->period_us = capture_period_us;
    if (capture_count < 2) return;

    uint32_t min_interval = UINT32_MAX;
    uint32_t max_interval = 0;
    uint64_t elapsed_us = 0;
    for (uint32_t i = 1; i < capture_count; ++i) {
        uint32_t interval = capture_times[i] - capture_times[i - 1];
        if (interval < min_interval) min_interval = interval;
        if (interval > max_interval) max_interval = interval;
        elapsed_us += interval;
    }
    capture->min_interval_us = min_interval;
    capture->max_interval_us = max_interval;
    if (elapsed_us != 0)
        capture->handler_percent = 100.0f * capture_handler_us / (float)elapsed_us;
}

static bool on_blink(repeating_timer_t *timer)
{
    (void)timer;
    blink_on = !blink_on;
    gpio_put(LED_PIN, blink_on);
    blink_toggles++;
    return true;
}

bool platform_blink_start(uint32_t period_ms)
{
    if (period_ms < 10 || period_ms > 60000) return false;
    platform_blink_stop();
    blink_toggles = 0;
    blink_running = add_repeating_timer_ms(-(int32_t)period_ms, on_blink, NULL, &blink_timer);
    return blink_running;
}

uint32_t platform_blink_stop(void)
{
    if (blink_running) {
        cancel_repeating_timer(&blink_timer);
        blink_running = false;
    }
    blink_on = false;
    gpio_put(LED_PIN, false);
    return blink_toggles;
}

void platform_init(void)
{
    stdio_init_all();
    gpio_init(LED_PIN);
    gpio_put(LED_PIN, false);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    adc_init();
    adc_gpio_init(ADC_PIN);
    adc_set_temp_sensor_enabled(true);
    gpio_init(CHARGE_PIN);
    gpio_put(CHARGE_PIN, false);
    gpio_set_dir(CHARGE_PIN, GPIO_OUT);
}
void platform_led_set(bool on) { gpio_put(LED_PIN, on); }
bool platform_button_read(void) { return !gpio_get(BUTTON_PIN); }
void platform_charge_set(bool on) { gpio_put(CHARGE_PIN, on); }

float platform_voltage_read(void)
{
    adc_select_input(ADC_CHANNEL);
    return adc_read() * ADC_VREF_V / ADC_LEVELS;
}

float platform_temp_read(void)
{
    adc_select_input(ADC_TEMP_CHANNEL);
    float voltage = adc_read() * ADC_VREF_V / ADC_LEVELS;
    return 27.0f - (voltage - 0.706f) / 0.001721f;
}
