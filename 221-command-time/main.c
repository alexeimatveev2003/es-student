#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "led.h"
#include "log.h"
#include "device.h"
#include "command.h"
#include "memory.h"
#include "clock.h"
#include "profiling.h"

const uint BLINK_HALF_PERIOD_MS = 500;
// Course table estimate: 585 cycles per term, about 4.7 s at 125 MHz.
// Measured on this Pico with the current compiler/SDK: 3.247 s.
const uint CALC_PI_TERMS = 1000000;
volatile double pi_result;
uint64_t last_toggle_us = 0;
#define LINE_SIZE 32
char line[LINE_SIZE];
uint line_length = 0;
static bool line_overflow = false;

void blink(void)
{
    uint64_t now_us = time_us_64();
    if (now_us - last_toggle_us >= BLINK_HALF_PERIOD_MS * 1000) {
        last_toggle_us = now_us;
        led_toggle();
    }
}

double calc_pi(uint terms)
{
    double sum = 0.0, sign = 1.0;
    for (uint k = 0; k < terms; k++) {
        sum += sign / (2 * k + 1);
        sign = -sign;
    }
    return 4.0 * sum;
}

void cmd_calc_pi(void)
{
    uint64_t start_us = time_us_64();
    pi_result = calc_pi(CALC_PI_TERMS);
    uint64_t spent_us = time_us_64() - start_us;
    printf("pi: %.8f\n", pi_result);
    printf("time: %llu ms\n", (unsigned long long)(spent_us / 1000));
}

void cmd_clk_info(void) { clk_info(); }
void cmd_uptime(void) { uptime(); }
void cmd_clk_sys_low(void) { clk_sys_low(); }
void cmd_clk_sys_default(void) { clk_sys_default(); }
void cmd_main_time_exec(void)
{
    printf("iteration avg %.2f us, max %u us\n", profiling_avg_us(), (unsigned)profiling_max_us());
}
void cmd_main_time_reset(void)
{
    profiling_reset_max();
    puts("max reset");
}

void cmd_info(void)
{
    device_info();
}

void cmd_version(void)
{
    log_version();
}

void cmd_ping(void)
{
    printf("pong\n");
}

void cmd_mem_info(void)
{
    mem_info();
}

void cmd_fw_info(void)
{
    fw_info();
}

void cmd_dev_info(void)
{
    dev_info();
}

void cmd_boot_info(void)
{
    boot_info();
}

const struct command_t commands[] = {
    { "clk_info", cmd_clk_info },
    { "uptime", cmd_uptime },
    { "calc_pi", cmd_calc_pi },
    { "clk_sys_low", cmd_clk_sys_low },
    { "clk_sys_default", cmd_clk_sys_default },
    { "main_time_exec", cmd_main_time_exec },
    { "main_time_reset", cmd_main_time_reset },
    { "info", cmd_info },
    { "version", cmd_version },
    { "ping", cmd_ping },
    { "mem_info", cmd_mem_info },
    { "fw_info", cmd_fw_info },
    { "dev_info", cmd_dev_info },
    { "boot_info", cmd_boot_info },
};

const uint command_count = sizeof(commands) / sizeof(commands[0]);

void handle_command(const char *command)
{
    for (uint i = 0; i < command_count; i++)
    {
        if (strcmp(command, commands[i].name) == 0)
        {
            if (commands[i].handler != NULL)
            {
                commands[i].handler();
            }
            return;
        }
    }
    LOG_ERR("unknown command: %s\n", command);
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
    profiling_init();
    while (1)
    {
        profiling_iteration();
        blink();
        read_line();
    }
}
