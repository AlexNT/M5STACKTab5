// Графік прогнозу на 3 доби (24 точки по 3 години): лінія із заливкою або стовпці.
// Логіка автомасштабу і підписів осі Y з DrawGraph оригіналу (David Bird), малювання в кольорі.
#pragma once
#include <Arduino.h>

// x_pos, y_pos: лівий верхній кут поля графіка; gwidth, gheight: розмір поля.
// Y1Min/Y1Max: межі шкали (при auto_scale беруться з даних). color: колір лінії/стовпців.
void DrawGraph(int x_pos, int y_pos, int gwidth, int gheight, float Y1Min, float Y1Max,
               const String &title, const float DataArray[], int readings,
               bool auto_scale, bool barchart_mode, uint16_t color);
