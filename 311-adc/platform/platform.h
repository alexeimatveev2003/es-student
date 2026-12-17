#pragma once
#include <stdbool.h>
void platform_init(void);
void platform_led_set(bool on);
bool platform_button_read(void);
// Включает или выключает заряд RC-цепи через GP22.
void platform_charge_set(bool on);
// Напряжение на GP26 в вольтах.
float platform_voltage_read(void);
// Температура кристалла по встроенному датчику, градусы Цельсия.
float platform_temp_read(void);
