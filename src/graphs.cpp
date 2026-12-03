// Графіки прогнозу. Опис у include/graphs.h.

#include "graphs.h"

#include "gfx.h"
#include "lang_ua.h"

// Кількість поділок осі Y (5 інтервалів, 6 підписів)
static constexpr int y_minor_axis = 5;

// Змішує колір з фоном картки в пропорції alpha/255, для напівпрозорої заливки під лінією
static uint16_t Blend(uint16_t fg, uint16_t bg, uint8_t alpha) {
  int r = (((fg >> 11) & 0x1F) * alpha + ((bg >> 11) & 0x1F) * (255 - alpha)) / 255;
  int g = (((fg >> 5) & 0x3F) * alpha + ((bg >> 5) & 0x3F) * (255 - alpha)) / 255;
  int b = ((fg & 0x1F) * alpha + (bg & 0x1F) * (255 - alpha)) / 255;
  return (r << 11) | (g << 5) | b;
}

void DrawGraph(int x_pos, int y_pos, int gwidth, int gheight, float Y1Min, float Y1Max,
               const String &title, const float DataArray[], int readings,
               bool auto_scale, bool barchart_mode, uint16_t color) {
  if (auto_scale) {
    // Межі з даних, округлені до цілого. Індекс 0 пропущений, як в оригіналі
    // (в імперському режимі перший елемент уже переведений окремо).
    float maxV = -10000, minV = 10000;
    for (int i = 1; i < readings; i++) {
      if (DataArray[i] > maxV) maxV = DataArray[i];
      if (DataArray[i] < minV) minV = DataArray[i];
    }
    Y1Max = round(maxV + 0.5f);
    Y1Min = (minV != 0) ? round(minV) : 0;
    if (Y1Max - Y1Min < 1) Y1Max = Y1Min + 1;  // рівна лінія: уникнути ділення на нуль
  }
  float span = Y1Max - Y1Min;
  auto yOf = [&](float v) { return y_pos + (Y1Max - constrain(v, Y1Min, Y1Max)) / span * gheight; };

  SetFont(F18);
  DrawText(x_pos + gwidth / 2, y_pos - 28, title, CENTER, color);

  // Сітка: пунктир по горизонталі, суцільні межі діб по вертикалі
  for (int s = 0; s <= y_minor_axis; s++) {
    int gy = y_pos + gheight * s / y_minor_axis;
    for (int x = x_pos; x < x_pos + gwidth; x += 8) Gfx.drawFastHLine(x, gy, 4, Col::Grid);
    float v = Y1Max - span / y_minor_axis * s;
    // Дробовий підпис, якщо значення малі (опади, тиск у дюймах), інакше цілі
    int decimals = (v < 5 || title == TXT_PRESSURE_IN || (Y1Min < 1 && Y1Max < 10)) ? 1 : 0;
    DrawText(x_pos - 6, gy - 9, String(v + 0.01f, decimals), RIGHT, Col::TextDim);
  }
  for (int i = 1; i < 3; i++) Gfx.drawFastVLine(x_pos + gwidth * i / 3, y_pos, gheight, Col::PanelEdge);

  if (barchart_mode) {
    int bw = max(2, gwidth / readings - 2);
    for (int i = 0; i < readings; i++) {
      int x = x_pos + i * gwidth / readings + 1;
      int y = yOf(DataArray[i]);
      if (y < y_pos + gheight) Gfx.fillRect(x, y, bw, y_pos + gheight - y, color);
    }
  } else {
    uint16_t fill = Blend(color, Col::Panel, 70);
    int lastX = x_pos, lastY = yOf(DataArray[0]);
    for (int i = 1; i < readings; i++) {
      int x = x_pos + i * (gwidth - 1) / (readings - 1);
      int y = yOf(DataArray[i]);
      // Заливка під лінією двома трикутниками на кожен відрізок
      Gfx.fillTriangle(lastX, lastY, x, y, lastX, y_pos + gheight, fill);
      Gfx.fillTriangle(x, y, x, y_pos + gheight, lastX, y_pos + gheight, fill);
      Gfx.drawWideLine(lastX, lastY, x, y, 1.5f, color);
      lastX = x;
      lastY = y;
    }
  }
  Gfx.drawRect(x_pos, y_pos, gwidth, gheight + 1, Col::PanelEdge);

  // Підписи діб під графіком: 0д, 1д, 2д
  for (int i = 0; i < 3; i++) {
    DrawText(x_pos + gwidth * i / 3 + gwidth / 6, y_pos + gheight + 4, String(i) + TXT_UNIT_DAY, CENTER, Col::TextDim);
  }
}
