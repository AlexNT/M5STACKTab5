// Екран карти тривог. Опис у include/alerts_screen.h.
//
// Розмітка: карта 980 x 640 у (10, 72); права колонка x 1000..1270: «Мій регіон», кнопки,
// легенда, час оновлення. Вигляд за зразком map.ukrainealarm.com: темно-сірі області з
// підписами, тонкі межі районів, тривога заливає область, район або громаду.
//
// Шари малювання: (1) сірі області, кешовані в окремому спрайті (заливка всіх областей
// сканлайном найдорожча частина, а вона не змінюється); (2) заливка регіонів з тривогою:
// спершу області, потім райони, потім громади, щоб дрібніше лягало зверху; (3) межі районів
// і областей; (4) підписи областей.

#include "alerts_screen.h"

#include "alarm_api.h"
#include "alarm_sound.h"
#include "alarm_watch.h"
#include "gfx.h"
#include "lang_ua.h"
#include "settings_store.h"

static constexpr int MAP_X = 10, MAP_Y = 72;

static const UiButton BTN_REGION = {1000, 336, 270, 52};
static const UiButton BTN_SOUND  = {1000, 396, 150, 52};
static const UiButton BTN_TEST   = {1160, 396, 110, 52};

static M5Canvas baseMap(&M5.Display);
static bool baseReady = false;

// Кольори типів тривог (рівень Red), індекс = AlarmType
static constexpr uint16_t TYPE_COL[AT_COUNT] = {
    rgb(170, 120, 80),   // UNKNOWN: коричневий
    rgb(215, 75, 62),    // AIR: червоний, як на map.ukrainealarm.com
    rgb(150, 80, 200),   // ARTILLERY: фіолетовий
    rgb(200, 40, 130),   // URBAN_FIGHTS: малиновий
    rgb(130, 170, 40),   // CHEMICAL: оливковий
    rgb(30, 175, 185),   // NUCLEAR: бірюзовий
    rgb(60, 120, 210),   // INFO: синій
    rgb(220, 120, 60),   // CUSTOM: помаранчевий
};
static constexpr uint16_t YELLOW_COL = rgb(212, 162, 20);  // рівень Yellow, будь-який тип
static constexpr uint16_t LAND_COL   = rgb(55, 62, 78);    // область без тривоги
static constexpr uint16_t DIST_EDGE  = rgb(40, 46, 60);    // межі районів
static constexpr uint16_t STATE_EDGE = rgb(140, 148, 165); // межі областей, сірі (на прохання користувача)
static const String *TYPE_NAME[AT_COUNT] = {&TXT_AT_UNKNOWN, &TXT_AT_AIR, &TXT_AT_ARTILLERY, &TXT_AT_URBAN,
                                            &TXT_AT_CHEMICAL, &TXT_AT_NUCLEAR, &TXT_AT_INFO, &TXT_AT_CUSTOM};
// Порядок важливості: при кількох тривогах в одному регіоні колір дає перша з цього списку
static const uint8_t PRIORITY[AT_COUNT] = {AT_NUCLEAR, AT_CHEMICAL, AT_URBAN_FIGHTS, AT_ARTILLERY,
                                           AT_AIR, AT_CUSTOM, AT_UNKNOWN, AT_INFO};

void AlertsEnter() {}

// Темніший варіант кольору (множник k/256 по кожному каналу): тривога на всю область
// малюється темнішою за тривогу в районі, як на зразку
static uint16_t Darker(uint16_t c, int k) {
  int r = ((c >> 11) & 0x1F) * k >> 8, g = ((c >> 5) & 0x3F) * k >> 8, b = (c & 0x1F) * k >> 8;
  return (r << 11) | (g << 5) | b;
}

// Колір регіону i або 0, якщо тривоги немає
static uint16_t RegionColor(int i) {
  if (!AlarmRed) return 0;  // буфери не виділено (див. AlarmApiInit)
  uint8_t red = AlarmRed[i], yel = AlarmYellow[i];
  if (!red && !yel) return 0;
  uint16_t c = YELLOW_COL;
  if (red) {
    for (uint8_t t : PRIORITY) if (red & (1 << t)) { c = TYPE_COL[t]; break; }
  }
  return ALARM_REGIONS[i].type == 0 ? Darker(c, 170) : c;
}

// Заливка всіх кілець регіону разом за правилом парності (even-odd): так дірка в контурі
// (Київська область навколо Києва) лишається порожньою.
template <typename Canvas>
static void FillRegion(Canvas &cv, int i, int ox, int oy, uint16_t color) {
  const AlarmRegion &r = ALARM_REGIONS[i];
  if (!r.ringCount) return;
  int ymin = 32767, ymax = -32768;
  for (int k = r.ringStart; k < r.ringStart + r.ringCount; k++) {
    const AlarmRing &ring = ALARM_RINGS[k];
    for (int p = 0; p < ring.count; p++) {
      int y = ALARM_POINTS[ring.start + p].y;
      if (y < ymin) ymin = y;
      if (y > ymax) ymax = y;
    }
  }
  const int maxX = 128;
  int xs[maxX];
  for (int y = ymin; y <= ymax; y++) {
    int n = 0;
    for (int k = r.ringStart; k < r.ringStart + r.ringCount; k++) {
      const AlarmRing &ring = ALARM_RINGS[k];
      const AlarmPoint *pts = &ALARM_POINTS[ring.start];
      for (int p = 0; p < ring.count; p++) {
        const AlarmPoint &a = pts[p];
        const AlarmPoint &b = pts[(p + 1) % ring.count];
        // Напіввідкритий інтервал по y: вершина на рядку рахується один раз
        if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y)) {
          if (n < maxX) xs[n++] = a.x + (int)((float)(y - a.y) * (b.x - a.x) / (b.y - a.y) + 0.5f);
        }
      }
    }
    for (int q = 1; q < n; q++) {  // сортування вставками
      int v = xs[q], j = q - 1;
      while (j >= 0 && xs[j] > v) { xs[j + 1] = xs[j]; j--; }
      xs[j + 1] = v;
    }
    for (int q = 0; q + 1 < n; q += 2)
      if (xs[q + 1] > xs[q]) cv.drawFastHLine(ox + xs[q], oy + y, xs[q + 1] - xs[q], color);
  }
}

static void OutlineRegion(int i, uint16_t color) {
  const AlarmRegion &r = ALARM_REGIONS[i];
  for (int k = r.ringStart; k < r.ringStart + r.ringCount; k++) {
    const AlarmRing &ring = ALARM_RINGS[k];
    const AlarmPoint *pts = &ALARM_POINTS[ring.start];
    for (int p = 0; p < ring.count; p++) {
      const AlarmPoint &a = pts[p];
      const AlarmPoint &b = pts[(p + 1) % ring.count];
      Gfx.drawLine(MAP_X + a.x, MAP_Y + a.y, MAP_X + b.x, MAP_Y + b.y, color);
    }
  }
}

// Сірі області один раз у спрайт (980 x 640 x 2 байти = 1,25 МБ PSRAM)
static void BuildBaseMap() {
  baseMap.setPsram(true);
  baseMap.setColorDepth(16);
  if (!baseMap.createSprite(ALARM_MAP_W, ALARM_MAP_H)) {
    Serial.println("Тривоги: немає пам'яті під спрайт карти, малюю без кешу");
    return;
  }
  baseMap.fillScreen(Col::Bg);
  for (int i = 0; i < ALARM_REGION_COUNT; i++)
    if (ALARM_REGIONS[i].type == 0) FillRegion(baseMap, i, 0, 0, LAND_COL);
  baseReady = true;
}

static void DrawMap() {
  if (!baseReady) BuildBaseMap();
  if (baseReady) {
    baseMap.pushSprite(&Gfx, MAP_X, MAP_Y);
  } else {
    for (int i = 0; i < ALARM_REGION_COUNT; i++)
      if (ALARM_REGIONS[i].type == 0) FillRegion(Gfx, i, MAP_X, MAP_Y, LAND_COL);
  }
  for (int level = 0; level <= 2; level++) {
    for (int i = 0; i < ALARM_REGION_COUNT; i++) {
      if (ALARM_REGIONS[i].type != level) continue;
      uint16_t c = RegionColor(i);
      if (c) FillRegion(Gfx, i, MAP_X, MAP_Y, c);
    }
  }
  for (int i = 0; i < ALARM_REGION_COUNT; i++)
    if (ALARM_REGIONS[i].type == 1) OutlineRegion(i, DIST_EDGE);
  for (int i = 0; i < ALARM_REGION_COUNT; i++)
    if (ALARM_REGIONS[i].type == 0 && ALARM_REGIONS[i].labelX >= 0) OutlineRegion(i, STATE_EDGE);
  // Вибраний регіон: світла рамка
  int me = AlarmRegionIndex(Settings.alarmRegionId);
  if (me >= 0) OutlineRegion(me, Col::Text);

  SetFont(F18);
  for (int i = 0; i < ALARM_REGION_COUNT; i++) {
    const AlarmRegion &r = ALARM_REGIONS[i];
    if (r.type != 0 || r.labelX < 0) continue;
    String name = ShortRegionName(r.name);
    // Не виходити за край карти (Закарпатська та Івано-Франківська біля лівого краю)
    int w = TextWidth(name);
    int x = constrain((int)r.labelX, w / 2 + 2, ALARM_MAP_W - w / 2 - 2);
    DrawText(MAP_X + x, MAP_Y + r.labelY - 10, name, CENTER, Col::Text);
  }
}

static String TypesText(uint8_t mask) {
  String s;
  for (uint8_t t : PRIORITY) {
    if (!(mask & (1 << t))) continue;
    if (s.length()) s += ", ";
    s += *TYPE_NAME[t];
  }
  return s;
}

// Перенесення по словах у межах ширини (до двох рядків)
static int DrawWrapped(int x, int y, int maxW, const String &text, uint16_t color) {
  if (TextWidth(text) <= maxW) { DrawText(x, y, text, LEFT, color); return 1; }
  int cut = -1;
  for (int i = 0; i < (int)text.length(); i++)
    if (text[i] == ' ' && TextWidth(text.substring(0, i)) <= maxW) cut = i;
  if (cut < 0) { DrawText(x, y, text, LEFT, color); return 1; }
  DrawText(x, y, text.substring(0, cut), LEFT, color);
  DrawText(x, y + FontHeight() + 2, text.substring(cut + 1), LEFT, color);
  return 2;
}

static void DrawMyRegionPanel() {
  DrawPanel(1000, 76, 270, 250);
  SetFont(F18);
  DrawText(1014, 86, TXT_MY_REGION, LEFT, Col::TextDim);
  SetFont(F24);
  String name = MyRegionName();
  int lines = DrawWrapped(1014, 110, 244, name.length() ? name : TXT_REGION_NOT_SET, Col::Text);
  int y = 110 + lines * 30 + 8;

  MyAlarmState s = GetMyAlarm();
  SetFont(F32);
  if (!AlarmDataFresh()) {
    SetFont(F24);  // «НЕМАЄ ДАНИХ» у 32 px = 273 px, не влазить у 244
    DrawText(1014, y + 6, TXT_ALERTS_NODATA, LEFT, Col::TextDim);
  } else if (s.red) {
    DrawText(1014, y, TXT_ALARM_ON, LEFT, Col::Alert);
  } else if (s.yellow) {
    DrawText(1014, y, TXT_ALARM_THREAT, LEFT, YELLOW_COL);
  } else {
    DrawText(1014, y, TXT_ALARM_OFF, LEFT, Col::Good);
  }
  y += 44;
  SetFont(F18);
  if (s.red || s.yellow) {
    y += DrawWrapped(1014, y, 244, TypesText(s.red ? s.redTypes : s.yellowTypes), Col::Text) * 22 + 4;
    if (s.since) {
      struct tm lt;
      localtime_r(&s.since, &lt);
      char buf[16];
      strftime(buf, sizeof(buf), "%H:%M", &lt);
      long mins = (long)(time(nullptr) - s.since) / 60;
      DrawText(1014, y, TXT_SINCE + " " + buf + " (" + String(mins / 60) + TXT_HOURS_SHORT + " " +
                            String(mins % 60) + TXT_MIN_SHORT + ")", LEFT, Col::TextDim);
    }
  }
}

static void DrawLegend() {
  SetFont(F18);
  int y = 462;
  const uint8_t order[] = {AT_AIR, AT_ARTILLERY, AT_URBAN_FIGHTS, AT_CHEMICAL, AT_NUCLEAR, AT_INFO, AT_CUSTOM};
  for (uint8_t t : order) {
    Gfx.fillRoundRect(1004, y + 2, 22, 18, 4, TYPE_COL[t]);
    DrawText(1034, y, *TYPE_NAME[t], LEFT, Col::Text);
    y += 26;
  }
  Gfx.fillRoundRect(1004, y + 2, 22, 18, 4, YELLOW_COL);
  DrawText(1034, y, TXT_AT_THREAT, LEFT, Col::Text);
}

static void DrawCounts() {
  int st = 0, di = 0, co = 0;
  for (int i = 0; AlarmRed && i < ALARM_REGION_COUNT; i++) {
    if (!(AlarmRed[i] & ~(1 << AT_INFO))) continue;
    if (ALARM_REGIONS[i].type == 0) st++;
    else if (ALARM_REGIONS[i].type == 1) di++;
    else co++;
  }
  // Лівий нижній кут карти: там за межами України порожньо (Молдова, Румунія)
  SetFont(F24);
  DrawText(24, 590, TXT_ALERTS_TITLE, LEFT, Col::Text);
  SetFont(F18);
  DrawText(24, 624, TXT_CNT_STATES + " " + String(st), LEFT, Col::TextDim);
  DrawText(24, 648, TXT_CNT_DISTRICTS + " " + String(di), LEFT, Col::TextDim);
  DrawText(24, 672, TXT_CNT_COMMUNITIES + " " + String(co), LEFT, Col::TextDim);
}

void DrawAlertsScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(TXT_ALERTS_TITLE, SCR_ALERTS);
  DrawMap();
  DrawCounts();
  DrawMyRegionPanel();
  DrawButton(BTN_REGION, TXT_CHANGE_REGION);
  // 24 px «Звук увімк.» = 156 px, ширше за кнопку 150, тому 18 px
  DrawButton(BTN_SOUND, Settings.alarmSound ? TXT_SOUND_ON : TXT_SOUND_OFF, Settings.alarmSound, F18);
  DrawButton(BTN_TEST, TXT_SOUND_TEST);
  DrawLegend();

  SetFont(F18);
  const String &err = AlarmLastError();
  if (err.length()) {
    DrawWrapped(1004, 676, 266, err, Col::Partial);
  } else if (AlarmLastUpdate()) {
    struct tm lt;
    time_t u = AlarmLastUpdate();
    localtime_r(&u, &lt);
    char buf[16];
    strftime(buf, sizeof(buf), "%H:%M:%S", &lt);
    DrawText(1004, 684, TXT_UPDATED + " " + buf, LEFT, Col::TextDim);
  }
}

ScreenId AlertsTap(int x, int y) {
  if (BTN_REGION.Hit(x, y)) return SCR_REGION;
  if (BTN_SOUND.Hit(x, y)) {
    Settings.alarmSound = !Settings.alarmSound;
    SettingsSaveAlarm();
    if (!Settings.alarmSound) AlarmSoundStop();
    return SCR_NONE;
  }
  if (BTN_TEST.Hit(x, y)) {
    AlarmSoundStart(SND_SIREN);
    return SCR_NONE;
  }
  // Дотик по карті під час сирени: вимкнути звук (запис сирени 15 с)
  if (AlarmSoundPlaying()) AlarmSoundStop();
  return SCR_NONE;
}
