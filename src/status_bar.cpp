// Верхній рядок екрана. Опис у include/status_bar.h.
//
// Розмітка по x (екран 1280): назва 16..280, кнопки 290..704, дата і час до 1040,
// WiFi 1052..1094, батарея 1106..1272.

#include "status_bar.h"

#include "lang_ua.h"
#include "net_wifi.h"
#include "owm_credentials.h"
#include "time_service.h"

// Ширини під підписи 24 px: «Тривоги» 111 px, «WiFi» 58, «Час» 49, «Deye» ~70; кнопки закінчуються
// на x 704, а дата праворуч починається з ~709 (216 px до часу, що закінчується на 1040)
static const UiButton BTN_MODE = {290, 10, 130, 44};  // Тривоги / Погода
static const UiButton BTN_WIFI = {428, 10, 90, 44};
static const UiButton BTN_TIME = {526, 10, 80, 44};
static const UiButton BTN_DEYE = {614, 10, 90, 44};

// Стовпчики сили сигналу: 5 рівнів по 20 дБм, як в оригіналі
static void DrawRSSI(int x, int y, int rssi, bool connected) {
  int bars = 0;
  if (connected) {
    if (rssi > -100) bars = 1;
    if (rssi > -80)  bars = 2;
    if (rssi > -60)  bars = 3;
    if (rssi > -40)  bars = 4;
    if (rssi > -20)  bars = 5;
  }
  for (int i = 0; i < 5; i++) {
    int h = 6 + i * 6;
    uint16_t c = i < bars ? Col::Good : Col::NoData;
    Gfx.fillRect(x + i * 8, y + 36 - h, 6, h, c);
  }
  if (!connected) Gfx.drawWideLine(x, y + 6, x + 38, y + 36, 1.5f, Col::Alert);
}

// Батарея Tab5: NP-F550 2S. M5.Power.getBatteryVoltage() повертає напругу всього пакета
// в мВ (шина INA226 0x41). Відсоток лінійно між BatteryMinVoltage_V і BatteryMaxVoltage_V.
static uint8_t BatteryPercent(float v) {
  float pct = (v - BatteryMinVoltage_V) / (BatteryMaxVoltage_V - BatteryMinVoltage_V) * 100.0f;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return (uint8_t)(pct + 0.5f);
}

static void DrawBattery(int x, int y) {
  float v = M5.Power.getBatteryVoltage() / 1000.0f;
  if (v < 1.0f) {  // батареї немає (C145 без акумулятора) або INA226 не відповів
    SetFont(F18);
    DrawText(x + 83, y + 20, "USB", CENTER, Col::TextDim);
    return;
  }
  uint8_t pct = BatteryPercent(v);
  bool charging = M5.Power.isCharging() == m5::Power_Class::is_charging;
  uint16_t c = pct > 40 ? Col::Good : pct > 15 ? Col::Partial : Col::Alert;
  Gfx.drawRoundRect(x, y + 4, 46, 22, 4, Col::Text);
  Gfx.fillRect(x + 46, y + 10, 4, 10, Col::Text);
  Gfx.fillRect(x + 3, y + 7, 40 * pct / 100, 16, c);
  if (charging) {  // блискавка поверх батареї
    Gfx.fillTriangle(x + 25, y + 6, x + 16, y + 16, x + 24, y + 16, Col::Bolt);
    Gfx.fillTriangle(x + 22, y + 14, x + 30, y + 14, x + 21, y + 24, Col::Bolt);
  }
  SetFont(F18);
  DrawText(x + 56, y + 5, String(pct) + "%", LEFT, Col::Text);
  int vw = DrawText(x, y + 32, String(v, 2) + TXT_UNIT_V, LEFT, Col::TextDim);

  // Струм АКБ в амперах з точністю 0,01 А. M5Unified 0.2.29 для Tab5 повертає мА як
  // -1000 * струм шунта INA226 (R39 = 5 мОм) зі знаком «+ заряд, - розряд» (коментар у
  // Power_Class.inl); саме такий знак і просив користувач, тому без інверсії. Чи справді
  // шунт дає такий знак, перевірити на пристрої: під час заряду через USB-C має бути плюс.
  float amps = M5.Power.getBatteryCurrent() / 1000.0f;
  if (fabsf(amps) < 0.005f) amps = 0;  // інакше -3 мА показалось би як «-0.00А»
  String cur = (amps > 0.004f ? "+" : "") + String(amps, 2) + TXT_UNIT_A;  // String(-0.62,2) уже має мінус
  DrawText(x + vw + 8, y + 32, cur, LEFT, amps < -0.004f ? Col::Partial : Col::Good);
}

void DrawStatusBar(const String &title, ScreenId current) {
  Gfx.fillRect(0, 0, SCREEN_W, STATUS_BAR_H, Col::TopBar);
  Gfx.drawFastHLine(0, STATUS_BAR_H - 1, SCREEN_W, Col::PanelEdge);

  // До кнопок 270 px: довгі заголовки («Підключення WiFi», 339 px у 32 px) йдуть меншим шрифтом
  SetFont(F32);
  if (TextWidth(title) > 270) {
    SetFont(F24);
    DrawText(16, 19, title, LEFT, Col::Text);
  } else {
    DrawText(16, 13, title, LEFT, Col::Text);
  }

  DrawButton(BTN_MODE, current == SCR_ALERTS ? TXT_SWITCH_TO_WEATHER : TXT_SWITCH_TO_ALERTS, current == SCR_ALERTS);
  DrawButton(BTN_WIFI, TXT_WIFI, current == SCR_WIFI);
  DrawButton(BTN_TIME, TXT_TIME_BUTTON, current == SCR_TIME);
  DrawButton(BTN_DEYE, TXT_DEYE_BUTTON, current == SCR_DEYE);

  UpdateLocalTime();
  SetFont(F32);
  int tw = DrawText(1040, 13, Time_str, RIGHT, Col::Text);
  SetFont(F24);
  DrawText(1040 - tw - 14, 19, Date_str, RIGHT, Col::TextDim);

  DrawRSSI(1052, 12, WifiRssi(), WifiConnected());
  DrawBattery(1106, 8);
}

ScreenId StatusBarHit(int x, int y, ScreenId current) {
  if (BTN_MODE.Hit(x, y)) return current == SCR_ALERTS ? SCR_WEATHER : SCR_ALERTS;
  if (BTN_WIFI.Hit(x, y)) return current == SCR_WIFI ? SCR_WEATHER : SCR_WIFI;
  if (BTN_TIME.Hit(x, y)) return current == SCR_TIME ? SCR_WEATHER : SCR_TIME;
  if (BTN_DEYE.Hit(x, y)) return current == SCR_DEYE ? SCR_WEATHER : SCR_DEYE;
  return SCR_NONE;
}
