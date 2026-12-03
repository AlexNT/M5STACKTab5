// Збереження налаштувань в NVS через Preferences. Опис у include/settings_store.h.

#include "settings_store.h"

#include <Preferences.h>

#include "owm_credentials.h"

StationSettings Settings;

static const char *NVS_NS = "wxstation";

void SettingsLoad() {
  Preferences p;
  p.begin(NVS_NS, true);  // лише читання; якщо простору ще немає, всі get повернуть значення за замовчуванням
  Settings.wifiSsid = p.getString("ssid", ssid);
  Settings.wifiPass = p.getString("pass", password);
  Settings.tz       = p.getString("tz", Timezone);
  Settings.tzName   = p.getString("tzname", "Київ");
  Settings.ntpAuto  = p.getBool("ntpauto", true);
  // 3 = «Хмельницька область» у довіднику регіонів API (tools/_cache/ualarm_regions.json)
  Settings.alarmRegionId = p.getUShort("alarmreg", 3);
  Settings.alarmSound    = p.getBool("alarmsnd", true);
  p.end();
  Serial.println("Налаштування: мережа '" + Settings.wifiSsid + "', пояс " + Settings.tzName +
                 " (" + Settings.tz + "), NTP " + (Settings.ntpAuto ? "авто" : "вимкнено"));
}

void SettingsSaveWifi(const String &newSsid, const String &newPass) {
  Settings.wifiSsid = newSsid;
  Settings.wifiPass = newPass;
  Preferences p;
  p.begin(NVS_NS, false);
  p.putString("ssid", newSsid);
  p.putString("pass", newPass);
  p.end();
}

void SettingsSaveTime() {
  Preferences p;
  p.begin(NVS_NS, false);
  p.putString("tz", Settings.tz);
  p.putString("tzname", Settings.tzName);
  p.putBool("ntpauto", Settings.ntpAuto);
  p.end();
}

void SettingsSaveAlarm() {
  Preferences p;
  p.begin(NVS_NS, false);
  p.putUShort("alarmreg", Settings.alarmRegionId);
  p.putBool("alarmsnd", Settings.alarmSound);
  p.end();
}