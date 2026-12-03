// Екран підключення до WiFi: пошук мереж, вибір зі списку, введення пароля екранною
// клавіатурою, підключення і збереження мережі в NVS (settings_store.h).
#pragma once
#include <Arduino.h>

#include "status_bar.h"

// Вхід на екран: показати список і одразу запустити пошук мереж
void WifiScreenEnter();
void DrawWifiScreen();
// Обробка дотику поза верхнім рядком. Повертає екран для переходу або SCR_NONE.
ScreenId WifiScreenTap(int x, int y);
