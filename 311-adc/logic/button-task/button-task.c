#include "button-task/button-task.h"
#include "platform/platform.h"
#include <stddef.h>
#include "systime/systime.h"

#define DEBOUNCE_US (20 * 1000)

typedef enum {
    BUTTON_RELEASED,
    BUTTON_PRESS_PENDING,
    BUTTON_PRESSED,
    BUTTON_RELEASE_PENDING,
} button_state_t;

static button_state_t state;
static button_task_callback_t press_callback;
static uint64_t changed_us;
static uint32_t press_count;

void button_task_init(button_task_callback_t on_press)
{
    press_callback = on_press;
    state = BUTTON_RELEASED;
    changed_us = 0;
    press_count = 0;
}

void button_task_handle(void)
{
    bool pressed = platform_button_read();
    uint64_t now = systime_us();
    switch (state) {
    case BUTTON_RELEASED:
        if (pressed) { changed_us = now; state = BUTTON_PRESS_PENDING; }
        break;
    case BUTTON_PRESS_PENDING:
        if (!pressed) state = BUTTON_RELEASED;
        else if (now - changed_us >= DEBOUNCE_US) {
            state = BUTTON_PRESSED;
            ++press_count;
            if (press_callback != NULL) press_callback();
        }
        break;
    case BUTTON_PRESSED:
        if (!pressed) { changed_us = now; state = BUTTON_RELEASE_PENDING; }
        break;
    case BUTTON_RELEASE_PENDING:
        if (pressed) state = BUTTON_PRESSED;
        else if (now - changed_us >= DEBOUNCE_US) state = BUTTON_RELEASED;
        break;
    }
}

bool button_task_is_pressed(void)
{
    return state == BUTTON_PRESSED || state == BUTTON_RELEASE_PENDING;
}
uint32_t button_task_get_press_count(void) { return press_count; }
