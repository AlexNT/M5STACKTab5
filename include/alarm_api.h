// Дані тривог з API ukrainealarm.com (v3). Ключ: UAlarmApiKey в owm_credentials.h.
//
// API жорстко обмежує кількість запитів на хвилину (відповідь 429). Опитується лише
// /api/v3/alerts, один запит за цикл; інтервал адаптивний (див. AlarmNetTask в alarm_api.cpp).
//
// Стан зберігається по регіонах з include/alarm_map.h (індекс у ALARM_REGIONS):
// бітові маски типів тривог окремо для рівня Red і Yellow.
//
// Запити йдуть в окремій задачі FreeRTOS зі стеком у внутрішній SRAM (TLS + JSON не
// вміщаються в стандартні 8 КБ loop і блокували б інтерфейс на 0,5-2 с). Задача пише в
// проміжні буфери, а AlarmApiTick() у головному циклі переносить готовий результат у
// AlarmRed/AlarmYellow/AlarmSince, тож екран читає їх без блокувань.
#pragma once
#include <Arduino.h>

#include "alarm_map.h"

// Типи тривог, порядок як у enum AlertType зі swagger API. Номер = номер біта в масках.
enum AlarmType : uint8_t {
  AT_UNKNOWN = 0, AT_AIR, AT_ARTILLERY, AT_URBAN_FIGHTS, AT_CHEMICAL, AT_NUCLEAR, AT_INFO, AT_CUSTOM,
  AT_COUNT
};

// Найменший інтервал опитування, 10 с (вибір користувача). Після 429 інтервал росте на 5 с
// до 60 с і повільно повертається вниз після серії успішних запитів. Точний ліміт ключа невідомий.
constexpr uint32_t ALARM_STATUS_POLL_MS = 10000;
constexpr uint32_t ALARM_BACKOFF_MS = 60000;      // пауза після помилки мережі (або 429 без вказаного часу)

// Маски активних тривог регіону i (біт = AlarmType). Red: тривога, Yellow: загроза/попередження.
// Масиви на ALARM_REGION_COUNT елементів у PSRAM (виділяє AlarmApiInit), щоб не забирати
// внутрішню SRAM, якої потребують стеки задач і mbedTLS.
extern uint8_t *AlarmRed;
extern uint8_t *AlarmYellow;
// Коли почалась найраніша активна тривога регіону (UTC, time_t), 0 якщо тривоги немає
extern time_t *AlarmSince;

// Будує індекс id -> регіон, виділяє буфери і запускає задачу опитування. Один раз при старті.
void AlarmApiInit();
// Забирає результат задачі, якщо він готовий. true, якщо дані змінились (перемалювати карту).
bool AlarmApiTick();
// Призупинити опитування (на екрані WiFi, поки йде пошук мереж і перепідключення)
void AlarmApiPause(bool pause);
// true, якщо дані хоч раз отримано і останнє успішне оновлення не старше 2 хв
bool AlarmDataFresh();
// Час останнього успішного оновлення повного списку (time_t, 0 = ще не було)
time_t AlarmLastUpdate();
// Текст останньої помилки для екрана ("" = все добре)
const String &AlarmLastError();
// Індекс регіону за id API, -1 якщо немає
int AlarmRegionIndex(uint16_t id);
