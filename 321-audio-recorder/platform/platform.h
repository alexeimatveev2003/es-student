#pragma once
#include <stdbool.h>
#include <stdint.h>
void platform_init(void);
void platform_led_set(bool on);
// Мигание по будильнику таймера; допустимый период 10..60000 мс.
bool platform_blink_start(uint32_t period_ms);
// Останавливает будильник, гасит светодиод и возвращает число переключений.
uint32_t platform_blink_stop(void);
bool platform_button_read(void);
// Включает или выключает заряд RC-цепи через GP22.
void platform_charge_set(bool on);
// Напряжение на GP26 в вольтах.
float platform_voltage_read(void);
// Температура кристалла по встроенному датчику, градусы Цельсия.
float platform_temp_read(void);
