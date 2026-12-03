// Запит і розбір даних OpenWeatherMap. Опис у include/weather_data.h.
// Код розбору взятий з src/main.cpp проєкту LilyGo-EPD47 (David Bird, 2021); прибрано
// діагностичний вивід кожного поля в Serial, логіка та сама.

#include "weather_data.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "net_wifi.h"
#include "owm_credentials.h"

Forecast_record_type WxConditions[1];
Forecast_record_type WxForecast[max_readings];

float pressure_readings[max_readings]    = {0};
float temperature_readings[max_readings] = {0};
float humidity_readings[max_readings]    = {0};
float rain_readings[max_readings]        = {0};
float snow_readings[max_readings]        = {0};

bool   WeatherValid     = false;
time_t WeatherUpdatedAt = 0;

static float mm_to_inches(float value_mm) { return 0.0393701f * value_mm; }
static float hPa_to_inHg(float value_hPa) { return 0.02953f * value_hPa; }

// В імперських одиницях OWM дає температуру й вітер, а тиск і опади лишаються в гПа і мм.
// Як і в оригіналі, переводиться лише те, що показується текстом (перший період).
static void Convert_Readings_to_Imperial() {
  WxConditions[0].Pressure = hPa_to_inHg(WxConditions[0].Pressure);
  WxForecast[0].Rainfall   = mm_to_inches(WxForecast[0].Rainfall);
  WxForecast[0].Snowfall   = mm_to_inches(WxForecast[0].Snowfall);
}

static bool DecodeWeather(Stream &json, const String &Type) {
  // Відповідь прогнозу на 24 періоди займає ~20 КБ JSON, документ з запасом
  DynamicJsonDocument doc(64 * 1024);
  DeserializationError error = deserializeJson(doc, json);
  if (error) {
    Serial.printf("OWM: deserializeJson() помилка: %s\n", error.c_str());
    return false;
  }
  JsonObject root = doc.as<JsonObject>();
  if (Type == "weather") {
    WxConditions[0].Main0       = root["weather"][0]["main"].as<const char *>();
    WxConditions[0].Forecast0   = root["weather"][0]["description"].as<const char *>();
    WxConditions[0].Icon        = root["weather"][0]["icon"].as<const char *>();
    WxConditions[0].Temperature = root["main"]["temp"].as<float>();
    WxConditions[0].Feelslike   = root["main"]["feels_like"].as<float>();
    WxConditions[0].Pressure    = root["main"]["pressure"].as<float>();
    WxConditions[0].Humidity    = root["main"]["humidity"].as<float>();
    WxConditions[0].Low         = root["main"]["temp_min"].as<float>();
    WxConditions[0].High        = root["main"]["temp_max"].as<float>();
    WxConditions[0].Windspeed   = root["wind"]["speed"].as<float>();
    WxConditions[0].Winddir     = root["wind"]["deg"].as<float>();
    WxConditions[0].Cloudcover  = root["clouds"]["all"].as<int>();  // відсоток хмарності
    WxConditions[0].Visibility  = root["visibility"].as<int>();     // метри
    WxConditions[0].Rainfall    = root["rain"]["1h"].as<float>();
    WxConditions[0].Snowfall    = root["snow"]["1h"].as<float>();
    WxConditions[0].Sunrise     = root["sys"]["sunrise"].as<int>();
    WxConditions[0].Sunset      = root["sys"]["sunset"].as<int>();
    WxConditions[0].Timezone    = root["timezone"].as<int>();
    Serial.printf("OWM: зараз %.1f°, %s\n", WxConditions[0].Temperature, WxConditions[0].Forecast0.c_str());
  }
  if (Type == "forecast") {
    JsonArray list = root["list"];
    for (int r = 0; r < max_readings; r++) {
      WxForecast[r].Dt          = list[r]["dt"].as<int>();
      WxForecast[r].Temperature = list[r]["main"]["temp"].as<float>();
      WxForecast[r].Low         = list[r]["main"]["temp_min"].as<float>();
      WxForecast[r].High        = list[r]["main"]["temp_max"].as<float>();
      WxForecast[r].Pressure    = list[r]["main"]["pressure"].as<float>();
      WxForecast[r].Humidity    = list[r]["main"]["humidity"].as<float>();
      WxForecast[r].Icon        = list[r]["weather"][0]["icon"].as<const char *>();
      WxForecast[r].Pop         = list[r]["pop"].as<float>();  // ймовірність опадів 0..1
      WxForecast[r].Rainfall    = list[r]["rain"]["3h"].as<float>();
      WxForecast[r].Snowfall    = list[r]["snow"]["3h"].as<float>();
      WxForecast[r].Period      = list[r]["dt_txt"].as<const char *>();
    }
    // Тенденція тиску: різниця між поточним періодом і тим, що через 6 годин (індекс 2),
    // з відкиданням змін менше 0,1 гПа
    float pressure_trend = WxForecast[0].Pressure - WxForecast[2].Pressure;
    pressure_trend = ((int)(pressure_trend * 10)) / 10.0f;
    WxConditions[0].Trend = "0";
    if (pressure_trend > 0) WxConditions[0].Trend = "+";
    if (pressure_trend < 0) WxConditions[0].Trend = "-";
    if (Units == "I") Convert_Readings_to_Imperial();
    Serial.println("OWM: прогноз отримано");
  }
  return true;
}

static bool obtainWeatherData(const String &RequestType) {
  const String units = (Units == "M" ? "metric" : "imperial");
  WiFiClient client;
  HTTPClient http;
  String uri = "/data/2.5/" + RequestType + "?q=" + City + "," + Country + "&APPID=" + apikey +
               "&mode=json&units=" + units + "&lang=" + Language;
  if (RequestType != "weather") uri += "&cnt=" + String(max_readings);
  http.begin(client, server, 80, uri);
  http.setTimeout(10000);
  int httpCode = http.GET();
  bool ok = false;
  if (httpCode == HTTP_CODE_OK) {
    ok = DecodeWeather(http.getStream(), RequestType);
  } else {
    // errorToString знає лише від'ємні (клієнтські) коди, тому друкується і сам код
    Serial.printf("OWM: запит '%s' не вдався, HTTP %d %s\n", RequestType.c_str(), httpCode, http.errorToString(httpCode).c_str());
    if (httpCode > 0) Serial.println(http.getString());  // OWM пояснює причину в JSON (ключ, місто)
  }
  http.end();
  return ok;
}

bool FetchWeather() {
  if (!WifiConnected()) return false;
  bool RxWeather = false, RxForecast = false;
  for (int attempt = 0; attempt < 2 && !(RxWeather && RxForecast); attempt++) {
    if (!RxWeather)  RxWeather  = obtainWeatherData("weather");
    if (!RxForecast) RxForecast = obtainWeatherData("forecast");
  }
  if (RxWeather && RxForecast) {
    WeatherValid = true;
    WeatherUpdatedAt = time(nullptr);
    PrepareGraphData();
    return true;
  }
  return false;
}

void PrepareGraphData() {
  for (int r = 0; r < max_readings; r++) {
    bool imp = (Units == "I");
    pressure_readings[r]    = imp ? WxForecast[r].Pressure * 0.02953f   : WxForecast[r].Pressure;
    rain_readings[r]        = imp ? WxForecast[r].Rainfall * 0.0393701f : WxForecast[r].Rainfall;
    snow_readings[r]        = imp ? WxForecast[r].Snowfall * 0.0393701f : WxForecast[r].Snowfall;
    temperature_readings[r] = WxForecast[r].Temperature;
    humidity_readings[r]    = WxForecast[r].Humidity;
  }
}

float SumOfPrecip(const float DataArray[], int readings) {
  // В оригіналі цикл ішов до readings включно і читав за межею масиву; тут до readings-1
  float sum = 0;
  for (int i = 0; i < readings; i++) sum += DataArray[i];
  return sum;
}

String ConvertUnixTime(int unix_time) {
  time_t tm = unix_time;
  struct tm now_tm;
  localtime_r(&tm, &now_tm);
  char output[40];
  if (Units == "M") strftime(output, sizeof(output), "%H:%M %d/%m/%y", &now_tm);
  else              strftime(output, sizeof(output), "%I:%M%P %m/%d/%y", &now_tm);
  return output;
}

String TitleCase(String text) {
  if (text.length() == 0) return text;
  uint8_t c0 = text[0];
  if (c0 < 0x80) {
    String first = text.substring(0, 1);
    first.toUpperCase();
    return first + text.substring(1);
  }
  if (text.length() >= 2) {
    uint8_t c1 = text[1];
    // Кирилиця в UTF-8: а-п = D0 B0..BF, р-я = D1 80..8F; великі А-П = D0 90..9F, Р-Я = D0 A0..AF
    if      (c0 == 0xD0 && c1 >= 0xB0 && c1 <= 0xBF) text.setCharAt(1, c1 - 0x20);
    else if (c0 == 0xD1 && c1 >= 0x80 && c1 <= 0x8F) { text.setCharAt(0, 0xD0); text.setCharAt(1, c1 + 0x20); }
    else if (c0 == 0xD1 && c1 == 0x96) { text.setCharAt(0, 0xD0); text.setCharAt(1, 0x86); }  // і -> І
    else if (c0 == 0xD1 && c1 == 0x97) { text.setCharAt(0, 0xD0); text.setCharAt(1, 0x87); }  // ї -> Ї
    else if (c0 == 0xD1 && c1 == 0x94) { text.setCharAt(0, 0xD0); text.setCharAt(1, 0x84); }  // є -> Є
    else if (c0 == 0xD2 && c1 == 0x91) text.setCharAt(1, 0x90);                               // ґ -> Ґ
  }
  return text;
}
