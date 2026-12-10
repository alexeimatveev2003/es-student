#include "api.h"
#include "device.h"
#include "profiling.h"
#include "pico/stdlib.h"
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *help;
    void (*callback)(const command_t *command);
} api_command_t;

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

static void cmd_info(const command_t *command) { (void)command; device_info(); }
static void cmd_uptime(const command_t *command)
{
    (void)command;
    printf("uptime: %llu ms\n", (unsigned long long)(time_us_64() / 1000));
}
static void cmd_calc_pi(const command_t *command)
{
    uint32_t terms = 1000000;
    if (command->argc > 1 || (command->argc == 1 && !parse_u32(command->argv[0], &terms))) {
        puts("error: usage calc_pi [terms]");
        return;
    }
    if (terms == 0) { puts("error: terms must be greater than 0"); return; }
    uint64_t start = time_us_64();
    double sum = 0.0;
    for (uint32_t i = 0; i < terms; ++i) {
        double term = 1.0 / (2.0 * i + 1.0);
        sum += (i & 1u) ? -term : term;
    }
    uint64_t elapsed_ms = (time_us_64() - start) / 1000;
    printf("pi: %.9f\n", 4.0 * sum);
    printf("time: %llu ms\n", (unsigned long long)elapsed_ms);
}
static void cmd_main_time_exec(const command_t *command)
{
    (void)command;
    printf("iteration avg %.2f us, max %u us\n", profiling_avg_us(), (unsigned)profiling_max_us());
}
static void cmd_main_time_reset(const command_t *command)
{
    (void)command;
    profiling_reset_max();
    puts("max reset");
}

static const api_command_t commands[] = {
    {"info", "device passport", cmd_info},
    {"uptime", "time since reset", cmd_uptime},
    {"calc_pi", "calculate pi: calc_pi [terms]", cmd_calc_pi},
    {"main_time_exec", "superloop iteration: average and maximum", cmd_main_time_exec},
    {"main_time_reset", "reset maximum iteration", cmd_main_time_reset},
};

void api_handle(const command_t *command)
{
    if (command->truncated) {
        puts("error: command longer than 63 characters or 4 arguments");
        return;
    }
    if (strcmp(command->name, "help") == 0) {
        printf("%-18s %s\n", "help", "list of commands");
        for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i)
            printf("%-18s %s\n", commands[i].name, commands[i].help);
        return;
    }
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); ++i) {
        if (strcmp(command->name, commands[i].name) == 0) {
            commands[i].callback(command);
            return;
        }
    }
    printf("error: unknown command '%s', try help\n", command->name);
}
