#include "stdio-text-protocol/stdio-text-protocol.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"

static char line[STDIO_TEXT_PROTOCOL_LINE_SIZE];
static size_t length;
static bool overflow;
static command_t command;

void stdio_text_protocol_init(void)
{
    length = 0;
    overflow = false;
}

const command_t *stdio_text_protocol_handle(void)
{
    int ch = getchar_timeout_us(0);
    if (ch == PICO_ERROR_TIMEOUT) return NULL;
    if (ch == '\r' || ch == '\n') {
        if (length == 0 && !overflow) return NULL;
        putchar('\n');
        line[length] = '\0';
        memset(&command, 0, sizeof(command));
        command.truncated = overflow;
        char *p = line;
        while (*p == ' ') ++p;
        if (*p != '\0') {
            command.name = p;
            while (*p != '\0') {
                if (*p != ' ') { ++p; continue; }
                *p++ = '\0';
                while (*p == ' ') ++p;
                if (*p == '\0') break;
                if (command.argc < STDIO_TEXT_PROTOCOL_MAX_ARGS)
                    command.argv[command.argc++] = p;
                else
                    command.truncated = true;
            }
        }
        length = 0;
        overflow = false;
        return command.name != NULL || command.truncated ? &command : NULL;
    }
    if (ch == 0x08 || ch == 0x7f) {
        if (length > 0) {
            --length;
            overflow = false;
            fputs("\b \b", stdout);
        }
    } else if (ch >= 0x20 && ch <= 0x7e) {
        if (length < sizeof(line) - 1) {
            line[length++] = (char)ch;
            putchar(ch);
        } else {
            overflow = true;
        }
    }
    return NULL;
}
