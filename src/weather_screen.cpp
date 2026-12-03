// Екран погоди. Опис у include/weather_screen.h.
//
// Розмітка 1280x720 (під верхнім рядком 64 px):
//   y  74..354  три картки: вітер (x 10..330), поточні умови (340..880), значок і астрономія (890..1270)
//   y 364..504  смуга прогнозу: 12 періодів по 3 години, клітинка 105 px
//   y 514..712  чотири графіки на 3 доби: тиск, температура, вологість, дощ або сніг
// Секції ті самі, що на e-paper версії, лише розміри під більший кольоровий екран.

#include "weather_screen.h"

#include "astronomy.h"
#include "gfx.h"
#include "graphs.h"
#include "lang_ua.h"
#include "owm_credentials.h"
#include "status_bar.h"
#include "time_service.h"
#include "weather_data.h"
#include "weather_icons.h"

static constexpr uint16_t MoonLight = rgb(240, 230, 170);
static constexpr uint16_t MoonDark  = rgb(55, 60, 78);

static String WindDegToOrdinalDirection(float winddirection) {
  // 16 румбів по 22,5°, межі зсунуті на половину сектора (11,25°)
  static const String *const names[16] = {&TXT_N, &TXT_NNE, &TXT_NE, &TXT_ENE, &TXT_E, &TXT_ESE, &TXT_SE, &TXT_SSE,
                                          &TXT_S, &TXT_SSW, &TXT_SW, &TXT_WSW, &TXT_W, &TXT_WNW, &TXT_NW, &TXT_NNW};
  int idx = (int)((winddirection + 11.25f) / 22.5f) % 16;
  if (idx < 0) idx += 16;
  return *names[idx];
}

// Стрілка напрямку вітру: трикутник на внутрішньому колі, вістрям до центру.
// Метеорологічний напрямок вітру = звідки дме, тому стрілка стоїть на тому боці компаса.
static void DrawWindArrow(int x, int y, int r, float angleDeg) {
  float a = (angleDeg - 90) * PI / 180;
  float tipX = x + (r - 34) * cos(a), tipY = y + (r - 34) * sin(a);
  float baseX = x + (r + 2) * cos(a), baseY = y + (r + 2) * sin(a);
  float px = -sin(a) * 14, py = cos(a) * 14;  // половина ширини основи, перпендикуляр
  Gfx.fillTriangle(tipX, tipY, baseX + px, baseY + py, baseX - px, baseY - py, Col::Accent);
}

static void DisplayWindSection(int x, int y, float angle, float windspeed, int r) {
  Gfx.drawCircle(x, y, r, Col::TextDim);
  Gfx.drawCircle(x, y, r + 1, Col::TextDim);
  Gfx.drawCircle(x, y, r * 0.7f, Col::PanelEdge);
  for (float a = 0; a < 360; a += 22.5f) {
    float ca = cos((a - 90) * PI / 180), sa = sin((a - 90) * PI / 180);
    int len = ((int)a % 90 == 0) ? 12 : 6;  // довші риски на основних сторонах світу
    Gfx.drawLine(x + r * ca, y + r * sa, x + (r - len) * ca, y + (r - len) * sa, Col::Text);
  }
  DrawWindArrow(x, y, r, angle);
  SetFont(F24);
  DrawText(x, y - r - 30, TXT_N, CENTER, Col::Alert);
  DrawText(x, y + r + 6, TXT_S, CENTER, Col::Text);
  DrawText(x - r - 20, y - 12, TXT_W, CENTER, Col::Text);
  DrawText(x + r + 20, y - 12, TXT_E, CENTER, Col::Text);
  SetFont(F18);
  DrawText(x + r * 0.72f + 14, y - r * 0.72f - 14, TXT_NE, CENTER, Col::TextDim);
  DrawText(x + r * 0.72f + 14, y + r * 0.72f - 2, TXT_SE, CENTER, Col::TextDim);
  DrawText(x - r * 0.72f - 14, y + r * 0.72f - 2, TXT_SW, CENTER, Col::TextDim);
  DrawText(x - r * 0.72f - 14, y - r * 0.72f - 14, TXT_NW, CENTER, Col::TextDim);

  SetFont(F24);
  // Стовпчик у центрі компаса (внутрішнє коло радіусом 0,7r = 70 px): румб, швидкість, одиниці, градуси
  DrawText(x, y - 70, WindDegToOrdinalDirection(angle), CENTER, Col::Accent);
  SetFont(F48);
  DrawText(x, y - 42, String(windspeed, 1), CENTER, Col::Text);
  SetFont(F18);
  DrawText(x, y + 16, Units == "M" ? TXT_UNIT_MPS : TXT_UNIT_MPH, CENTER, Col::TextDim);
  DrawText(x, y + 38, String(angle, 0) + "°", CENTER, Col::TextDim);
}

// Перенесення опису погоди по ширині в пікселях (не більше двох рядків)
static void DrawWrapped(int x, int y, int maxW, String text, uint16_t color) {
  text.replace(".", "");
  text = TitleCase(text);
  if (TextWidth(text) <= maxW) {
    DrawText(x, y, text, LEFT, color);
    return;
  }
  int cut = -1;
  for (int i = 0; i < (int)text.length(); i++) {
    if (text[i] == ' ' && TextWidth(text.substring(0, i)) <= maxW) cut = i;
  }
  if (cut < 0) cut = text.length();
  DrawText(x, y, text.substring(0, cut), LEFT, color);
  DrawText(x, y + FontHeight() + 2, text.substring(cut + 1), LEFT, color);
}

// Стрілка тенденції тиску: вгору, рівно або вниз (як DrawPressureAndTrend в оригіналі)
static void DrawTrend(int x, int y, const String &slope) {
  int dy = slope == "+" ? -10 : slope == "-" ? 10 : 0;
  Gfx.drawWideLine(x, y - dy, x + 18, y, 2, Col::Press);
  if (slope == "0") {
    Gfx.drawWideLine(x + 10, y - 8, x + 18, y, 2, Col::Press);
    Gfx.drawWideLine(x + 10, y + 8, x + 18, y, 2, Col::Press);
  } else {
    Gfx.fillCircle(x + 18, y, 4, Col::Press);
  }
}

static void DisplayMainWeatherSection(int x, int y) {
  // Температура великими цифрами, вологість поруч
  SetFont(F96);
  int tw = DrawText(x, y, String(WxConditions[0].Temperature, 1) + "°", LEFT, Col::Warm);
  SetFont(F48);
  DrawText(x + tw + 30, y + 10, String(WxConditions[0].Humidity, 0) + "%", LEFT, Col::Humid);
  SetFont(F18);
  DrawText(x + tw + 32, y + 66, TXT_HUMIDITY, LEFT, Col::TextDim);

  SetFont(F24);
  String hilo = String(WxConditions[0].High, 0) + "° | " + String(WxConditions[0].Low, 0) + "°";
  int hw = DrawText(x, y + 102, hilo, LEFT, Col::Text);
  SetFont(F18);
  DrawText(x + hw + 20, y + 107, TXT_FEELS_LIKE + " " + String(WxConditions[0].Feelslike, 0) + "°", LEFT, Col::TextDim);

  SetFont(F32);
  String desc = WxConditions[0].Forecast0;
  if (WxForecast[0].Rainfall > 0)
    desc += " (" + String(WxForecast[0].Rainfall, 1) + (Units == "M" ? TXT_UNIT_MM : TXT_UNIT_IN) + ")";
  DrawWrapped(x, y + 138, 510, desc, Col::Text);

  // Рядок деталей: тиск з тенденцією, видимість, хмарність
  int ry = y + 232;
  SetFont(F24);
  DrawTrend(x + 2, ry + 12, WxConditions[0].Trend);
  int px = x + 30;
  px += DrawText(px, ry, String(WxConditions[0].Pressure, Units == "M" ? 0 : 1) + (Units == "M" ? TXT_UNIT_HPA : TXT_UNIT_IN), LEFT, Col::Press);
  px += 28;
  if (WxConditions[0].Visibility > 0) {
    DrawVisibilityIcon(px + 16, ry + 12);
    px += 40;
    px += DrawText(px, ry, String(WxConditions[0].Visibility) + TXT_UNIT_M, LEFT, Col::Text);
    px += 28;
  }
  if (WxConditions[0].Cloudcover > 0) {
    DrawCloudCoverIcon(px + 14, ry + 10, Col::Panel);
    px += 38;
    DrawText(px, ry, String(WxConditions[0].Cloudcover) + "%", LEFT, Col::Text);
  }
}

// Місяць з освітленою частиною за фазою (алгоритм DrawMoon оригіналу: горизонтальні лінії
// між краями освітленої частини для кожного рядка диска)
static void DrawMoon(int cx, int cy, int dd, int mm, int yy, String hemisphere) {
  const int radius = 40;
  double Phase = NormalizedMoonPhase(dd, mm, yy);
  hemisphere.toLowerCase();
  if (hemisphere == "south") Phase = 1 - Phase;
  Gfx.fillCircle(cx, cy, radius, MoonDark);
  for (int dy = -radius; dy <= radius; dy++) {
    double half = sqrt((double)radius * radius - dy * dy);  // півширина диска в цьому рядку
    double x1, x2;
    // Межа світла (термінатор) рухається лінійно: при фазі 0 світла немає, 0.25 світла
    // половина, 0.5 весь диск, далі так само у зворотний бік
    if (Phase < 0.5) {  // прибуває: світла права частина, від x1 до правого краю
      x1 = half * (1 - 4 * Phase);
      x2 = half;
    } else {            // спадає: світла ліва частина, від лівого краю до x2
      x1 = -half;
      x2 = half * (3 - 4 * Phase);
    }
    if (x2 > x1) Gfx.drawFastHLine(cx + (int)x1, cy + dy, (int)(x2 - x1), MoonLight);
  }
  Gfx.drawCircle(cx, cy, radius, Col::TextDim);
}

static void DisplayAstronomySection(int x, int y) {
  SetFont(F24);
  DrawText(x, y, ConvertUnixTime(WxConditions[0].Sunrise).substring(0, 5) + "  " + TXT_SUNRISE, LEFT, Col::Sun);
  DrawText(x, y + 32, ConvertUnixTime(WxConditions[0].Sunset).substring(0, 5) + "  " + TXT_SUNSET, LEFT, Col::Warm);
  time_t now = time(nullptr);
  struct tm utc;
  gmtime_r(&now, &utc);
  DrawText(x, y + 64, MoonPhase(utc.tm_mday, utc.tm_mon + 1, utc.tm_year + 1900, Hemisphere), LEFT, Col::Text);
  DrawMoon(x + 300, y + 44, utc.tm_mday, utc.tm_mon + 1, utc.tm_year + 1900, Hemisphere);
}

static void DisplayForecastStrip(int x, int y, int cellW, int cells) {
  for (int i = 0; i < cells; i++) {
    int cx = x + i * cellW + cellW / 2;
    if (i > 0) Gfx.drawFastVLine(x + i * cellW, y + 10, 120, Col::PanelEdge);
    SetFont(F18);
    DrawText(cx, y + 8, ConvertUnixTime(WxForecast[i].Dt).substring(0, 5), CENTER, Col::TextDim);
    DrawWeatherIcon(cx, y + 70, WxForecast[i].Icon, ICON_SMALL, Col::Panel);
    SetFont(F18);
    DrawText(cx, y + 104, String(WxForecast[i].High, 0) + "°/" + String(WxForecast[i].Low, 0) + "°", CENTER, Col::Text);
  }
}

static void DisplayGraphs(int y) {
  const int slot = 315, gw = 236, gh = 118, gy = y + 40;
  bool metric = Units == "M";
  DrawGraph(10 + 0 * slot + 62, gy, gw, gh, 900, 1050, metric ? TXT_PRESSURE_HPA : TXT_PRESSURE_IN,
            pressure_readings, max_readings, true, false, Col::Press);
  DrawGraph(10 + 1 * slot + 62, gy, gw, gh, 10, 30, metric ? TXT_TEMPERATURE_C : TXT_TEMPERATURE_F,
            temperature_readings, max_readings, true, false, Col::Warm);
  DrawGraph(10 + 2 * slot + 62, gy, gw, gh, 0, 100, TXT_HUMIDITY_PERCENT,
            humidity_readings, max_readings, false, false, Col::Humid);
  // Дощ або сніг: показується той, якого за 3 доби більше
  if (SumOfPrecip(rain_readings, max_readings) >= SumOfPrecip(snow_readings, max_readings))
    DrawGraph(10 + 3 * slot + 62, gy, gw, gh, 0, 30, metric ? TXT_RAINFALL_MM : TXT_RAINFALL_IN,
              rain_readings, max_readings, true, true, Col::Rain);
  else
    DrawGraph(10 + 3 * slot + 62, gy, gw, gh, 0, 30, metric ? TXT_SNOWFALL_MM : TXT_SNOWFALL_IN,
              snow_readings, max_readings, true, true, Col::Snow);
}

void DrawWeatherScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(CityLabel.length() ? CityLabel : City, SCR_WEATHER);

  if (!WeatherValid) {
    SetFont(F32);
    DrawText(SCREEN_W / 2, 300, TXT_NO_WEATHER, CENTER, Col::TextDim);
    SetFont(F24);
    DrawText(SCREEN_W / 2, 350, TXT_NO_WEATHER_HINT, CENTER, Col::TextDim);
    return;
  }

  DrawPanel(10, 74, 320, 280);
  DisplayWindSection(170, 218, WxConditions[0].Winddir, WxConditions[0].Windspeed, 100);

  DrawPanel(340, 74, 540, 280);
  DisplayMainWeatherSection(360, 82);

  DrawPanel(890, 74, 380, 280);
  DrawWeatherIcon(1070, 170, WxConditions[0].Icon, ICON_LARGE, Col::Panel);
  DisplayAstronomySection(906, 248);

  DrawPanel(10, 364, 1260, 140);
  DisplayForecastStrip(10, 368, 105, 12);

  DrawPanel(10, 514, 1260, 198);
  DisplayGraphs(514);

  // Час останнього оновлення даних, дрібно в правому верхньому куті картки значка
  // (праворуч від значка лишається ~90 px вільного місця)
  if (WeatherUpdatedAt) {
    struct tm lt;
    localtime_r(&WeatherUpdatedAt, &lt);
    char buf[16];
    strftime(buf, sizeof(buf), "%H:%M", &lt);
    SetFont(F18);
    DrawText(1258, 82, TXT_UPDATED, RIGHT, Col::TextDim);
    DrawText(1258, 104, buf, RIGHT, Col::TextDim);
  }
}
