// Підключення до WiFi. На Tab5 радіо живе в окремому ESP32-C6, з'єднаному з P4 по SDIO
// (esp_hosted); піни SDIO задає варіант плати m5stack_tab5 в Arduino-ESP32, тому звичайний
// WiFi.h працює без додаткових викликів. Живлення C6 (експандер 0x44, P0) вмикає M5.begin().
#pragma once
#include <Arduino.h>

// Підключитись до мережі, чекати не довше timeoutMs. true, якщо підключено.
bool WifiConnect(const String &ssid, const String &pass, uint32_t timeoutMs = 15000);
// Підключитись до мережі з налаштувань (Settings), якщо ще не підключено
bool WifiEnsure();
bool WifiConnected();
// Рівень сигналу поточної мережі, дБм (0, якщо не підключено)
int WifiRssi();
