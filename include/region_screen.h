// Екран вибору свого регіону для сповіщень: область -> район -> громада, на кожному рівні
// можна зупинитись («Вся область», «Весь район»). Вибір зберігається в NVS (Settings.alarmRegionId).
#pragma once
#include <Arduino.h>

#include "status_bar.h"

void RegionScreenEnter();
void DrawRegionScreen();
ScreenId RegionScreenTap(int x, int y);
