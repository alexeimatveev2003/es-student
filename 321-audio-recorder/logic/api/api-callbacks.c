#include "api/api-commands.h"
#include "api/api.h"
#include "button-task/button-task.h"
#include "block-task/block-task.h"
#include "device/device.h"
#include "profiling/profiling.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "systime/systime.h"
#include "firmware.h"
#include "platform/platform.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define TELEMETRY_DEFAULT_PERIOD_MS 100
#define STREAM_BLINK_PERIOD_MS 250
#define MIC_DEFAULT_WINDOW_MS 100

static bool parse_u32(const char *text, uint32_t *result)
{
    if (*text == '\0') return false;
    for (const char *p = text; *p; ++p)
        if (*p < '0' || *p > '9') return false;
    errno = 0;
    char *end;
    unsigned long value = strtoul(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || value > UINT32_MAX) return false;
    *result = (uint32_t)value;
    return true;
}

static void cmd_info(const command_t *command)
{
    (void)command;
    device_info_t info;
    device_get_info(&info);
    printf("name: %s\nversion: %s\nproject: %s\nrepo: %s\n", FIRMWARE_NAME, FIRMWARE_VERSION, FIRMWARE_PROJECT, FIRMWARE_REPO);
    printf("board: %s\nserial: %s\n", info.board, info.serial);
    printf("chip: manufacturer 0x%03x, part 0x%04x, revision %u\n", (unsigned)info.manufacturer, (unsigned)info.part, (unsigned)info.revision);
    printf("pico-sdk: %s\n", info.sdk_version);
}
static void cmd_get_voltage(const command_t *command)
{
    (void)command;
    if (platform_adc_busy()) { puts("error: adc busy"); return; }
    printf("voltage: %.3f V\n", platform_voltage_read());
}

static void cmd_get_temp(const command_t *command)
{
    (void)command;
    if (platform_adc_busy()) { puts("error: adc busy"); return; }
    printf("temp: %.1f C\n", platform_temp_read());
}

void api_print_telemetry(const telemetry_record_t *record)
{
    printf("tm: %llu %.3f %.1f\n", (unsigned long long)record->time_us,
           record->voltage_v, record->temp_c);
}

static void cmd_tm_start(const command_t *command)
{
    uint32_t period_ms = TELEMETRY_DEFAULT_PERIOD_MS;
    if (command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &period_ms))) {
        puts("error: usage tm_start [<period_ms>]");
        return;
    }
    if (platform_adc_busy()) { puts("error: adc busy"); return; }
    if (!telemetry_task_start(period_ms)) {
        puts("error: period_ms must be at least 10");
        return;
    }
    printf("telemetry: started, period %u ms\n", (unsigned)period_ms);
}

static void cmd_tm_stop(const command_t *command)
{
    (void)command;
    telemetry_task_stop();
    puts("telemetry: stopped");
}

static void cmd_charge_on(const command_t *command)
{
    (void)command;
    platform_charge_set(true);
    puts("charge: on");
}

static void cmd_charge_off(const command_t *command)
{
    (void)command;
    platform_charge_set(false);
    puts("charge: off");
}

static void cmd_timer_blink_start(const command_t *command)
{
    uint32_t period_ms;
    if (command->argc != 1 || !parse_u32(command->argv[0], &period_ms)) {
        puts("error: usage timer_blink_start <period_ms>");
        return;
    }
    if (!platform_blink_start(period_ms)) {
        puts("error: period_ms must be 10..60000");
        return;
    }
    led_task_set_state(LED_STATE_OFF);
    printf("timer_blink: started, period %u ms\n", (unsigned)period_ms);
}

static void cmd_timer_blink_stop(const command_t *command)
{
    (void)command;
    printf("timer_blink: stopped, %u toggles\n", (unsigned)platform_blink_stop());
}

static void cmd_cap_start(const command_t *command)
{
    uint32_t count, period_us;
    if (command->argc != 2 || !parse_u32(command->argv[0], &count) ||
        !parse_u32(command->argv[1], &period_us)) {
        puts("error: usage cap_start <N> <period_us>");
        return;
    }
    if (count == 0 || count > PLATFORM_CAPTURE_MAX || period_us < 10) {
        puts("error: N must be 1..2000, period_us at least 10");
        return;
    }
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN ||
        !platform_capture_start(count, period_us)) {
        puts("error: adc busy");
        return;
    }
    printf("capture: started, %u samples, period %u us\n", (unsigned)count, (unsigned)period_us);
}

static void cmd_cap_dump(const command_t *command)
{
    (void)command;
    if (platform_adc_busy()) { puts("error: adc busy"); return; }
    if (!platform_capture_done()) { puts("error: no capture"); return; }
    platform_capture_t capture;
    platform_capture_get(&capture);
    printf("capture: %u samples, period %u us, interval %u..%u us, handler %.1f %%\n",
           (unsigned)capture.count, (unsigned)capture.period_us,
           (unsigned)capture.min_interval_us, (unsigned)capture.max_interval_us,
           capture.handler_percent);
    for (uint32_t i = 0; i < capture.count; ++i) {
        if (i % 16 == 0) printf("cap:");
        printf(" %u", (unsigned)capture.samples[i]);
        if (i % 16 == 15 || i + 1 == capture.count) putchar('\n');
    }
}

static void print_dma_cap(const uint16_t *samples, uint32_t count, uint32_t time_us)
{
    uint16_t min_code = samples[0], max_code = samples[0];
    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (samples[i] < min_code) min_code = samples[i];
        if (samples[i] > max_code) max_code = samples[i];
        sum += samples[i];
    }
    uint64_t expected_us = (uint64_t)count * 1000000 / PLATFORM_SAMPLE_RATE_HZ;
    printf("dma_cap: %u samples in %u us, expected %llu us, min %u max %u mean %.1f\n",
           (unsigned)count, (unsigned)time_us, (unsigned long long)expected_us,
           (unsigned)min_code, (unsigned)max_code, (double)sum / count);
}

static void start_block(uint32_t count, block_task_callback_t on_block)
{
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN || !block_task_start(count, on_block))
        puts("error: adc busy");
}

static void cmd_dma_cap(const command_t *command)
{
    uint32_t count;
    if (command->argc != 1 || !parse_u32(command->argv[0], &count)) {
        puts("error: usage dma_cap <N>");
        return;
    }
    if (count == 0 || count > PLATFORM_BLOCK_MAX) {
        puts("error: N must be 1..8192");
        return;
    }
    start_block(count, print_dma_cap);
}

static void block_stats(const uint16_t *samples, uint32_t count,
                        float *mean, float *rms, float *peak)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; ++i) sum += samples[i];
    int32_t center = (int32_t)(sum / count);
    uint64_t squares = 0;
    uint32_t largest = 0;
    for (uint32_t i = 0; i < count; ++i) {
        int32_t deviation = (int32_t)samples[i] - center;
        uint32_t size = deviation < 0 ? (uint32_t)-deviation : (uint32_t)deviation;
        squares += (uint64_t)(deviation * deviation);
        if (size > largest) largest = size;
    }
    *mean = (float)sum / count;
    *rms = sqrtf((float)squares / count);
    *peak = (float)largest;
}

static void print_mic_bias(const uint16_t *samples, uint32_t count, uint32_t time_us)
{
    (void)time_us;
    float mean, rms, peak;
    block_stats(samples, count, &mean, &rms, &peak);
    printf("mic: bias %.3f V\n", platform_adc_volts(mean));
}

static void print_mic_level(const uint16_t *samples, uint32_t count, uint32_t time_us)
{
    (void)time_us;
    float mean, rms, peak;
    block_stats(samples, count, &mean, &rms, &peak);
    uint32_t window_ms = ((uint64_t)count * 1000 + PLATFORM_SAMPLE_RATE_HZ / 2) / PLATFORM_SAMPLE_RATE_HZ;
    printf("mic: level %.1f mV rms, peak %.1f mV, %u ms\n",
           platform_adc_volts(rms) * 1000, platform_adc_volts(peak) * 1000, (unsigned)window_ms);
}

static void cmd_mic_bias(const command_t *command)
{
    (void)command;
    start_block(PLATFORM_SAMPLE_RATE_HZ * MIC_DEFAULT_WINDOW_MS / 1000, print_mic_bias);
}

static void cmd_mic_level(const command_t *command)
{
    uint32_t window_ms = MIC_DEFAULT_WINDOW_MS;
    if (command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &window_ms))) {
        puts("error: usage mic_level [<ms>]");
        return;
    }
    uint64_t count = (uint64_t)window_ms * PLATFORM_SAMPLE_RATE_HZ / 1000;
    if (count == 0 || count > PLATFORM_BLOCK_MAX) {
        puts("error: ms must be 1..185");
        return;
    }
    start_block((uint32_t)count, print_mic_level);
}

void api_send_frame(const stream_header_t *header, const uint8_t *data, uint32_t bytes)
{
    platform_write(header, sizeof(*header));
    platform_write(data, bytes);
}

static void cmd_stream_start(const command_t *command)
{
    uint32_t bits = 16;
    if (command->argc > 1 ||
        (command->argc == 1 && !parse_u32(command->argv[0], &bits)) || (bits != 8 && bits != 16)) {
        puts("error: usage stream_start [8|16]");
        return;
    }
    if (telemetry_task_get_state() == TELEMETRY_STATE_RUN || !stream_task_start((uint8_t)bits)) {
        puts("error: adc busy");
        return;
    }
    platform_blink_start(STREAM_BLINK_PERIOD_MS);
    led_task_set_state(LED_STATE_OFF);
    printf("stream: started, %u Hz, %u bit\n", (unsigned)PLATFORM_SAMPLE_RATE_HZ, (unsigned)bits);
}

static void cmd_stream_stop(const command_t *command)
{
    (void)command;
    if (stream_task_get_state() == STREAM_STATE_RUN) {
        stream_task_stop();
        platform_blink_stop();
    }
    printf("stream: stopped, %u frames, %u samples, %u overruns\n",
           (unsigned)stream_task_get_frames(), (unsigned)stream_task_get_samples(),
           (unsigned)stream_task_get_overruns());
}

static void cmd_generate_tone(const command_t *command)
{
    uint32_t freq_hz;
    if (command->argc != 1 || !parse_u32(command->argv[0], &freq_hz)) {
        puts("error: usage generate_tone <Hz>");
        return;
    }
    if (!platform_tone_set(freq_hz)) {
        puts("error: Hz must be 0 or 20..20000");
        return;
    }
    if (freq_hz == 0) puts("tone: off");
    else printf("tone: %u Hz\n", (unsigned)freq_hz);
}

static void cmd_wdt_enable(const command_t *command)
{
    uint32_t timeout_ms;
    if (command->argc != 1 || !parse_u32(command->argv[0], &timeout_ms)) {
        puts("error: usage wdt_enable <timeout_ms>");
        return;
    }
    if (!platform_watchdog_enable(timeout_ms)) {
        puts("error: timeout_ms must be 1..8388");
        return;
    }
    printf("wdt: enabled, timeout %u ms\n", (unsigned)timeout_ms);
}

static void cmd_hang(const command_t *command)
{
    (void)command;
    puts("hang: superloop stopped");
    // Намеренное зависание суперцикла для проверки сторожевого таймера.
    while (1) {
    }
}

static void cmd_reset_reason(const command_t *command)
{
    (void)command;
    uint32_t restarts;
    bool watchdog = platform_watchdog_caused_reset(&restarts);
    printf("reset: %s, restarts %u\n", watchdog ? "watchdog" : "other", (unsigned)restarts);
}

static void cmd_uptime(const command_t *command)
{
    (void)command;
    printf("uptime: %llu ms\n", (unsigned long long)systime_ms());
}
static void cmd_pi_start(const command_t *command)
{
    uint32_t terms = 1000000;
    if (command->argc > 1 || (command->argc == 1 && !parse_u32(command->argv[0], &terms))) {
        puts("error: usage pi_start [<terms>]");
        return;
    }
    if (terms == 0) { puts("error: terms must be greater than 0"); return; }
    if (!pi_task_start(terms)) { puts("error: pi is busy"); return; }
    printf("pi: started, %u terms\n", (unsigned)terms);
}
static void cmd_pi(const command_t *command)
{
    (void)command;
    pi_result_t result;
    switch (pi_task_get_result(&result)) {
    case PI_NOT_STARTED: puts("pi: not started"); break;
    case PI_RUNNING: puts("pi: running"); break;
    case PI_READY:
        printf("pi: %.9f in %llu ms\n", result.value, (unsigned long long)result.elapsed_ms);
        break;
    }
}
static void cmd_profiling(const command_t *command)
{
    (void)command;
#if PROFILING_ENABLED
    profiling_result_t result;
    for (uint32_t id = 0; id < PROFILING_STOPWATCH_COUNT; ++id) {
        if (profiling_get(id, &result))
            printf("%-10s count %u mean %.2f us  max %u us\n", result.name,
                   (unsigned)result.count, result.mean_us, (unsigned)result.max_us);
    }
#else
    puts("profiling is disabled in this build");
#endif
}
static void cmd_profiling_reset(const command_t *command)
{
    (void)command;
    profiling_reset();
    puts("profiling reset");
}

static void print_led(void)
{
    const char *state = "off";
    switch (led_task_get_state()) {
    case LED_STATE_OFF: state = "off"; break;
    case LED_STATE_ON: state = "on"; break;
    case LED_STATE_BLINK: state = "blink"; break;
    }
    printf("led: %s, period %u ms\n", state, (unsigned)led_task_get_period_ms());
}
static void cmd_led_enable(const command_t *command)
{
    (void)command; led_task_set_state(LED_STATE_ON); print_led();
}
static void cmd_led_disable(const command_t *command)
{
    (void)command; led_task_set_state(LED_STATE_OFF); print_led();
}
static void cmd_led_blink(const command_t *command)
{
    (void)command; led_task_set_state(LED_STATE_BLINK); print_led();
}
static void cmd_led_period(const command_t *command)
{
    uint32_t period_ms;
    if (command->argc != 1 || !parse_u32(command->argv[0], &period_ms)) {
        puts("error: usage led_period <period_ms>");
        return;
    }
    if (!led_task_set_period_ms(period_ms)) {
        puts("error: period_ms must be greater than 0");
        return;
    }
    print_led();
}

static void cmd_button(const command_t *command)
{
    (void)command;
    printf("button: %s, presses %u\n", button_task_is_pressed() ? "pressed" : "released", (unsigned)button_task_get_press_count());
}

const api_command_t api_commands[] = {
    {"button", "button state and press count", cmd_button},
    {"info", "device passport", cmd_info},
    {"get_voltage", "voltage on GP26, ADC input 0", cmd_get_voltage},
    {"get_temp", "chip temperature, degrees Celsius", cmd_get_temp},
    {"tm_start", "start telemetry: tm_start [period_ms]", cmd_tm_start},
    {"tm_stop", "stop telemetry", cmd_tm_stop},
    {"charge_on", "charge RC circuit through GP22", cmd_charge_on},
    {"charge_off", "discharge RC circuit through GP22", cmd_charge_off},
    {"timer_blink_start", "blink led by timer: timer_blink_start <period_ms>", cmd_timer_blink_start},
    {"timer_blink_stop", "stop timer blink, number of toggles", cmd_timer_blink_stop},
    {"cap_start", "capture ADC: cap_start <N> <period_us>", cmd_cap_start},
    {"cap_dump", "capture samples, interval range and handler load", cmd_cap_dump},
    {"dma_cap", "capture ADC block through DMA: dma_cap <N>", cmd_dma_cap},
    {"mic_bias", "microphone DC bias, volts", cmd_mic_bias},
    {"mic_level", "microphone rms and peak: mic_level [ms]", cmd_mic_level},
    {"stream_start", "start sample stream: stream_start [8|16]", cmd_stream_start},
    {"stream_stop", "stop sample stream and report totals", cmd_stream_stop},
    {"generate_tone", "PWM test tone: generate_tone <Hz>", cmd_generate_tone},
    {"wdt_enable", "enable watchdog: wdt_enable <timeout_ms>", cmd_wdt_enable},
    {"hang", "stop superloop to test watchdog recovery", cmd_hang},
    {"reset_reason", "last reset cause and consecutive watchdog resets", cmd_reset_reason},
    {"uptime", "time since reset", cmd_uptime},
    {"pi_start", "start calculation: pi_start [terms]", cmd_pi_start},
    {"pi", "calculation state or result", cmd_pi},
    {"led_enable", "turn led on", cmd_led_enable},
    {"led_disable", "turn led off", cmd_led_disable},
    {"led_blink", "blink led", cmd_led_blink},
    {"led_period", "set period: led_period <period_ms>", cmd_led_period},
    {"profiling", "stopwatch statistics", cmd_profiling},
    {"profiling_reset", "reset stopwatch statistics", cmd_profiling_reset},
};

const uint32_t api_command_count = sizeof(api_commands) / sizeof(api_commands[0]);
