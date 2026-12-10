#include "clock.h"
#include "hardware/clocks.h"
#include "pico/stdlib.h"
#include "log.h"
#include <stdio.h>

const uint32_t CLK_SYS_LOW_KHZ = 62500;

// By default set_sys_clock_pll() sources clk_peri from the 48 MHz USB PLL
// when PICO_CLOCK_ADJUST_PERI_CLOCK_WITH_SYS_CLOCK is 0.
static void clk_sys_set(uint32_t khz)
{
    if (set_sys_clock_khz(khz, false))
        LOG_INF("clk_sys %u kHz\n", (unsigned)khz);
    else
        LOG_ERR("clk_sys %u kHz is not set\n", (unsigned)khz);
}

void clk_sys_low(void) { clk_sys_set(CLK_SYS_LOW_KHZ); }
void clk_sys_default(void) { clk_sys_set(SYS_CLK_KHZ); }

void clk_info(void)
{
    const struct { const char *name; clock_handle_t clock; uint source; } clocks[] = {
        {"clk_ref", clk_ref, CLOCKS_FC0_SRC_VALUE_CLK_REF},
        {"clk_sys", clk_sys, CLOCKS_FC0_SRC_VALUE_CLK_SYS},
        {"clk_peri", clk_peri, CLOCKS_FC0_SRC_VALUE_CLK_PERI},
        {"clk_usb", clk_usb, CLOCKS_FC0_SRC_VALUE_CLK_USB},
        {"clk_adc", clk_adc, CLOCKS_FC0_SRC_VALUE_CLK_ADC},
    };
    printf("%-8s %9s %12s\n", "signal", "set_khz", "measured_khz");
    for (unsigned i = 0; i < sizeof(clocks) / sizeof(clocks[0]); i++)
        printf("%-8s %9u %12u\n", clocks[i].name,
               (unsigned)(clock_get_hz(clocks[i].clock) / 1000),
               (unsigned)frequency_count_khz(clocks[i].source));
    printf("%-8s %9s %12u\n", "rosc", "-",
           (unsigned)frequency_count_khz(CLOCKS_FC0_SRC_VALUE_ROSC_CLKSRC));
}

void uptime(void)
{
    printf("uptime: %llu ms\n", (unsigned long long)(time_us_64() / 1000));
}
