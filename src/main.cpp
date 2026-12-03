// Метеостанція OpenWeatherMap і карта тривог для M5Stack Tab5 (ESP32-P4, екран 1280x720).
// Перенесено з D:\Projects_Arduino\LilyGo-EPD47; ідея й розрахунки © David Bird 2021.
// Точка входу лише запускає застосунок, уся логіка в src/app.cpp та модулях (див. CLAUDE.md).

#include <Arduino.h>

#include "app.h"

// Стек loop() лишається стандартним (8 КБ). SET_LOOP_TASK_STACK_SIZE(32 КБ) тут не можна:
// у збірці Arduino для P4 стеки задач можуть виділятись у PSRAM (FREERTOS_TASK_CREATE_ALLOW_EXT_MEM),
// а setup() пише в NVS, і запис у флеш з таким стеком падає з assert у cache_utils.c
// (esp_task_stack_is_sane_cache_disabled), перевірено на пристрої 03.12.2026.
// Запити до ukrainealarm (TLS + JSON) ідуть в окремій задачі, див. src/alarm_api.cpp.

void setup() {
  AppSetup();
}

void loop() {
  AppLoop();
}
