// Головна логіка: запуск і цикл. Опис у include/app.h.
//
// Відмінність від e-paper версії: там станція прокидалась раз на SleepDuration хвилин,
// малювала екран і засинала. Екран Tab5 світиться лише поки пристрій працює, тому тут
// немає глибокого сну: цикл крутиться постійно, погода оновлюється за таймером, годинник
// у верхньому рядку перемальовується щохвилини, дотики обробляються будь-коли.

#include "app.h"

#include <M5Unified.h>

#include "alarm_api.h"
#include "alarm_sound.h"
#include "alarm_watch.h"
#include "alerts_screen.h"
#include "deye_modbus.h"
#include "deye_screen.h"
#include "gfx.h"
#include "lang_ua.h"
#include "net_wifi.h"
#include "owm_credentials.h"
#include "region_screen.h"
#include "settings_store.h"
#include "status_bar.h"
#include "time_screen.h"
#include "time_service.h"
#include "weather_data.h"
#include "weather_screen.h"
#include "wifi_screen.h"

static ScreenId screen = SCR_WEATHER;
static bool needRedraw = true;
static int lastDrawnMinute = -1;
static uint32_t lastWeatherTryMs = 0;
static int lastWeatherSlot = -1;     // номер періоду SleepDuration, в якому вже оновлювали
static uint32_t lastTouchMs = 0;     // для автоповернення з екрана тривог
static bool myAlarmWasRed = false;   // для виявлення початку і кінця тривоги у своєму регіоні

// Повідомлення по центру порожнього екрана під час запуску
static void Splash(const String &line1, const String &line2 = "") {
  Gfx.fillScreen(Col::Bg);
  SetFont(F48);
  DrawText(SCREEN_W / 2, 260, TXT_APP_NAME, CENTER, Col::Accent);
  SetFont(F32);
  DrawText(SCREEN_W / 2, 350, line1, CENTER, Col::Text);
  SetFont(F24);
  DrawText(SCREEN_W / 2, 400, line2, CENTER, Col::TextDim);
  GfxPush();
}

static void EnterScreen(ScreenId s) {
  screen = s;
  lastTouchMs = millis();
  switch (s) {
    case SCR_ALERTS: AlertsEnter(); break;
    case SCR_REGION: RegionScreenEnter(); break;
    case SCR_WIFI:   WifiScreenEnter(); break;
    case SCR_TIME:   TimeScreenEnter(); break;
    default: break;
  }
  needRedraw = true;
}

static void DrawCurrent() {
  switch (screen) {
    case SCR_ALERTS: DrawAlertsScreen(); break;
    case SCR_REGION: DrawRegionScreen(); break;
    case SCR_DEYE:   DrawDeyeScreen(); break;
    case SCR_WIFI:   DrawWifiScreen(); break;
    case SCR_TIME:   DrawTimeScreen(); break;
    default:         DrawWeatherScreen(); break;
  }
  GfxPush();
}

static void RefreshWeather() {
  lastWeatherTryMs = millis();
  if (!WifiConnected()) return;
  if (FetchWeather() && screen == SCR_WEATHER) needRedraw = true;
}

// Оновлення погоди на кожній межі SleepDuration хвилин (як прокидання e-paper версії:
// 10:00, 10:01... при значенні 1). Поки даних немає взагалі, спроба раз на хвилину.
static void WeatherTimer() {
  long period = SleepDuration > 0 ? SleepDuration : 1;
  if (TimeValid()) {
    time_t now = time(nullptr);
    int slot = (int)((now / 60) / period);
    if (slot != lastWeatherSlot) {
      lastWeatherSlot = slot;
      RefreshWeather();
      return;
    }
  } else if (millis() - lastWeatherTryMs > (uint32_t)period * 60000UL) {
    RefreshWeather();  // годинник ще не виставлений: просто за інтервалом
    return;
  }
  if (!WeatherValid && millis() - lastWeatherTryMs > 60000UL) RefreshWeather();
}

// Результат опитування API тривог (на екрані WiFi опитування на паузі: там пошук мереж).
// Початок тривоги у своєму регіоні: сирена (якщо звук увімкнено) і перехід на екран тривог;
// кінець: сигнал відбою. INFO не вважається тривогою (alarm_watch.cpp).
static void AlarmTimer() {
  // Запити йдуть в окремій задачі (alarm_api.cpp); на екрані WiFi вона стоїть на паузі
  AlarmApiPause(screen == SCR_WIFI);
  if (!AlarmApiTick()) return;
  if (screen == SCR_ALERTS) needRedraw = true;
  MyAlarmState s = GetMyAlarm();
  if (s.red && !myAlarmWasRed) {
    Serial.println("Тривоги: тривога у своєму регіоні " + MyRegionName());
    if (Settings.alarmSound) AlarmSoundStart(SND_SIREN);
    if (screen != SCR_ALERTS) EnterScreen(SCR_ALERTS);
  } else if (!s.red && myAlarmWasRed) {
    Serial.println("Тривоги: відбій у своєму регіоні");
    if (Settings.alarmSound) AlarmSoundStart(SND_ALL_CLEAR);
    needRedraw = true;
  }
  myAlarmWasRed = s.red;
}

static void HandleTap(int x, int y) {
  lastTouchMs = millis();
  Serial.printf("Дотик: x=%d y=%d\n", x, y);
  ScreenId next = SCR_NONE;
  if (y < STATUS_BAR_H) {
    next = StatusBarHit(x, y, screen);
  } else {
    switch (screen) {
      case SCR_WIFI: next = WifiScreenTap(x, y); break;
      case SCR_TIME: next = TimeScreenTap(x, y); break;
      case SCR_ALERTS: next = AlertsTap(x, y); break;
      case SCR_REGION: next = RegionScreenTap(x, y); break;
      case SCR_WEATHER:
        // Дотик будь-де на екрані погоди: позачергове оновлення, як на e-paper
        Serial.println("Дотик: оновлення погоди");
        RefreshWeather();
        break;
      default: break;
    }
  }
  if (next != SCR_NONE && next != screen) {
    EnterScreen(next);
    // Після підключення з екрана WiFi даних погоди ще може не бути: взяти одразу
    if (next == SCR_WEATHER && !WeatherValid) RefreshWeather();
  }
  needRedraw = true;
}

void AppSetup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  // USB CDC стає готовим лише коли ПК відкриє порт: чекати не більше 2 с
  for (uint32_t t = millis(); !Serial && millis() - t < 2000;) delay(10);
  Serial.println("\nМетеостанція Tab5: старт");

  if (!GfxInit()) {
    // Без кадрового буфера малювати нікуди; лишається лише лог
    while (true) delay(1000);
  }
  // Якщо попередній запуск закінчився збоєм, показати причину на екрані (Serial міг бути не підключений)
  esp_reset_reason_t rr = esp_reset_reason();
  const char *why = rr == ESP_RST_PANIC ? "PANIC" : rr == ESP_RST_TASK_WDT ? "TASK_WDT" : rr == ESP_RST_INT_WDT ? "INT_WDT"
                  : rr == ESP_RST_WDT ? "WDT" : rr == ESP_RST_BROWNOUT ? "BROWNOUT" : nullptr;
  Serial.printf("Причина перезапуску: %d %s\n", (int)rr, why ? why : "");
  extern size_t TcmReservedBytes();  // src/tcm_guard.cpp
  Serial.printf("TCM зарезервовано: %u байт\n", (unsigned)TcmReservedBytes());
  Splash(TXT_STARTING, why ? TXT_LAST_CRASH + " " + why : "");
  SettingsLoad();
  TimeInit();
  Serial.println("Старт: індекс регіонів тривог");
  AlarmApiInit();
  AlarmSoundInit();
  DeyeInit();

  Splash(TXT_WIFI_CONNECTING + " " + Settings.wifiSsid + "...");
  if (!WifiConnect(Settings.wifiSsid, Settings.wifiPass, 15000)) {
    // Немає мережі: одразу екран вибору WiFi
    EnterScreen(SCR_WIFI);
    DrawCurrent();
    needRedraw = false;
    return;
  }
  if (Settings.ntpAuto) {
    Splash(TXT_NTP_SYNCING);
    TimeNtpSync(15000);
  }
  Splash(TXT_WEATHER_LOADING);
  RefreshWeather();
  if (TimeValid()) lastWeatherSlot = (int)((time(nullptr) / 60) / (SleepDuration > 0 ? SleepDuration : 1));
  EnterScreen(SCR_WEATHER);
}

void AppLoop() {
  M5.update();

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) HandleTap(t.x, t.y);

  // Пошук і підключення на екрані WiFi керуються вручну, тут не втручатись
  if (screen != SCR_WIFI) {
    WifiEnsure();
    TimeTick();
    WeatherTimer();
  }

  AlarmTimer();
  AlarmSoundTick();
  // Новий знімок інвертора (раз на 5 с) перемальовує лише свій екран
  if (DeyeTick() && screen == SCR_DEYE) needRedraw = true;

  if (screen == SCR_ALERTS) {
    // Поки у своєму регіоні тривога, екран тривог сам не закривається
    if (!myAlarmWasRed && AlertsMaxAwakeMin > 0 && millis() - lastTouchMs > (uint32_t)AlertsMaxAwakeMin * 60000UL) {
      Serial.println("Тривоги: час вийшов, повернення на погоду");
      EnterScreen(SCR_WEATHER);
    }
  }

  // Годинник у верхньому рядку показує хвилини, тому перемальовка раз на хвилину
  if (UpdateLocalTime() && CurrentMin != lastDrawnMinute) needRedraw = true;
  // Струм і заряд АКБ у верхньому рядку міняються швидше за хвилину: перемальовка раз на 5 с
  // (повний кадр 1280x720 з PSRAM, кілька десятків мс; швидкість на пристрої не міряна)
  static uint32_t lastBatteryDrawMs = 0;
  if (millis() - lastBatteryDrawMs >= 5000) {
    lastBatteryDrawMs = millis();
    needRedraw = true;
  }

  if (needRedraw) {
    needRedraw = false;
    lastDrawnMinute = CurrentMin;
    DrawCurrent();
  }
  delay(20);
}
