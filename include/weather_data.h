// Дані погоди з OpenWeatherMap: поточні умови (/data/2.5/weather) і прогноз на 24 періоди
// по 3 години (/data/2.5/forecast, cnt=24, тобто 3 доби). Розбір JSON перенесений з
// LilyGo-EPD47 (David Bird) без змін логіки.
#pragma once
#include <Arduino.h>

#include "forecast_record.h"

constexpr int max_readings = 24;  // 3 доби по 3 години

extern Forecast_record_type WxConditions[1];
extern Forecast_record_type WxForecast[max_readings];

// Масиви для графіків, заповнює PrepareGraphData()
extern float pressure_readings[max_readings];
extern float temperature_readings[max_readings];
extern float humidity_readings[max_readings];
extern float rain_readings[max_readings];
extern float snow_readings[max_readings];

// true, якщо хоч раз вдалось отримати обидва набори даних
extern bool WeatherValid;
// Коли востаннє оновлено (time_t, 0 = ще ні)
extern time_t WeatherUpdatedAt;

// Запитує поточну погоду і прогноз (потрібен WiFi). true, якщо обидва запити вдались.
bool FetchWeather();
// Заповнює масиви для графіків з WxForecast (з переведенням в імперські одиниці, якщо треба)
void PrepareGraphData();
// Сума елементів 0..readings-1
float SumOfPrecip(const float DataArray[], int readings);
// "21:12" або "09:12pm" залежно від Units, далі дата
String ConvertUnixTime(int unix_time);
// Перша літера велика: ASCII або українська кирилиця (2 байти UTF-8)
String TitleCase(String text);
