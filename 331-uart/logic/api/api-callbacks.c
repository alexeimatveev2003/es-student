#include "api/api-commands.h"
#include "edge-task/edge-task.h"
#include "uart-task/uart-task.h"
#include "block-task/block-task.h"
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
#include <limits.h>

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

static const char text_line[] = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
static void print_text(const uint8_t *data, size_t size, uint32_t errors);

static void print_transfer(const char *label, const uint8_t *data, size_t size, uint32_t errors)
{
    printf("%s%.*s err:", label, (int)size, (const char *)data);
    if (errors == 0) { puts(" none"); return; }
    if (errors & PLATFORM_UART_FE) printf(" FE");
    if (errors & PLATFORM_UART_PE) printf(" PE");
    if (errors & PLATFORM_UART_BE) printf(" BE");
    if (errors & PLATFORM_UART_OE) printf(" OE");
    putchar('\n');
}

static void print_link_back(const uint8_t *data, size_t size, uint32_t errors)
{
    print_transfer("1->0: ", data, size, errors);
}

static void print_link_forth(const uint8_t *data, size_t size, uint32_t errors)
{
    print_transfer("0->1: ", data, size, errors);
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, data, size, print_link_back))
        puts("error: uart is busy");
}

static void cmd_link(const command_t *command)
{
    if (command->argc != 1) { puts("error: usage link <text>"); return; }
    size_t size = strlen(command->argv[0]);
    if (size > 32) { puts("error: text longer than 32"); return; }
    if (!uart_task_start(PLATFORM_UART0, PLATFORM_UART1,
                         (const uint8_t *)command->argv[0], size, print_link_forth))
        puts("error: uart is busy");
}

static void cmd_text(const command_t *command)
{
    (void)command;
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, (const uint8_t *)text_line,
                         sizeof(text_line) - 1, print_text))
        puts("error: uart is busy");
}

static void print_text(const uint8_t *data, size_t size, uint32_t errors)
{
    char buffer[96];
    int n = snprintf(buffer, sizeof(buffer), "text: %u chars ", (unsigned)size);
    if (n < 0 || (size_t)n + size + 8 > sizeof(buffer)) return;
    memcpy(buffer + n, data, size);
    n += (int)size;
    memcpy(buffer + n, " err:", 5); n += 5;
    if (errors == 0) { memcpy(buffer + n, " none", 6); n += 5; }
    else {
        if (errors & PLATFORM_UART_FE) n += snprintf(buffer+n,sizeof(buffer)-(size_t)n," FE");
        if (errors & PLATFORM_UART_PE) n += snprintf(buffer+n,sizeof(buffer)-(size_t)n," PE");
        if (errors & PLATFORM_UART_BE) n += snprintf(buffer+n,sizeof(buffer)-(size_t)n," BE");
        if (errors & PLATFORM_UART_OE) n += snprintf(buffer+n,sizeof(buffer)-(size_t)n," OE");
    }
    buffer[n] = '\0';
    puts(buffer);
}

static bool parse_percent(const char *text, int *value)
{
    if (*text == '\0') return false;
    const char *p = text + ((*text == '+' || *text == '-') ? 1 : 0);
    if (*p == '\0') return false;
    for (; *p; ++p) if (*p < '0' || *p > '9') return false;
    errno = 0;
    char *end;
    long parsed = strtol(text, &end, 10);
    if (errno == ERANGE || *end != '\0' || parsed < INT_MIN || parsed > INT_MAX) return false;
    *value = (int)parsed;
    return true;
}

static void cmd_baud_shift(const command_t *command)
{
    int percent;
    if (command->argc != 1 || !parse_percent(command->argv[0], &percent)) {
        puts("error: usage baud_shift <percent>"); return;
    }
    if (percent < -50 || percent > 50) { puts("error: percent must be -50..50"); return; }
    uint32_t requested = (uint32_t)((int64_t)115200 * (100 + percent) / 100);
    printf("baud_shift: uart1 %u baud\n", (unsigned)platform_uart_baud_set(PLATFORM_UART1, requested));
}

static bool parse_parity(const char *text, platform_parity_t *parity)
{
    if (strcmp(text,"none")==0) *parity=PLATFORM_PARITY_NONE;
    else if (strcmp(text,"even")==0) *parity=PLATFORM_PARITY_EVEN;
    else if (strcmp(text,"odd")==0) *parity=PLATFORM_PARITY_ODD;
    else return false;
    return true;
}

static const char *parity_name(platform_parity_t parity)
{
    static const char *names[] = {"none", "even", "odd"};
    return names[parity];
}

static void cmd_parity(const command_t *command)
{
    platform_parity_t rx, tx;
    if (command->argc != 2 || !parse_parity(command->argv[0], &rx) || !parse_parity(command->argv[1], &tx)) {
        puts("error: usage parity none|even|odd none|even|odd"); return;
    }
    platform_uart_parity_set(PLATFORM_UART0, rx);
    platform_uart_parity_set(PLATFORM_UART1, tx);
    printf("parity: uart0 %s, uart1 %s\n", parity_name(rx), parity_name(tx));
}

static uint8_t block_tx[64];
static bool block_irq_mode;

static void print_block(const uint8_t *data, size_t size, uint32_t errors)
{
    platform_uart_rx_irq_set(false);
    bool match = size <= sizeof(block_tx) && memcmp(data, block_tx, size) == 0;
    printf("block %s: %u/64 %s, err:", block_irq_mode ? "irq" : "poll",
           (unsigned)size, match ? "match" : "mismatch");
    if (errors == 0) puts(" none");
    else {
        if (errors & PLATFORM_UART_FE) printf(" FE");
        if (errors & PLATFORM_UART_PE) printf(" PE");
        if (errors & PLATFORM_UART_BE) printf(" BE");
        if (errors & PLATFORM_UART_OE) printf(" OE");
        putchar('\n');
    }
}

static void cmd_block(const command_t *command)
{
    if (command->argc != 1 ||
        (strcmp(command->argv[0], "irq") != 0 && strcmp(command->argv[0], "poll") != 0)) {
        puts("error: usage block irq|poll");
        return;
    }
    platform_uart_loop_set(false);
    platform_uart_baud_set(PLATFORM_UART0, 115200);
    platform_uart_baud_set(PLATFORM_UART1, 115200);
    platform_uart_parity_set(PLATFORM_UART0, PLATFORM_PARITY_NONE);
    platform_uart_parity_set(PLATFORM_UART1, PLATFORM_PARITY_NONE);
    platform_uart_rx_irq_set(false);
    for (size_t i = 0; i < sizeof(block_tx); ++i) block_tx[i] = (uint8_t)i;
    block_irq_mode = strcmp(command->argv[0], "irq") == 0;
    if (!uart_task_start(PLATFORM_UART1, PLATFORM_UART0, block_tx, sizeof(block_tx), print_block)) {
        puts("error: uart is busy");
        return;
    }
    platform_uart_rx_irq_set(block_irq_mode);
}

static bool scope_rx_ready;
static bool scope_block_ready;
static uint32_t scope_baud;
static uint8_t scope_rx[8];
static size_t scope_rx_size;
static uint32_t scope_errors;
static const uint16_t *scope_samples;
static uint32_t scope_sample_count;

static void print_scope_if_ready(void)
{
    if (!scope_rx_ready || !scope_block_ready) return;
    platform_uart_baud_set(PLATFORM_UART0, 115200);
    platform_uart_baud_set(PLATFORM_UART1, 115200);
    printf("scope: %u samples, %u Hz, %u baud, uart1 %.*s err:",
           (unsigned)scope_sample_count, PLATFORM_SAMPLE_RATE_HZ, (unsigned)scope_baud,
           (int)scope_rx_size, (const char *)scope_rx);
    if (scope_errors == 0) puts(" none");
    else {
        if (scope_errors & PLATFORM_UART_FE) printf(" FE");
        if (scope_errors & PLATFORM_UART_PE) printf(" PE");
        if (scope_errors & PLATFORM_UART_BE) printf(" BE");
        if (scope_errors & PLATFORM_UART_OE) printf(" OE");
        putchar('\n');
    }
    for (uint32_t i = 0; i < scope_sample_count; ++i) {
        if (i % 16 == 0 && i != 0) putchar('\n');
        printf("%u%s", (unsigned)scope_samples[i], i % 16 == 15 ? "" : " ");
    }
    puts("\nscope: end");
    scope_rx_ready = false;
    scope_block_ready = false;
}

static void print_scope_rx(const uint8_t *data, size_t size, uint32_t errors)
{
    scope_rx_size = size < sizeof(scope_rx) ? size : sizeof(scope_rx);
    memcpy(scope_rx, data, scope_rx_size);
    scope_errors = errors;
    scope_rx_ready = true;
    print_scope_if_ready();
}

static void print_scope(const uint16_t *samples, uint32_t count)
{
    scope_samples = samples;
    scope_sample_count = count;
    scope_block_ready = true;
    print_scope_if_ready();
}

static void cmd_scope(const command_t *command)
{
    uint32_t baud;
    if (command->argc != 2 || !parse_u32(command->argv[0], &baud) ||
        baud < 9600 || baud > 115200 || strlen(command->argv[1]) > 4) {
        puts("error: usage scope <baud> <text>");
        return;
    }
    platform_uart_loop_set(false);
    platform_uart_baud_set(PLATFORM_UART0, baud);
    platform_uart_baud_set(PLATFORM_UART1, baud);
    platform_uart_parity_set(PLATFORM_UART0, PLATFORM_PARITY_NONE);
    platform_uart_parity_set(PLATFORM_UART1, PLATFORM_PARITY_NONE);
    scope_baud = baud;
    scope_rx_ready = false;
    scope_block_ready = false;
    if (!block_task_start(PLATFORM_BLOCK_MAX, print_scope)) {
        platform_uart_baud_set(PLATFORM_UART0, 115200);
        platform_uart_baud_set(PLATFORM_UART1, 115200);
        puts("error: adc busy");
        return;
    }
    if (!uart_task_start(PLATFORM_UART0, PLATFORM_UART1,
                         (const uint8_t *)command->argv[1], strlen(command->argv[1]), print_scope_rx))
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
    {"link", "text from UART0 to UART1 and back: link <text>", cmd_link},
    {"baud_shift", "shift UART1 baud rate: baud_shift <percent>", cmd_baud_shift},
    {"text", "32 characters from UART1 to UART0", cmd_text},
    {"parity", "parity of UART0 and UART1: parity <rx> <tx>", cmd_parity},
    {"block", "receive a 64-byte block: block irq|poll", cmd_block},
    {"scope", "capture UART0 on ADC and relay through UART1: scope <baud> <text>", cmd_scope},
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
