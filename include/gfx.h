// Спільна поверхня малювання і палітра для всіх екранів.
//
// Усе малюється в один кадровий буфер Gfx (M5Canvas 1280x720, 16 біт, у PSRAM, ~1,8 МБ),
// а потім одним викликом GfxPush() копіюється на дисплей. Так екран не блимає під час
// перемальовування: на e-paper це робив сам драйвер, тут потрібен окремий буфер.
//
// Шрифти: DejaVu Sans Bold у форматі VLW (include/fonts, генератор tools/gen_vlw_fonts.py),
// бо вбудовані шрифти M5GFX не мають українських літер у потрібних розмірах.
#pragma once
#include <M5Unified.h>

constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 720;

extern M5Canvas Gfx;

// RGB888 -> RGB565 на етапі компіляції (5 біт червоного, 6 зеленого, 5 синього)
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// Палітра темної теми
namespace Col {
constexpr uint16_t Bg        = rgb(10, 14, 24);    // фон екрана, майже чорний синій
constexpr uint16_t Panel     = rgb(24, 30, 46);    // фон карток
constexpr uint16_t PanelEdge = rgb(52, 62, 88);    // рамки карток
constexpr uint16_t TopBar    = rgb(18, 24, 38);    // верхній рядок
constexpr uint16_t Text      = rgb(255, 255, 255);
constexpr uint16_t TextDim   = rgb(150, 160, 180); // другорядний текст
constexpr uint16_t Accent    = rgb(60, 170, 250);  // акцент
constexpr uint16_t Warm      = rgb(255, 145, 60);  // помаранчевий: температура
constexpr uint16_t Sun       = rgb(255, 210, 0);   // жовтий: сонце
constexpr uint16_t Cloud     = rgb(205, 212, 225); // світло-сірий хмар
constexpr uint16_t CloudDark = rgb(120, 128, 145); // темно-сірий хмар (гроза, туман)
constexpr uint16_t Rain      = rgb(80, 150, 255);  // блакитний: дощ, опади
constexpr uint16_t Snow      = rgb(225, 240, 255); // білуватий: сніг
constexpr uint16_t Bolt      = rgb(255, 235, 60);  // блискавка
constexpr uint16_t Humid     = rgb(40, 200, 210);  // бірюзовий: вологість
constexpr uint16_t Press     = rgb(180, 150, 255); // бузковий: тиск
constexpr uint16_t Grid      = rgb(50, 58, 80);    // сітка графіків
constexpr uint16_t Good      = rgb(40, 170, 90);   // зелений: немає тривоги
constexpr uint16_t Alert     = rgb(225, 40, 40);   // червоний: тривога
constexpr uint16_t Partial   = rgb(255, 140, 0);   // помаранчевий: часткова тривога
constexpr uint16_t NoData    = rgb(80, 86, 100);   // сірий: немає даних
constexpr uint16_t Button    = rgb(38, 56, 84);    // фон кнопки
constexpr uint16_t ButtonOn  = rgb(30, 120, 200);  // активна або вибрана кнопка
}

// Розміри шрифтів, пікселі. F96 містить лише цифри і знаки . , - + : % °
enum FontSize { F18, F24, F32, F48, F96 };

// Вирівнювання для DrawText, по x; по y координата завжди верх рядка
enum Align { LEFT, CENTER, RIGHT };

// Створює кадровий буфер, вмикає дисплей, ставить орієнтацію і яскравість
bool GfxInit();
// Копіює кадровий буфер на дисплей
void GfxPush();
// Вибирає шрифт (перезавантажує лише коли він змінився)
void SetFont(FontSize f);
// Текст у поточному шрифті. Повертає ширину намальованого тексту в пікселях.
int DrawText(int x, int y, const String &text, Align align, uint16_t color);
// Ширина тексту в поточному шрифті
int TextWidth(const String &text);
// Висота рядка поточного шрифту
int FontHeight();

// Картка: заокруглений прямокутник з рамкою, фон для секцій екрана
void DrawPanel(int x, int y, int w, int h);

// Кнопка на екрані. Прямокутник зберігається, щоб потім перевіряти дотик тим самим
// прямокутником, в якому кнопку намальовано (одне джерело координат).
struct UiButton {
  int16_t x, y, w, h;
  bool Hit(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
// Малює кнопку з підписом по центру. active підсвічує (вибраний пункт, увімкнений режим).
void DrawButton(const UiButton &b, const String &label, bool active = false, FontSize f = F24);
