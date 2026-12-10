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
