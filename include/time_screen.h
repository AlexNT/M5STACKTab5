// Екран налаштування часу: вибір часового поясу зі списку, режим «Авто NTP», синхронізація
// по NTP за кнопкою і ручне встановлення дати й часу (записується і в RTC).
#pragma once
#include <Arduino.h>

#include "status_bar.h"

// Вхід на екран: поля ручного встановлення беруть поточний час
void TimeScreenEnter();
void DrawTimeScreen();
ScreenId TimeScreenTap(int x, int y);
