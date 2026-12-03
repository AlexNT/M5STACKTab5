// Значки погоди. Опис у include/weather_icons.h.
//
// Відповідність кодів OWM (https://openweathermap.org/weather-conditions) та сама, що в
// оригіналі: 01 ясно, 02 мало хмар, 03 хмарно, 04 суцільна хмарність (оригінал малює її
// як 02), 09 злива, 10 дощ, 11 гроза, 13 сніг, 50 туман (вдень серпанок). Суфікс "n" = ніч,
// тоді в кутку додається місяць.

#include "weather_icons.h"

#include "gfx.h"

static constexpr uint16_t MoonCol = rgb(240, 230, 170);

// Хмара з чотирьох кіл і прямокутника. Спершу вся фігура кольором контуру, потім та сама
// фігура, зменшена на linesize, кольором хмари: так виходить контур без окремої обводки.
static void addcloud(int x, int y, int scale, int linesize, uint16_t fill, uint16_t edge) {
  Gfx.fillCircle(x - scale * 3, y, scale, edge);
  Gfx.fillCircle(x + scale * 3, y, scale, edge);
  Gfx.fillCircle(x - scale, y - scale, scale * 1.4, edge);
  Gfx.fillCircle(x + scale * 1.5, y - scale * 1.3, scale * 1.75, edge);
  Gfx.fillRect(x - scale * 3 - 1, y - scale, scale * 6, scale * 2 + 1, edge);
  Gfx.fillCircle(x - scale * 3, y, scale - linesize, fill);
  Gfx.fillCircle(x + scale * 3, y, scale - linesize, fill);
  Gfx.fillCircle(x - scale, y - scale, scale * 1.4 - linesize, fill);
  Gfx.fillCircle(x + scale * 1.5, y - scale * 1.3, scale * 1.75 - linesize, fill);
  Gfx.fillRect(x - scale * 3 + 1, y - scale + linesize, scale * 6 - 2, scale * 2 - linesize * 2 + 1, fill);
}

// Косі риски дощу під хмарою (в оригіналі був текст "///////")
static void addrain(int x, int y, int scale) {
  int w = scale < 15 ? 2 : 4;
  for (int i = 0; i < 6; i++) {
    int x0 = x - scale * 3 + i * scale * 1.2;
    int y0 = y + scale * 1.4;
    Gfx.drawWideLine(x0 + scale * 0.5f, y0, x0 - scale * 0.1f, y0 + scale * 1.2f, w / 2.0f, Col::Rain);
  }
}

// Сніжинки: шість відрізків навколо центру, у кількох місцях під хмарою
static void addsnow(int x, int y, int scale) {
  int r = scale * 0.45f;
  for (int i = 0; i < 4; i++) {
    int cx = x - scale * 2.4f + i * scale * 1.6f;
    int cy = y + scale * 1.9f + (i % 2) * scale * 0.5f;
    for (int a = 0; a < 3; a++) {
      float ang = a * PI / 3;
      Gfx.drawWideLine(cx - r * cos(ang), cy - r * sin(ang), cx + r * cos(ang), cy + r * sin(ang), scale < 15 ? 1.0f : 1.6f, Col::Snow);
    }
  }
}

// Блискавка: ламана з двох трикутників
static void addtstorm(int x, int y, int scale) {
  int bx = x, by = y + scale;
  Gfx.fillTriangle(bx + scale * 0.4f, by, bx - scale * 0.8f, by + scale * 1.4f, bx + scale * 0.1f, by + scale * 1.4f, Col::Bolt);
  Gfx.fillTriangle(bx - scale * 0.1f, by + scale * 1.2f, bx + scale * 0.8f, by + scale * 1.2f, bx - scale * 0.6f, by + scale * 2.8f, Col::Bolt);
}

// Сонце: вісім променів і диск. Кільце кольором фону відокремлює диск від променів.
static void addsun(int x, int y, int scale, uint16_t bg) {
  float rayW = scale < 15 ? 1.5f : 3.0f;
  for (int a = 0; a < 8; a++) {
    float ang = a * PI / 4;
    Gfx.drawWideLine(x, y, x + scale * 2.1f * cos(ang), y + scale * 2.1f * sin(ang), rayW, Col::Sun);
  }
  Gfx.fillCircle(x, y, scale * 1.3f, bg);
  Gfx.fillCircle(x, y, scale, Col::Sun);
}

// Туман: три горизонтальні смуги
static void addfog(int x, int y, int scale, uint16_t color) {
  int h = scale < 15 ? 2 : 5;
  for (int i = 0; i < 3; i++) {
    Gfx.fillRoundRect(x - scale * 3, y + scale * (1.5f + 0.6f * i), scale * 6, h, h / 2, color);
  }
}

// Серп місяця в лівому верхньому куті значка (для нічних кодів "..n")
static void addmoon(int x, int y, int scale, uint16_t bg) {
  int cx = x - scale * 3.2f, cy = y - scale * 2.6f;
  Gfx.fillCircle(cx, cy, scale * 0.9f, MoonCol);
  Gfx.fillCircle(cx + scale * 0.5f, cy - scale * 0.2f, scale * 0.8f, bg);
}

void DrawWeatherIcon(int x, int y, const String &IconName, int scale, uint16_t bg) {
  int ls = scale < 15 ? 2 : 4;  // товщина контуру хмари
  bool night = IconName.endsWith("n");
  String code = IconName.substring(0, 2);
  if (night && code != "01") addmoon(x, y, scale, bg);

  if (code == "01") {
    if (night) {  // ясна ніч: великий місяць замість сонця
      Gfx.fillCircle(x, y, scale * 1.6f, MoonCol);
      Gfx.fillCircle(x + scale * 0.9f, y - scale * 0.4f, scale * 1.4f, bg);
    } else {
      addsun(x, y, scale * 1.4f, bg);
    }
  } else if (code == "02" || code == "04") {
    if (!night) addsun(x - scale * 1.8f, y - scale * 1.8f, scale, bg);
    addcloud(x, y, scale, ls, Col::Cloud, Col::CloudDark);
  } else if (code == "03") {
    addcloud(x + scale * 0.8f, y - scale * 1.1f, scale / 2, ls / 2 + 1, Col::CloudDark, Col::CloudDark);
    addcloud(x - scale * 0.5f, y - scale * 0.9f, scale / 2, ls / 2 + 1, Col::CloudDark, Col::CloudDark);
    addcloud(x, y, scale, ls, Col::Cloud, Col::CloudDark);
  } else if (code == "09") {
    if (!night) addsun(x - scale * 1.8f, y - scale * 1.8f, scale, bg);
    addcloud(x, y, scale, ls, Col::Cloud, Col::CloudDark);
    addrain(x, y, scale);
  } else if (code == "10") {
    addcloud(x, y, scale, ls, Col::CloudDark, Col::Cloud);
    addrain(x, y, scale);
  } else if (code == "11") {
    addcloud(x, y, scale, ls, Col::CloudDark, Col::Cloud);
    addtstorm(x, y, scale);
  } else if (code == "13") {
    addcloud(x, y, scale, ls, Col::Cloud, Col::CloudDark);
    addsnow(x, y, scale);
  } else if (code == "50") {
    if (night) {
      addcloud(x, y - scale / 4, scale, ls, Col::CloudDark, Col::Cloud);
    } else {
      addsun(x, y - scale / 4, scale * 1.2f, bg);
    }
    addfog(x, y - scale / 4, scale, Col::Cloud);
  } else {
    SetFont(scale >= ICON_LARGE ? F48 : F24);
    DrawText(x, y - FontHeight() / 2, "?", CENTER, Col::TextDim);
  }
}

void DrawCloudCoverIcon(int x, int y, uint16_t bg) {
  addcloud(x - 6, y + 2, 3, 1, Col::CloudDark, Col::CloudDark);
  addcloud(x + 6, y - 2, 3, 1, Col::CloudDark, Col::CloudDark);
  addcloud(x, y + 8, 6, 2, Col::Cloud, Col::CloudDark);
}

void DrawVisibilityIcon(int x, int y) {
  // Око: два дуги і зіниця (як в оригіналі, але суцільними лініями)
  Gfx.drawArc(x, y + 9, 16, 14, 205, 335, Col::Cloud);
  Gfx.drawArc(x, y - 9, 16, 14, 25, 155, Col::Cloud);
  Gfx.fillCircle(x, y, 5, Col::Accent);
}
