#pragma once

#include "pico/types.h"

// Every command handler takes no arguments and returns no value.
typedef void (*command_handler_t)(void);

struct command_t
{
    const char *name;
    command_handler_t handler;
};

// Storage is defined once in main.c; this is only its declaration.
extern const struct command_t commands[];
extern const uint command_count;
