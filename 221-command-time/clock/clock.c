#include "clock.h"
#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include <stdio.h>

void clk_info(void)
{
    const struct { const char *name; clock_handle_t clock; uint source; } clocks[] = {
        {"clk_ref", clk_ref, CLOCKS_FC0_SRC_VALUE_CLK_REF},
        {"clk_sys", clk_sys, CLOCKS_FC0_SRC_VALUE_CLK_SYS},
        {"clk_peri", clk_peri, CLOCKS_FC0_SRC_VALUE_CLK_PERI},
        {"clk_usb", clk_usb, CLOCKS_FC0_SRC_VALUE_CLK_USB},
        {"clk_adc", clk_adc, CLOCKS_FC0_SRC_VALUE_CLK_ADC},
    };
    for (unsigned i = 0; i < sizeof(clocks) / sizeof(clocks[0]); i++)
        printf("%s: configured %u kHz, measured %u kHz\n", clocks[i].name,
               (unsigned)(clock_get_hz(clocks[i].clock) / 1000),
               (unsigned)frequency_count_khz(clocks[i].source));
    printf("rosc: %u kHz\n", (unsigned)frequency_count_khz(CLOCKS_FC0_SRC_VALUE_ROSC_CLKSRC));
}

void uptime(void)
{
    printf("uptime: %llu ms\n", (unsigned long long)(time_us_64() / 1000));
}
