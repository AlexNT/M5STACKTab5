// Кадровий буфер, шрифти і базові елементи інтерфейсу (картка, кнопка, текст).
// Оголошення і палітра в include/gfx.h. Усі екрани малюють лише через Gfx і ці функції.

#include "gfx.h"

#include "fonts/fontdv18.h"
#include "fonts/fontdv24.h"
#include "fonts/fontdv32.h"
#include "fonts/fontdv48.h"
#include "fonts/fontdv96.h"
#include "owm_credentials.h"

M5Canvas Gfx(&M5.Display);

static const uint8_t *const FONT_DATA[] = {FontDV18, FontDV24, FontDV32, FontDV48, FontDV96};
static int currentFont = -1;

bool GfxInit() {
  M5.Display.setRotation(DisplayRotation);
  M5.Display.setBrightness(DisplayBrightness);
  M5.Display.fillScreen(Col::Bg);
  // 1280 x 720 x 2 байти = 1 843 200 байт, у внутрішню SRAM (~500 КБ) не влазить, лише PSRAM
  Gfx.setPsram(true);
  Gfx.setColorDepth(16);
  if (!Gfx.createSprite(M5.Display.width(), M5.Display.height())) {
    Serial.println("Gfx: не вдалось виділити кадровий буфер у PSRAM");
    return false;
  }
  Serial.printf("Gfx: екран %d x %d\n", M5.Display.width(), M5.Display.height());
  Gfx.setTextWrap(false);
  SetFont(F24);
  return true;
}

void GfxPush() {
  Gfx.pushSprite(0, 0);
}

void SetFont(FontSize f) {
  // loadFont розбирає таблицю гліфів (кілька сотень записів) щоразу, тому лише при зміні
  if (currentFont == (int)f) return;
  Gfx.unloadFont();
  Gfx.loadFont(FONT_DATA[f]);
  currentFont = f;
}

int DrawText(int x, int y, const String &text, Align align, uint16_t color) {
  // Лише колір тексту без фону: згладжені краї VLW змішуються з тим, що вже намальовано
  Gfx.setTextColor(color);
  Gfx.setTextDatum(align == LEFT ? TL_DATUM : align == CENTER ? TC_DATUM : TR_DATUM);
  return Gfx.drawString(text, x, y);
}

int TextWidth(const String &text) {
  return Gfx.textWidth(text);
}

int FontHeight() {
  return Gfx.fontHeight();
}

void DrawPanel(int x, int y, int w, int h) {
  Gfx.fillRoundRect(x, y, w, h, 14, Col::Panel);
  Gfx.drawRoundRect(x, y, w, h, 14, Col::PanelEdge);
}

void DrawButton(const UiButton &b, const String &label, bool active, FontSize f) {
  Gfx.fillRoundRect(b.x, b.y, b.w, b.h, 10, active ? Col::ButtonOn : Col::Button);
  Gfx.drawRoundRect(b.x, b.y, b.w, b.h, 10, Col::Accent);
  SetFont(f);
  DrawText(b.x + b.w / 2, b.y + (b.h - FontHeight()) / 2, label, CENTER, Col::Text);
}
