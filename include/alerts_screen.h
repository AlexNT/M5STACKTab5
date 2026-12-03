// Екран карти тривог за даними API ukrainealarm.com (alarm_api.h): області, райони й громади
// заливаються кольором типу тривоги, праворуч стан вибраного регіону, кнопки й легенда.
// Опитування API йде в app.cpp на всіх екранах; цей модуль лише малює і обробляє дотики.
#pragma once
#include <Arduino.h>

#include "status_bar.h"

void AlertsEnter();
void DrawAlertsScreen();
ScreenId AlertsTap(int x, int y);
