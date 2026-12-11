#include "button-task/button-task.h"
#include "systime/systime.h"
#include <stddef.h>

#define DEBOUNCE_US (20 * 1000)
#define LONG_PRESS_US 1000000

typedef enum {
    BUTTON_RELEASED,
    BUTTON_PRESS_PENDING,
    BUTTON_PRESSED,
    BUTTON_RELEASE_PENDING,
} button_state_t;

typedef struct {
    button_state_t state;
    uint64_t changed_us;
    uint64_t pressed_us;
    uint32_t press_count;
    bool long_reported;
    button_task_callback_t on_press;
    button_task_callback_t on_long_press;
} button_t;
static button_t buttons[PLATFORM_BUTTON_COUNT];

void button_task_init(platform_button_t button, button_task_callback_t on_press,
                      button_task_callback_t on_long_press)
{
    if ((unsigned)button >= PLATFORM_BUTTON_COUNT) return;
    buttons[button] = (button_t){.state = BUTTON_RELEASED,
        .on_press = on_press, .on_long_press = on_long_press};
}

void button_task_handle(void)
{
    uint64_t now = systime_us();
    for (unsigned i = 0; i < PLATFORM_BUTTON_COUNT; ++i) {
        button_t *b = &buttons[i];
        bool pressed = platform_button_read((platform_button_t)i);
        switch (b->state) {
        case BUTTON_RELEASED:
            if (pressed) { b->changed_us = now; b->state = BUTTON_PRESS_PENDING; }
            break;
        case BUTTON_PRESS_PENDING:
            if (!pressed) b->state = BUTTON_RELEASED;
            else if (now - b->changed_us >= DEBOUNCE_US) {
                b->state = BUTTON_PRESSED;
                b->pressed_us = now;
                b->long_reported = false;
                ++b->press_count;
                if (b->on_long_press == NULL && b->on_press != NULL) b->on_press();
            }
            break;
        case BUTTON_PRESSED:
            if (!pressed) { b->changed_us = now; b->state = BUTTON_RELEASE_PENDING; }
            else if (b->on_long_press != NULL && !b->long_reported &&
                     now - b->pressed_us >= LONG_PRESS_US) {
                b->long_reported = true;
                b->on_long_press();
            }
            break;
        case BUTTON_RELEASE_PENDING:
            if (pressed) b->state = BUTTON_PRESSED;
            else if (now - b->changed_us >= DEBOUNCE_US) {
                b->state = BUTTON_RELEASED;
                if (b->on_long_press != NULL && !b->long_reported && b->on_press != NULL)
                    b->on_press();
            }
            break;
        }
    }
}

bool button_task_is_pressed(platform_button_t button)
{
    if ((unsigned)button >= PLATFORM_BUTTON_COUNT) return false;
    button_state_t state = buttons[button].state;
    return state == BUTTON_PRESSED || state == BUTTON_RELEASE_PENDING;
}
uint32_t button_task_get_press_count(platform_button_t button)
{
    return (unsigned)button < PLATFORM_BUTTON_COUNT ? buttons[button].press_count : 0;
}
