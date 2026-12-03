// Векторні значки погоди за кодом іконки OWM ("01d", "10n" і так далі).
// Побудова та сама, що в оригіналі David Bird (хмара з кіл, сонце з променями), але в кольорі.
#pragma once
#include <Arduino.h>

// Масштаб: 1 одиниця сітки значка = scale пікселів
constexpr int ICON_LARGE = 24;  // великий значок поточної погоди: ~200 x 165 px разом із сонцем і місяцем
constexpr int ICON_SMALL = 11;  // значки в смузі прогнозу (~75 px)

// Малює значок з центром у (x, y). bg: колір фону під значком; ним «вирізаються»
// внутрішні частини (серп місяця, контур сонця), як на e-paper вирізалось білим.
void DrawWeatherIcon(int x, int y, const String &iconName, int scale, uint16_t bg);

// Дрібні значки для рядка деталей
void DrawCloudCoverIcon(int x, int y, uint16_t bg);  // три хмаринки
void DrawVisibilityIcon(int x, int y);               // око
