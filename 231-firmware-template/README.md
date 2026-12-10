# Шаблон прошивки

[![2.3.6 Библиотеки](https://github.com/alexeimatveev2003/es-student/actions/workflows/check-2-3-6.yml/badge.svg)](https://github.com/alexeimatveev2003/es-student/actions/workflows/check-2-3-6.yml)

Общие библиотеки находятся в `../libs`: `stdio-text-protocol`, `systime`,
`profiling`, `device`, `logging`. Константы этого прибора — в `firmware.h`.

Профилирование включено по умолчанию. Для сборки без секундомеров:

```powershell
cmake -S . -B build -DPROFILING_ENABLED=0
cmake --build build
```

Чтобы вернуть секундомеры, настройте сборку с `-DPROFILING_ENABLED=1`.
Команды `profiling` и `profiling_reset` показывают и сбрасывают статистику.
Сборка без секундомеров отвечает `profiling is disabled in this build`.


## Границы итогового шаблона

- `platform/platform.c` знает номера выводов, активный уровень кнопки и Pico SDK.
- `logic/led-task`, `logic/button-task`, `logic/pi-task` хранят состояние задач.
- `logic/api/api.c` разбирает запрос по таблице; `api-callbacks.c` содержит команды и их ответы.
- `main.c` запускает модули, связывает нажатие с действием светодиода и вызывает задачи под секундомерами.
- `logic` не получает пути заголовков SDK. Ошибочное подключение `pico/stdlib.h` в ней останавливает сборку.

Контрольные вопросы ТЗ:

1. Перенос светодиода на другой вывод: изменить `LED_PIN` в `platform/platform.c` (П5, П13).
2. Кнопка подключена к питанию: поменять подтяжку в `platform_init()` и активный уровень в `platform_button_read()` там же (П13).
3. Другое действие по нажатию: передать другую функцию в `button_task_init()` из `main.c` (П6, П7).
4. Новая команда: добавить обработчик и запись таблицы в `logic/api/api-callbacks.c` (П1, П2).
5. Новая задача: добавить модуль в `logic`, включить его исходник в CMake и добавить запуск/вызов в `main.c` (П6, П7, П12).
