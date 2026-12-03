// Системний час: годинник RX8130CE (через M5.Rtc), NTP і ручне встановлення.
//
// RTC тримає час в UTC (так його читає M5.Rtc.setSystemTimeFromRtc), а часовий пояс
// застосовується лише при перетворенні в місцевий час (змінна оточення TZ).
// RTC живиться від іоністора, тому переживає вимкнення Tab5 на деякий час.
#pragma once
#include <Arduino.h>
#include <time.h>

// Рядки для верхнього рядка екрана, оновлює UpdateLocalTime()
extern String Date_str, Time_str;
extern int CurrentHour, CurrentMin, CurrentSec;

// Застосовує часовий пояс з налаштувань і бере час з RTC (до появи мережі)
void TimeInit();
// Застосувати новий часовий пояс (POSIX TZ) без запису в NVS
void TimeApplyTz(const String &tz);
// Синхронізація по NTP (потрібен WiFi). Записує результат у RTC. true при успіху.
bool TimeNtpSync(uint32_t timeoutMs = 15000);
// Встановлює місцевий час вручну (поля tm у місцевому поясі), записує в RTC
void TimeSetManual(const struct tm &local);
// true, якщо годинник виставлений (рік не раніше 2024)
bool TimeValid();
// Періодична перевірка: раз на NtpSyncHours при ввімкненому «Авто NTP»
void TimeTick();
// Оновлює Date_str, Time_str і Current*; false, якщо час ще невідомий
bool UpdateLocalTime();
// Коли востаннє вдалась синхронізація NTP (time_t, 0 = ще не було)
time_t TimeLastNtpSync();
