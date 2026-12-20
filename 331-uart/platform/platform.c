#include "platform/platform.h"
#include "pico/stdlib.h"
#include "hardware/adc.h"
#include "hardware/uart.h"
#include "hardware/gpio.h"
#include "hardware/structs/uart.h"
#include "hardware/regs/uart.h"

#define LINE_PIN 22
#define ADC_PIN 26
#define ADC_CHANNEL 0
#define ADC_VREF_V 3.3f
#define ADC_LEVELS 4096
#define UART0_TX_PIN 0
#define UART0_RX_PIN 1
#define UART1_TX_PIN 8
#define UART1_RX_PIN 9
#define UART_BAUD 115200

static uart_inst_t *uart_of(platform_uart_t uart)
{
    return uart == PLATFORM_UART0 ? uart0 : uart1;
}

void platform_uart_loop_set(bool internal)
{
    gpio_set_function(UART0_TX_PIN, internal ? GPIO_FUNC_NULL : GPIO_FUNC_UART);
    gpio_set_function(UART0_RX_PIN, internal ? GPIO_FUNC_NULL : GPIO_FUNC_UART);
    if (internal) hw_set_bits(&uart_get_hw(uart0)->cr, UART_UARTCR_LBE_BITS);
    else hw_clear_bits(&uart_get_hw(uart0)->cr, UART_UARTCR_LBE_BITS);
}

void platform_uart_clear(platform_uart_t uart)
{
    uart_inst_t *instance = uart_of(uart);
    while (uart_is_readable(instance)) (void)uart_get_hw(instance)->dr;
    uart_get_hw(instance)->rsr = 0;
}

bool platform_uart_put(platform_uart_t uart, uint8_t byte)
{
    uart_inst_t *instance = uart_of(uart);
    if (!uart_is_writable(instance)) return false;
    uart_putc_raw(instance, byte);
    return true;
}

bool platform_uart_busy(platform_uart_t uart)
{
    return (uart_get_hw(uart_of(uart))->fr & UART_UARTFR_BUSY_BITS) != 0;
}

size_t platform_uart_read(platform_uart_t uart, uint8_t *data, size_t size)
{
    uart_inst_t *instance = uart_of(uart);
    size_t count = 0;
    while (uart_is_readable(instance) && count < size)
        data[count++] = (uint8_t)(uart_get_hw(instance)->dr & 0xffu);
    return count;
}

uint32_t platform_uart_errors(platform_uart_t uart)
{
    return uart_get_hw(uart_of(uart))->rsr & 0xfu;
}

uint32_t platform_uart_baud_set(platform_uart_t uart, uint32_t baud)
{
    return uart_set_baudrate(uart_of(uart), baud);
}

void platform_uart_parity_set(platform_uart_t uart, platform_parity_t parity)
{
    static const uart_parity_t parities[] = {UART_PARITY_NONE, UART_PARITY_EVEN, UART_PARITY_ODD};
    uart_set_format(uart_of(uart), 8, 1, parities[parity]);
}

void platform_line_set(platform_line_mode_t mode, bool high)
{
    if (mode == PLATFORM_LINE_PUSH_PULL) {
        gpio_disable_pulls(LINE_PIN);
        gpio_put(LINE_PIN, high);
        gpio_set_dir(LINE_PIN, GPIO_OUT);
        return;
    }
    gpio_pull_up(LINE_PIN);
    gpio_put(LINE_PIN, false);
    gpio_set_dir(LINE_PIN, high ? GPIO_IN : GPIO_OUT);
}

platform_line_state_t platform_line_state(void)
{
    return (platform_line_state_t) {
        .function = gpio_get_function(LINE_PIN),
        .output = gpio_is_dir_out(LINE_PIN),
        .high = gpio_get(LINE_PIN),
    };
}

float platform_voltage_read(void)
{
    adc_select_input(ADC_CHANNEL);
    return adc_read() * ADC_VREF_V / ADC_LEVELS;
}

void platform_adc_scan(uint16_t codes[5])
{
    for (uint channel = 0; channel < 4; ++channel) {
        adc_gpio_init(26 + channel);
        adc_select_input(channel);
        codes[channel] = adc_read();
    }
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);
    codes[4] = adc_read();
    adc_set_temp_sensor_enabled(false);
    adc_select_input(ADC_CHANNEL);
}
static const uint LED_PIN = PICO_DEFAULT_LED_PIN;
static const uint BUTTON_PIN = 15;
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
    uart_init(uart0, UART_BAUD);
    platform_uart_loop_set(true);
    uart_init(uart1, UART_BAUD);
    gpio_set_function(UART1_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART1_RX_PIN, GPIO_FUNC_UART);
    adc_gpio_init(ADC_PIN);
    gpio_init(LINE_PIN);
    platform_line_set(PLATFORM_LINE_PUSH_PULL, false);
}
void platform_led_set(bool on) { gpio_put(LED_PIN, on); }
bool platform_button_read(void) { return !gpio_get(BUTTON_PIN); }
