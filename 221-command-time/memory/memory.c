#include "memory.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "command.h"
#include "device.h"
#include "led.h"
#include "hardware/regs/addressmap.h"
#include "pico/stdlib.h"

// Linker symbols are address labels, not variables to read.
extern char __flash_binary_start;
extern char __flash_binary_end;
extern char __boot2_start__;
extern char __boot2_end__;
extern char __etext;
extern char __data_start__;
extern char __data_end__;
extern char __bss_start__;
extern char __bss_end__;
extern char __HeapLimit;
extern char __StackBottom;
extern char __StackTop;

static void row(const char *name, uintptr_t start, uintptr_t end)
{
    printf("%-10s 0x%08x 0x%08x %8u\n",
           name, (unsigned)start, (unsigned)end, (unsigned)(end - start));
}

void mem_info(void)
{
    const uintptr_t flash_start = XIP_BASE;
    const uintptr_t flash_end = flash_start + PICO_FLASH_SIZE_BYTES;
    const uintptr_t image_start = (uintptr_t)&__flash_binary_start;
    const uintptr_t image_end = (uintptr_t)&__flash_binary_end;
    const uintptr_t boot_start = (uintptr_t)&__boot2_start__;
    const uintptr_t boot_end = (uintptr_t)&__boot2_end__;
    const uintptr_t data_load = (uintptr_t)&__etext;
    const uintptr_t data_start = (uintptr_t)&__data_start__;
    const uintptr_t data_end = (uintptr_t)&__data_end__;
    const uintptr_t bss_start = (uintptr_t)&__bss_start__;
    const uintptr_t bss_end = (uintptr_t)&__bss_end__;
    const uintptr_t heap_end = (uintptr_t)&__HeapLimit;
    const uintptr_t stack_start = (uintptr_t)&__StackBottom;
    const uintptr_t stack_end = (uintptr_t)&__StackTop;
    const uintptr_t data_size = data_end - data_start;
    const uintptr_t boot_size = boot_end - boot_start;
    const uintptr_t text_size = data_load - boot_end;
    const uintptr_t bss_size = bss_end - bss_start;

    puts("area       start      end        size");
    row("flash", flash_start, flash_end);
    row("sram", SRAM_BASE, SRAM_END);
    // RP2040 datasheet, section 2.6.1: on-chip Boot ROM is 16 KiB.
    row("rom", ROM_BASE, ROM_BASE + 16u * 1024u);
    row("image", image_start, image_end);
    row("free", image_end, flash_end);
    row("boot2", boot_start, boot_end);
    // This range includes code, constants, metadata and alignment before .data.
    row("text", boot_end, data_load);
    row("data flash", data_load, data_load + data_size);
    row("data ram", data_start, data_end);
    row("bss", bss_start, bss_end);
    row("heap", bss_end, heap_end);
    row("stack", stack_start, stack_end);

    puts("\ntotal");
    printf("  flash image %8u = boot2 %u + text %u + data %u\n",
           (unsigned)(image_end - image_start), (unsigned)boot_size,
           (unsigned)text_size, (unsigned)data_size);
    printf("  flash free  %8u of %u\n",
           (unsigned)(flash_end - image_end), (unsigned)PICO_FLASH_SIZE_BYTES);
    printf("  ram used    %8u = data %u + bss %u\n",
           (unsigned)(data_size + bss_size), (unsigned)data_size, (unsigned)bss_size);
    // Reserved ranges, not a measurement of current allocator/stack usage.
    printf("  ram free    %8u for heap and %u for stack\n",
           (unsigned)(heap_end - bss_end), (unsigned)(stack_end - stack_start));
}


void boot_info(void)
{
    // RP2040 flash image: 256-byte boot2, followed by the vector table.
    const uint32_t *vectors = (const uint32_t *)0x10000100;
    uint32_t stack_top = vectors[0];
    uint32_t reset_handler = vectors[1];
    // Read-only access to the live SIO input register.
    const volatile uint32_t *gpio_in = (const volatile uint32_t *)0xd0000004;
    uint32_t level = (*gpio_in >> led_pin()) & 1u;

    printf("vector table   0x%08x\n", (unsigned)(uintptr_t)vectors);
    printf("  stack top    0x%08x\n", (unsigned)stack_top);
    printf("  reset        0x%08x\n", (unsigned)reset_handler);
    printf("  reset (even) 0x%08x\n", (unsigned)(reset_handler & ~1u));
    printf("gpio in        0x%08x\n", (unsigned)(uintptr_t)gpio_in);
    printf("  led bit      %u\n", (unsigned)level);
    printf("  gpio_get     %u\n", (unsigned)gpio_get(led_pin()));
}

int main(void);
uint32_t data_variable = 100;
uint32_t bss_variable;

void fw_info(void)
{
    data_variable++;
    bss_variable++;
    // Function pointers carry Thumb bit 0; memory reads need aligned addresses.
    const uint16_t *main_code = (const uint16_t *)((uintptr_t)main & ~1u);
    const uint16_t *fw_code = (const uint16_t *)((uintptr_t)fw_info & ~1u);
    uint32_t stack_variable = 1946;
    uint32_t *heap_variable = malloc(sizeof(uint32_t));
    if (heap_variable != NULL)
    {
        *heap_variable = 1951;
    }

    puts("object          address     value");
    printf("%-15s 0x%08x  0x%04x\n", "main",
           (unsigned)(uintptr_t)main, (unsigned)*main_code);
    printf("%-15s 0x%08x  0x%04x\n", "fw_info",
           (unsigned)(uintptr_t)fw_info, (unsigned)*fw_code);
    printf("%-15s 0x%08x\n", "commands", (unsigned)(uintptr_t)commands);
    for (uint i = 0; i < command_count; i++)
    {
        printf("- %-13s 0x%08x\n", commands[i].name,
               (unsigned)(uintptr_t)commands[i].handler);
    }
    printf("%-15s 0x%08x  %s\n", "DEVICE_NAME",
           (unsigned)(uintptr_t)DEVICE_NAME, DEVICE_NAME);
    printf("%-15s 0x%08x  %s\n", "FIRMWARE_VERSION",
           (unsigned)(uintptr_t)FIRMWARE_VERSION, FIRMWARE_VERSION);
    printf("%-15s 0x%08x  %s\n", "DEVICE_PROJECT",
           (unsigned)(uintptr_t)DEVICE_PROJECT, DEVICE_PROJECT);
    printf("%-15s 0x%08x  %s\n", "DEVICE_BOARD",
           (unsigned)(uintptr_t)DEVICE_BOARD, DEVICE_BOARD);
    printf("%-15s 0x%08x  %s\n", "DEVICE_REPO",
           (unsigned)(uintptr_t)DEVICE_REPO, DEVICE_REPO);
    printf("%-15s 0x%08x  %u\n", "data_variable",
           (unsigned)(uintptr_t)&data_variable, (unsigned)data_variable);
    printf("%-15s 0x%08x  %u\n", "bss_variable",
           (unsigned)(uintptr_t)&bss_variable, (unsigned)bss_variable);
    printf("%-15s 0x%08x  %u\n", "stack_variable",
           (unsigned)(uintptr_t)&stack_variable, (unsigned)stack_variable);
    if (heap_variable != NULL)
    {
        // Print the allocated block address, not the address of this pointer.
        printf("%-15s 0x%08x  %u\n", "heap_variable",
               (unsigned)(uintptr_t)heap_variable, (unsigned)*heap_variable);
        free(heap_variable);
    }
    else
    {
        puts("heap_variable   0x00000000  allocation failed");
    }
}
