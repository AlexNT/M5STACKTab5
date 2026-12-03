// Підключення до WiFi. Опис у include/net_wifi.h.
//
// На відміну від версії для e-paper, WiFi тут не вимикається між оновленнями: екран
// працює постійно, а карта тривог опитує сервер кожні 12 с.

#include "net_wifi.h"

#include <WiFi.h>

#include "settings_store.h"

static uint32_t lastAttemptMs = 0;

bool WifiConnect(const String &ssid, const String &pass, uint32_t timeoutMs) {
  if (ssid.length() == 0) return false;
  Serial.println("WiFi: підключення до '" + ssid + "'");
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) delay(100);
  lastAttemptMs = millis();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi: підключено, IP " + WiFi.localIP().toString() + ", " + String(WiFi.RSSI()) + " дБм");
    return true;
  }
  Serial.printf("WiFi: не вдалось підключитись (статус %d)\n", WiFi.status());
  return false;
}

bool WifiEnsure() {
  if (WiFi.status() == WL_CONNECTED) return true;
  // Не частіше разу на 30 с: кожна спроба блокує інтерфейс до таймауту
  if (lastAttemptMs != 0 && millis() - lastAttemptMs < 30000) return false;
  return WifiConnect(Settings.wifiSsid, Settings.wifiPass, 10000);
}

bool WifiConnected() {
  return WiFi.status() == WL_CONNECTED;
}

int WifiRssi() {
  return WifiConnected() ? WiFi.RSSI() : 0;
}
