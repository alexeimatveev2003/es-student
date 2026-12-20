#include "api/api-commands.h"
#include "edge-task/edge-task.h"
#include "uart-task/uart-task.h"
#include "button-task/button-task.h"
#include "device/device.h"
#include "profiling/profiling.h"
#include "led-task/led-task.h"
#include "pi-task/pi-task.h"
#include "systime/systime.h"
#include "firmware.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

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
static void print_edge(platform_line_mode_t mode, bool ok, uint32_t rise_us, uint32_t fall_us)
{
    const char *name = mode == PLATFORM_LINE_PUSH_PULL ? "pp" : "od";
    if (!ok) printf("edge %s: timeout\n", name);
    else printf("edge %s: rise %.1f ms, fall %.1f ms\n", name, rise_us / 1000.0, fall_us / 1000.0);
}

static void cmd_edge(const command_t *command)
{
    platform_line_mode_t mode;
    if (command->argc != 1) {
        puts("error: usage edge pp|od");
        return;
    }
    if (strcmp(command->argv[0], "pp") == 0) mode = PLATFORM_LINE_PUSH_PULL;
    else if (strcmp(command->argv[0], "od") == 0) mode = PLATFORM_LINE_OPEN_DRAIN;
    else {
        puts("error: usage edge pp|od");
        return;
    }
    if (!edge_task_start(mode, print_edge)) puts("error: edge is busy");
}

static void cmd_loop(const command_t *command)
{
    if (command->argc != 1 ||
        (strcmp(command->argv[0], "internal") != 0 && strcmp(command->argv[0], "pins") != 0)) {
        puts("error: usage loop internal|pins");
        return;
    }
    bool internal = strcmp(command->argv[0], "internal") == 0;
    platform_uart_loop_set(internal);
    printf("loop: %s\n", internal ? "internal" : "pins");
}

static void print_uart_result(const uint8_t *data, size_t size, uint32_t errors)
{
    printf("rx: %.*s err:", (int)size, (const char *)data);
    if (errors == 0) {
        puts(" none");
        return;
    }
    if (errors & PLATFORM_UART_FE) printf(" FE");
    if (errors & PLATFORM_UART_PE) printf(" PE");
    if (errors & PLATFORM_UART_BE) printf(" BE");
    if (errors & PLATFORM_UART_OE) printf(" OE");
    putchar('\n');
}

static void cmd_echo(const command_t *command)
{
    if (command->argc != 1) {
        puts("error: usage echo <text>");
        return;
    }
    size_t size = strlen(command->argv[0]);
    if (size > 32) {
        puts("error: text longer than 32");
        return;
    }
    if (!uart_task_start(PLATFORM_UART0, PLATFORM_UART0,
                         (const uint8_t *)command->argv[0], size, print_uart_result))
        puts("error: uart is busy");
}

static void cmd_get_voltage(const command_t *command)
{
    (void)command;
    printf("voltage: %.3f V\n", platform_voltage_read());
}

static void cmd_adc_scan(const command_t *command)
{
    (void)command;
    uint16_t codes[5];
    platform_adc_scan(codes);
    for (unsigned i = 0; i < 5; ++i)
        printf("adc%u: raw %u\n", i, (unsigned)codes[i]);
}

static void cmd_line(const command_t *command)
{
    if (command->argc != 2 ||
        (strcmp(command->argv[0], "pp") != 0 && strcmp(command->argv[0], "od") != 0) ||
        (strcmp(command->argv[1], "0") != 0 && strcmp(command->argv[1], "1") != 0)) {
        puts("error: usage line pp|od 0|1");
        return;
    }
    if (edge_task_is_busy()) {
        puts("error: edge is busy");
        return;
    }
    platform_line_mode_t mode = strcmp(command->argv[0], "pp") == 0 ?
        PLATFORM_LINE_PUSH_PULL : PLATFORM_LINE_OPEN_DRAIN;
    platform_line_set(mode, command->argv[1][0] == '1');
    platform_line_state_t pin = platform_line_state();
    printf("GP22: function %u, %s, input %u\n", pin.function,
           pin.output ? "output" : "input", (unsigned)pin.high);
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
    {"edge", "rise and fall of the RC line: edge pp|od", cmd_edge},
    {"loop", "UART0 loop mode: loop internal|pins", cmd_loop},
    {"echo", "text through UART0 and back: echo <text>", cmd_echo},
    {"get_voltage", "RC node voltage on GP26", cmd_get_voltage},
    {"adc_scan", "diagnostic codes on ADC channels 0..4", cmd_adc_scan},
    {"line", "hold GP22 for diagnostics: line pp|od 0|1", cmd_line},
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
