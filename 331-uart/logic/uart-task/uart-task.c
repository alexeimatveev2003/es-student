#include "uart-task/uart-task.h"
#include "systime/systime.h"
#include <string.h>

#define QUIET_US 1000u
typedef enum { UART_IDLE, UART_SEND, UART_DRAIN, UART_QUIET } uart_state_t;
static uart_state_t state;
static platform_uart_t tx_uart, rx_uart;
static uint8_t tx_data[UART_TASK_MAX], rx_data[UART_TASK_MAX];
static size_t tx_size, tx_sent, rx_size;
static uint64_t quiet_start;
static uart_task_callback_t callback;

bool uart_task_start(platform_uart_t tx, platform_uart_t rx, const uint8_t *data, size_t size,
                     uart_task_callback_t on_done)
{
    if (state != UART_IDLE || size > UART_TASK_MAX || data == NULL || on_done == NULL) return false;
    memcpy(tx_data, data, size);
    tx_size = size;
    tx_sent = rx_size = 0;
    tx_uart = tx;
    rx_uart = rx;
    callback = on_done;
    platform_uart_clear(rx_uart);
    state = UART_SEND;
    return true;
}

void uart_task_handle(void)
{
    switch (state) {
    case UART_IDLE:
        return;
    case UART_SEND:
        while (tx_sent < tx_size && platform_uart_put(tx_uart, tx_data[tx_sent])) ++tx_sent;
        if (tx_sent == tx_size) state = UART_DRAIN;
        break;
    case UART_DRAIN:
        if (!platform_uart_busy(tx_uart)) {
            quiet_start = systime_us();
            state = UART_QUIET;
        }
        break;
    case UART_QUIET:
        if (systime_us() - quiet_start >= QUIET_US) {
            rx_size += platform_uart_read(rx_uart, rx_data + rx_size, sizeof(rx_data) - rx_size);
            if (rx_size == sizeof(rx_data) || !platform_uart_busy(rx_uart)) {
                uart_task_callback_t done = callback;
                uint32_t errors = platform_uart_errors(rx_uart);
                state = UART_IDLE;
                callback = NULL;
                done(rx_data, rx_size, errors);
            } else {
                quiet_start = systime_us();
            }
        }
        break;
    }
}
