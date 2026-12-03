// Екран налаштування часу. Опис у include/time_screen.h.
//
// Ліва половина (x 20..620): 12 часових поясів, кнопки 2 x 6.
// Права половина (x 650..1260): поточний час, NTP, ручне встановлення (5 полів з кнопками + і -).

#include "time_screen.h"

#include "gfx.h"
#include "lang_ua.h"
#include "net_wifi.h"
#include "settings_store.h"
#include "time_service.h"

struct TzPreset {
  const char *name;
  const char *offset;  // підпис для людини
  const char *posix;   // рядок TZ: зсув вказується навпаки (EET-2 = UTC+2), далі правила літнього часу
};

// Правила літнього часу: Mм.т.д = останній (5) тиждень місяця м, день тижня д (0 = неділя), /год
static const TzPreset TZ_PRESETS[] = {
    {"Київ",            "UTC+2, літом +3", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Київ без літнього", "UTC+2 завжди",  "<+02>-2"},
    {"Варшава, Берлін", "UTC+1, літом +2", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Лондон",          "UTC+0, літом +1", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Лісабон",         "UTC+0, літом +1", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"UTC",             "UTC+0",           "UTC0"},
    {"Стамбул",         "UTC+3",           "<+03>-3"},
    {"Дубай",           "UTC+4",           "<+04>-4"},
    {"Токіо",           "UTC+9",           "JST-9"},
    {"Нью-Йорк",        "UTC-5, літом -4", "EST5EDT,M3.2.0,M11.1.0"},
    {"Чикаго",          "UTC-6, літом -5", "CST6CDT,M3.2.0,M11.1.0"},
    {"Лос-Анджелес",    "UTC-8, літом -7", "PST8PDT,M3.2.0,M11.1.0"},
};
static constexpr int TZ_COUNT = sizeof(TZ_PRESETS) / sizeof(TZ_PRESETS[0]);

static UiButton TzButton(int i) {
  return {(int16_t)(20 + (i % 2) * 300), (int16_t)(124 + (i / 2) * 96), 290, 86};
}

static const UiButton BTN_NTP_AUTO = {650, 290, 290, 56};
static const UiButton BTN_NTP_SYNC = {960, 290, 300, 56};
static const UiButton BTN_APPLY    = {650, 640, 330, 64};

// Поля ручного встановлення: день, місяць, рік, година, хвилина
static int fieldVal[5];
static const int FIELD_X0 = 650, FIELD_STEP = 124, FIELD_W = 112;
static String message;

static UiButton PlusBtn(int f)  { return {(int16_t)(FIELD_X0 + f * FIELD_STEP), 418, FIELD_W, 50}; }
static UiButton MinusBtn(int f) { return {(int16_t)(FIELD_X0 + f * FIELD_STEP), 530, FIELD_W, 50}; }

void TimeScreenEnter() {
  message = "";
  time_t now = time(nullptr);
  struct tm lt;
  localtime_r(&now, &lt);
  if (!TimeValid()) {  // годинник не виставлений: почати з 01.01.2026 12:00
    lt = {};
    lt.tm_mday = 1;
    lt.tm_year = 126;
    lt.tm_hour = 12;
  }
  fieldVal[0] = lt.tm_mday;
  fieldVal[1] = lt.tm_mon + 1;
  fieldVal[2] = lt.tm_year + 1900;
  fieldVal[3] = lt.tm_hour;
  fieldVal[4] = lt.tm_min;
}

static int DaysInMonth(int m, int y) {
  static const int d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return (m == 2 && leap) ? 29 : d[m - 1];
}

// Змінює поле на delta з прокруткою по колу в межах допустимих значень
static void Step(int f, int delta) {
  int lo[5] = {1, 1, 2024, 0, 0};
  int hi[5] = {DaysInMonth(fieldVal[1], fieldVal[2]), 12, 2099, 23, 59};
  int v = fieldVal[f] + delta;
  if (v > hi[f]) v = lo[f];
  if (v < lo[f]) v = hi[f];
  fieldVal[f] = v;
  // Після зміни місяця чи року день міг стати неіснуючим (31 лютого)
  int dim = DaysInMonth(fieldVal[1], fieldVal[2]);
  if (fieldVal[0] > dim) fieldVal[0] = dim;
}

void DrawTimeScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(TXT_TIME_TITLE, SCR_TIME);

  SetFont(F32);
  DrawText(20, 80, TXT_TIMEZONE, LEFT, Col::Text);
  for (int i = 0; i < TZ_COUNT; i++) {
    UiButton b = TzButton(i);
    bool sel = Settings.tz == TZ_PRESETS[i].posix;
    Gfx.fillRoundRect(b.x, b.y, b.w, b.h, 10, sel ? Col::ButtonOn : Col::Button);
    Gfx.drawRoundRect(b.x, b.y, b.w, b.h, 10, Col::Accent);
    SetFont(F24);
    DrawText(b.x + 14, b.y + 14, TZ_PRESETS[i].name, LEFT, Col::Text);
    SetFont(F18);
    DrawText(b.x + 14, b.y + 50, TZ_PRESETS[i].offset, LEFT, sel ? Col::Text : Col::TextDim);
  }

  // Поточний час великими цифрами
  UpdateLocalTime();
  SetFont(F96);
  int tw = DrawText(650, 78, TimeValid() ? Time_str : "--:--", LEFT, Col::Text);
  SetFont(F24);
  DrawText(650 + tw + 24, 112, TimeValid() ? Date_str : TXT_TIME_NOT_SET, LEFT, Col::TextDim);
  SetFont(F18);
  DrawText(650 + tw + 24, 150, Settings.tzName, LEFT, Col::TextDim);

  // NTP
  SetFont(F24);
  DrawText(650, 250, "NTP", LEFT, Col::Text);
  time_t last = TimeLastNtpSync();
  String ntpInfo;
  if (last) {
    struct tm lt;
    localtime_r(&last, &lt);
    char buf[24];
    strftime(buf, sizeof(buf), "%d.%m %H:%M", &lt);
    ntpInfo = TXT_NTP_LAST + " " + buf;
  } else {
    ntpInfo = TXT_NTP_NEVER;
  }
  SetFont(F18);
  DrawText(720, 255, ntpInfo, LEFT, Col::TextDim);
  DrawButton(BTN_NTP_AUTO, Settings.ntpAuto ? TXT_NTP_AUTO_ON : TXT_NTP_AUTO_OFF, Settings.ntpAuto);
  DrawButton(BTN_NTP_SYNC, TXT_NTP_SYNC_NOW);

  // Ручне встановлення
  SetFont(F24);
  DrawText(650, 376, TXT_MANUAL_TIME, LEFT, Col::Text);
  static const String *labels[5] = {&TXT_FIELD_DAY, &TXT_FIELD_MONTH, &TXT_FIELD_YEAR, &TXT_FIELD_HOUR, &TXT_FIELD_MIN};
  for (int f = 0; f < 5; f++) {
    DrawButton(PlusBtn(f), "+", false, F32);
    DrawButton(MinusBtn(f), "-", false, F32);
    int cx = FIELD_X0 + f * FIELD_STEP + FIELD_W / 2;
    char buf[8];
    snprintf(buf, sizeof(buf), f == 2 ? "%04d" : "%02d", fieldVal[f]);
    SetFont(F48);
    DrawText(cx, 474, buf, CENTER, Col::Warm);
    SetFont(F18);
    DrawText(cx, 588, *labels[f], CENTER, Col::TextDim);
  }
  DrawButton(BTN_APPLY, TXT_SET_TIME, true);
  SetFont(F18);
  DrawText(1000, 650, message.length() ? message : (Settings.ntpAuto ? TXT_MANUAL_NTP_NOTE : ""), LEFT, Col::Partial);
}

ScreenId TimeScreenTap(int x, int y) {
  for (int i = 0; i < TZ_COUNT; i++) {
    if (TzButton(i).Hit(x, y)) {
      Settings.tz = TZ_PRESETS[i].posix;
      Settings.tzName = TZ_PRESETS[i].name;
      SettingsSaveTime();
      TimeApplyTz(Settings.tz);  // системний час не змінюється, лише його місцеве подання
      TimeScreenEnter();         // поля ручного встановлення в новому поясі
      message = TXT_TZ_SAVED;
      return SCR_NONE;
    }
  }
  if (BTN_NTP_AUTO.Hit(x, y)) {
    Settings.ntpAuto = !Settings.ntpAuto;
    SettingsSaveTime();
    message = "";
    return SCR_NONE;
  }
  if (BTN_NTP_SYNC.Hit(x, y)) {
    message = TXT_NTP_SYNCING;
    DrawTimeScreen();
    GfxPush();
    if (!WifiConnected()) message = TXT_WIFI_NOT_CONNECTED;
    else if (TimeNtpSync(10000)) { TimeScreenEnter(); message = TXT_NTP_OK; }  // Enter скидає message
    else message = TXT_NTP_FAILED;
    return SCR_NONE;
  }
  for (int f = 0; f < 5; f++) {
    if (PlusBtn(f).Hit(x, y))  { Step(f, +1); return SCR_NONE; }
    if (MinusBtn(f).Hit(x, y)) { Step(f, -1); return SCR_NONE; }
  }
  if (BTN_APPLY.Hit(x, y)) {
    struct tm t = {};
    t.tm_mday = fieldVal[0];
    t.tm_mon  = fieldVal[1] - 1;
    t.tm_year = fieldVal[2] - 1900;
    t.tm_hour = fieldVal[3];
    t.tm_min  = fieldVal[4];
    TimeSetManual(t);
    message = TXT_TIME_SET_OK;
    return SCR_NONE;
  }
  return SCR_NONE;
}
