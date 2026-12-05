// Екран інвертора Deye: схема потоків потужності як «Flow Graph» на порталі Deye
// (сонячні панелі, мережа, інвертор у центрі, АКБ, навантаження, генератор) і картки з деталями.
// Дані з deye_modbus.h; екран лише малює.
#pragma once
#include <Arduino.h>

#include "status_bar.h"

void DrawDeyeScreen();
