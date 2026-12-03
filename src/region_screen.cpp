// Вибір регіону для сповіщень. Опис у include/region_screen.h.
//
// Список дочірніх регіонів поточного рівня кнопками 3 x 7 (21 на сторінці), сторінки
// кнопками < >. Перша кнопка списку на рівнях району й громади: вибрати весь батьківський
// регіон. Дані з ALARM_REGIONS (include/alarm_map.h), порядок як у відповіді API.

#include "region_screen.h"

#include "alarm_api.h"
#include "alarm_watch.h"
#include "gfx.h"
#include "lang_ua.h"
#include "settings_store.h"

static constexpr int COLS = 3, ROWS = 7, PER_PAGE = COLS * ROWS;
static constexpr int GRID_X = 20, GRID_Y = 140, CELL_W = 408, CELL_H = 70, GAP = 8;

static const UiButton BTN_BACK = {20, 76, 180, 54};
static const UiButton BTN_PREV = {1000, 76, 120, 54};
static const UiButton BTN_NEXT = {1140, 76, 120, 54};

static int parentIdx = -1;     // чиї діти показуються: -1 = області
static int page = 0;
static int16_t items[300];     // індекси регіонів поточного списку; -2 = «вибрати весь батьківський»
static int itemCount = 0;

static void BuildList() {
  itemCount = 0;
  if (parentIdx >= 0) items[itemCount++] = -2;
  for (int i = 0; i < ALARM_REGION_COUNT && itemCount < 300; i++)
    if (ALARM_REGIONS[i].parent == parentIdx) items[itemCount++] = i;
}

void RegionScreenEnter() {
  parentIdx = -1;
  page = 0;
  BuildList();
}

static UiButton Cell(int n) {
  return {(int16_t)(GRID_X + (n % COLS) * (CELL_W + GAP)), (int16_t)(GRID_Y + (n / COLS) * (CELL_H + GAP)),
          CELL_W, CELL_H};
}

void DrawRegionScreen() {
  Gfx.fillScreen(Col::Bg);
  DrawStatusBar(TXT_REGION_TITLE, SCR_REGION);
  DrawButton(BTN_BACK, parentIdx < 0 ? TXT_CANCEL : TXT_BACK);
  SetFont(F24);
  String path = parentIdx < 0 ? TXT_CHOOSE_STATE : ShortRegionName(ALARM_REGIONS[parentIdx].name);
  DrawText(220, 90, path, LEFT, Col::Text);

  int pages = (itemCount + PER_PAGE - 1) / PER_PAGE;
  if (pages > 1) {
    DrawButton(BTN_PREV, "<", false, F32);
    DrawButton(BTN_NEXT, ">", false, F32);
    SetFont(F18);
    DrawText(990, 94, String(page + 1) + "/" + String(pages), RIGHT, Col::TextDim);
  }

  for (int n = 0; n < PER_PAGE; n++) {
    int k = page * PER_PAGE + n;
    if (k >= itemCount) break;
    UiButton b = Cell(n);
    int idx = items[k];
    bool selected = idx >= 0 ? ALARM_REGIONS[idx].id == Settings.alarmRegionId
                             : ALARM_REGIONS[parentIdx].id == Settings.alarmRegionId;
    String label;
    if (idx == -2) label = ALARM_REGIONS[parentIdx].type == 0 ? TXT_WHOLE_STATE : TXT_WHOLE_DISTRICT;
    else label = ShortRegionName(ALARM_REGIONS[idx].name);
    Gfx.fillRoundRect(b.x, b.y, b.w, b.h, 10, selected ? Col::ButtonOn : (idx == -2 ? Col::Panel : Col::Button));
    Gfx.drawRoundRect(b.x, b.y, b.w, b.h, 10, Col::Accent);
    SetFont(TextWidth(label) > b.w - 20 ? F18 : F24);
    // Дуже довгі назви громад обрізаються з трикрапкою
    if (TextWidth(label) > b.w - 20) {
      while (label.length() > 3 && TextWidth(label + "...") > b.w - 20) label.remove(label.length() - 1);
      label += "...";
    }
    DrawText(b.x + 12, b.y + (b.h - FontHeight()) / 2, label, LEFT, Col::Text);
    // Стрілка «є вкладені регіони»
    if (idx >= 0 && ALARM_REGIONS[idx].type < 2) {
      bool hasKids = false;
      for (int i = 0; i < ALARM_REGION_COUNT && !hasKids; i++) hasKids = ALARM_REGIONS[i].parent == idx;
      if (hasKids) DrawText(b.x + b.w - 14, b.y + (b.h - FontHeight()) / 2, ">", RIGHT, Col::TextDim);
    }
  }
}

static ScreenId Choose(int idx) {
  Settings.alarmRegionId = ALARM_REGIONS[idx].id;
  SettingsSaveAlarm();
  Serial.printf("Тривоги: вибрано регіон %u %s\n", Settings.alarmRegionId, ALARM_REGIONS[idx].name);
  return SCR_ALERTS;
}

ScreenId RegionScreenTap(int x, int y) {
  if (BTN_BACK.Hit(x, y)) {
    if (parentIdx < 0) return SCR_ALERTS;
    parentIdx = ALARM_REGIONS[parentIdx].parent;
    page = 0;
    BuildList();
    return SCR_NONE;
  }
  int pages = (itemCount + PER_PAGE - 1) / PER_PAGE;
  if (pages > 1 && BTN_PREV.Hit(x, y)) { page = (page + pages - 1) % pages; return SCR_NONE; }
  if (pages > 1 && BTN_NEXT.Hit(x, y)) { page = (page + 1) % pages; return SCR_NONE; }
  for (int n = 0; n < PER_PAGE; n++) {
    int k = page * PER_PAGE + n;
    if (k >= itemCount || !Cell(n).Hit(x, y)) continue;
    int idx = items[k];
    if (idx == -2) return Choose(parentIdx);
    bool hasKids = false;
    for (int i = 0; i < ALARM_REGION_COUNT && !hasKids; i++) hasKids = ALARM_REGIONS[i].parent == idx;
    if (!hasKids) return Choose(idx);  // громада або область без районів (Київ, Крим)
    parentIdx = idx;
    page = 0;
    BuildList();
    return SCR_NONE;
  }
  return SCR_NONE;
}
