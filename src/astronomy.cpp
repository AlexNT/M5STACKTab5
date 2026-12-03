// Розрахунок фази Місяця. Формули без змін з оригіналу (David Bird, 2021).

#include "astronomy.h"

#include "lang_ua.h"

int JulianDate(int d, int m, int y) {
  int mm, yy, k1, k2, k3, j;
  yy = y - (int)((12 - m) / 10);
  mm = m + 9;
  if (mm >= 12) mm = mm - 12;
  k1 = (int)(365.25 * (yy + 4712));
  k2 = (int)(30.6001 * mm + 0.5);
  k3 = (int)((int)((yy / 100) + 49) * 0.75) - 38;
  j = k1 + k2 + d + 59 + 1;    // юліанська дата для юліанського календаря
  if (j > 2299160) j = j - k3;  // поправка для григоріанського (після 15.10.1582)
  return j;
}

double NormalizedMoonPhase(int d, int m, int y) {
  int j = JulianDate(d, m, y);
  // 29.53059 доби: синодичний місяць; 4.867 зсуває відлік до відомого молодика
  double Phase = (j + 4.867) / 29.53059;
  return Phase - (int)Phase;
}

String MoonPhase(int d, int m, int y, const String &hemisphere) {
  int c, e, b;
  double jd;
  if (m < 3) {
    y--;
    m += 12;
  }
  ++m;
  c = 365.25 * y;
  e = 30.6 * m;
  jd = c + e + d - 694039.09;  // діб від опорної дати
  jd /= 29.53059;              // в синодичних місяцях
  b = jd;
  jd -= b;                     // лишається дробова частина, тобто фаза
  b = jd * 8 + 0.5;            // 0..8 з округленням
  b = b & 7;                   // 8 і 0 одна фаза
  if (hemisphere == "south") b = 7 - b;
  switch (b) {
    case 0: return TXT_MOON_NEW;
    case 1: return TXT_MOON_WAXING_CRESCENT;
    case 2: return TXT_MOON_FIRST_QUARTER;
    case 3: return TXT_MOON_WAXING_GIBBOUS;
    case 4: return TXT_MOON_FULL;
    case 5: return TXT_MOON_WANING_GIBBOUS;
    case 6: return TXT_MOON_THIRD_QUARTER;
    case 7: return TXT_MOON_WANING_CRESCENT;
  }
  return "";
}
