// Фаза Місяця (наближений розрахунок з оригіналу David Bird).
#pragma once
#include <Arduino.h>

// Юліанська дата на полудень UT для дати григоріанського календаря
int JulianDate(int d, int m, int y);
// Фаза 0..1: 0 і 1 = молодик, 0.5 = повня
double NormalizedMoonPhase(int d, int m, int y);
// Назва фази (8 фаз) з lang_ua.h; для південної півкулі фаза дзеркальна
String MoonPhase(int d, int m, int y, const String &hemisphere);
