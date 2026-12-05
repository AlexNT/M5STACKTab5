// Верхній рядок, спільний для всіх екранів: заголовок, кнопки переходу між екранами,
// дата і час, рівень WiFi, батарея. Кнопки тут, а не на кожному екрані окремо, щоб
// перемикання працювало однаково звідусіль.
#pragma once
#include <Arduino.h>

#include "gfx.h"

constexpr int STATUS_BAR_H = 64;

// Екрани застосунку. Перелік тут, бо кнопки верхнього рядка ведуть саме на них.
enum ScreenId { SCR_NONE = -1, SCR_WEATHER = 0, SCR_ALERTS, SCR_WIFI, SCR_TIME, SCR_REGION, SCR_DEYE };

// Малює рядок. current: який екран відкритий (його кнопка підсвічується, а кнопка
// «Тривоги» на екрані тривог стає «Погода»).
void DrawStatusBar(const String &title, ScreenId current);
// Якщо дотик (x, y) влучив у кнопку рядка, повертає екран, на який треба перейти
ScreenId StatusBarHit(int x, int y, ScreenId current);
