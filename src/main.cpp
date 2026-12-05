// Метеостанція OpenWeatherMap і карта тривог для M5Stack Tab5 (ESP32-P4, екран 1280x720).
// Перенесено з D:\Projects_Arduino\LilyGo-EPD47; ідея й розрахунки © David Bird 2021.
// Точка входу лише запускає застосунок, уся логіка в src/app.cpp та модулях (див. CLAUDE.md).

#include <Arduino.h>

#include "app.h"

// Стек loop() стандартний (8 КБ). Збій «esp_task_stack_is_sane_cache_disabled» на старті
// спричиняв стек main_task у пам'яті TCM; захист у src/tcm_guard.cpp.
// Запити до ukrainealarm і Deye ідуть в окремих задачах (alarm_api.cpp, deye_modbus.cpp).

void setup() {
  AppSetup();
}

void loop() {
  AppLoop();
}
