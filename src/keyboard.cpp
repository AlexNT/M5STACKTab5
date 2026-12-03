// Екранна клавіатура. Опис у include/keyboard.h.
//
// Розмір клавіші 100 x 68 px, крок 108 px по x і 76 px по y, 5 рядів від KB_TOP (300)
// до 672. Ширина спеціальних клавіш задається в «одиницях» (1 = звичайна клавіша).
// Кожен ряд центрується по ширині екрана.

#include "keyboard.h"

#include "gfx.h"
#include "lang_ua.h"

static constexpr int KEY_UNIT = 108;  // крок клавіші по x, з проміжком 8 px
static constexpr int KEY_GAP  = 8;
static constexpr int ROW_STEP = 76;
static constexpr int KEY_H    = 68;

// Внутрішні коди спеціальних клавіш (назовні не повертаються)
static constexpr int16_t KB_SHIFT = -3;
static constexpr int16_t KB_LAYER = -4;
static constexpr int16_t KB_SPACE = ' ';

struct KeyDef {
  const char *label;  // nullptr = підпис з самого символу code
  int16_t code;
  float units;
};

struct PlacedKey {
  UiButton b;
  int16_t code;
  String label;
};

static bool shiftOn = false;
static bool symbols = false;
static PlacedKey keys[60];
static int keyCount = 0;

void KeyboardReset() {
  shiftOn = false;
  symbols = false;
}

// Додає ряд звичайних символьних клавіш з рядка chars і спеціальні до/після нього
static void AddRow(int row, const KeyDef *pre, int npre, const char *chars, const KeyDef *post, int npost) {
  float units = 0;
  for (int i = 0; i < npre; i++) units += pre[i].units;
  units += strlen(chars);
  for (int i = 0; i < npost; i++) units += post[i].units;
  float x = (SCREEN_W - (units * KEY_UNIT - KEY_GAP)) / 2;
  int y = KB_TOP + row * ROW_STEP;

  auto place = [&](const KeyDef &k) {
    int w = k.units * KEY_UNIT - KEY_GAP;
    PlacedKey &pk = keys[keyCount++];
    pk.b = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)KEY_H};
    pk.code = k.code;
    if (k.label) pk.label = k.label;
    else pk.label = String((char)k.code);
    x += k.units * KEY_UNIT;
  };
  for (int i = 0; i < npre; i++) place(pre[i]);
  for (const char *c = chars; *c; c++) {
    char ch = *c;
    if (shiftOn && ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
    place({nullptr, (int16_t)ch, 1});
  }
  for (int i = 0; i < npost; i++) place(post[i]);
}

static void BuildLayout(const String &enterLabel) {
  keyCount = 0;
  static String enter;  // підпис має жити, поки живуть keys
  enter = enterLabel;
  const KeyDef shift[] = {{"Shift", KB_SHIFT, 1.5f}};
  const KeyDef bksp15[] = {{"<-", KB_BKSP, 1.5f}};
  const KeyDef bksp2[] = {{"<-", KB_BKSP, 2.0f}};
  if (!symbols) {
    AddRow(0, nullptr, 0, "1234567890", nullptr, 0);
    AddRow(1, nullptr, 0, "qwertyuiop", nullptr, 0);
    AddRow(2, nullptr, 0, "asdfghjkl", nullptr, 0);
    AddRow(3, shift, 1, "zxcvbnm", bksp15, 1);
    const KeyDef pre[] = {{"?123", KB_LAYER, 1.5f}};
    const KeyDef post[] = {{TXT_KB_SPACE.c_str(), KB_SPACE, 2.0f}, {enter.c_str(), KB_ENTER, 3.5f}};
    AddRow(4, pre, 1, "-.@", post, 2);
  } else {
    AddRow(0, nullptr, 0, "1234567890", nullptr, 0);
    AddRow(1, nullptr, 0, "!@#$%^&*()", nullptr, 0);
    AddRow(2, nullptr, 0, "-_=+[]{}<>", nullptr, 0);
    AddRow(3, nullptr, 0, "~;:'\"|`?", bksp2, 1);
    const KeyDef pre[] = {{"abc", KB_LAYER, 1.5f}};
    const KeyDef post[] = {{TXT_KB_SPACE.c_str(), KB_SPACE, 2.0f}, {enter.c_str(), KB_ENTER, 3.5f}};
    AddRow(4, pre, 1, ",/\\", post, 2);
  }
}

void DrawKeyboard(const String &enterLabel) {
  BuildLayout(enterLabel);
  for (int i = 0; i < keyCount; i++) {
    const PlacedKey &k = keys[i];
    bool active = (k.code == KB_SHIFT && shiftOn) || k.code == KB_ENTER;
    DrawButton(k.b, k.label, active, k.code > ' ' ? F32 : F24);
  }
}

int16_t KeyboardTap(int x, int y) {
  for (int i = 0; i < keyCount; i++) {
    if (!keys[i].b.Hit(x, y)) continue;
    int16_t code = keys[i].code;
    if (code == KB_SHIFT) { shiftOn = !shiftOn; return KB_NONE; }
    if (code == KB_LAYER) { symbols = !symbols; shiftOn = false; return KB_NONE; }
    // Як на телефоні: Shift діє на одну літеру
    if (code > 0 && shiftOn) shiftOn = false;
    return code;
  }
  return KB_NONE;
}
