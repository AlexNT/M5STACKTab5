// Налаштування, які користувач змінює на екрані і які мають пережити перезавантаження:
// мережа WiFi, часовий пояс, режим синхронізації часу. Зберігаються в NVS (Preferences,
// простір імен "wxstation"). Поки в NVS нічого немає, беруться значення з owm_credentials.h.
#pragma once
#include <Arduino.h>

struct StationSettings {
  String wifiSsid;
  String wifiPass;
  String tz;          // POSIX-рядок часового поясу, наприклад "EET-2EEST,M3.5.0/3,M10.5.0/4"
  String tzName;      // назва для екрана, наприклад "Київ"
  bool   ntpAuto;     // синхронізувати час по NTP при старті і раз на NtpSyncHours
  uint16_t alarmRegionId;  // id регіону API ukrainealarm, за яким стежить сирена (0 = не вибрано)
  bool   alarmSound;  // звукове сповіщення про тривогу у вибраному регіоні
};

extern StationSettings Settings;

// Читає налаштування з NVS (або значення за замовчуванням)
void SettingsLoad();
// Записує мережу WiFi
void SettingsSaveWifi(const String &ssid, const String &pass);
// Записує часовий пояс і режим NTP
void SettingsSaveTime();
// Записує вибраний регіон тривог і режим звуку
void SettingsSaveAlarm();
