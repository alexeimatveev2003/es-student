#include "memory.h"

#include <stdio.h>
#include <stdint.h>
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
