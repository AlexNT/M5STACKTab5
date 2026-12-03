// Стан тривоги у вибраному користувачем регіоні (область, район або громада, Settings.alarmRegionId).
// Тривога «стосується» регіону, якщо вона оголошена в ньому самому, в будь-якому з його
// батьків (район, область) або в будь-якій його частині (район області, громада району).
#pragma once
#include <Arduino.h>

struct MyAlarmState {
  bool    valid;      // регіон вибрано і він є в alarm_map.h
  bool    red;        // є тривога рівня Red (крім INFO)
  bool    yellow;     // є лише загроза рівня Yellow
  uint8_t redTypes;   // маска типів Red (біти AlarmType)
  uint8_t yellowTypes;
  time_t  since;      // найраніший початок серед тривог, що стосуються регіону
};

MyAlarmState GetMyAlarm();
// Назва вибраного регіону для екрана ("" якщо не вибрано)
String MyRegionName();
// Скорочена назва регіону: без «територіальна громада», «область» і подібного
String ShortRegionName(const char *name);
