// Українські рядки інтерфейсу. Шрифти DejaVu (include/fonts) містять кирилицю, ° і « ».
// const String має внутрішнє лінкування, тому файл можна підключати в кожному .cpp.
// Масиви оголошені "const char* const", інакше збірка з кількох .cpp падає з "multiple definition".
#pragma once
#include <Arduino.h>

// Температура, вологість, прогноз
const String TXT_FORECAST_VALUES  = "Прогноз на 3 дні";
const String TXT_CONDITIONS       = "Умови";
const String TXT_DAYS             = "(Дні)";
const String TXT_TEMPERATURES     = "Температура";
const String TXT_TEMPERATURE_C    = "Температура (°C)";
const String TXT_TEMPERATURE_F    = "Температура (°F)";
const String TXT_HUMIDITY_PERCENT = "Вологість (%)";

// Тиск
const String TXT_PRESSURE         = "Тиск";
const String TXT_PRESSURE_HPA     = "Тиск (гПа)";
const String TXT_PRESSURE_IN      = "Тиск (дюйм)";
const String TXT_PRESSURE_STEADY  = "Стабільний";
const String TXT_PRESSURE_RISING  = "Зростає";
const String TXT_PRESSURE_FALLING = "Спадає";

// Дощ і сніг
const String TXT_RAINFALL_MM = "Дощ (мм)";
const String TXT_RAINFALL_IN = "Дощ (дюйм)";
const String TXT_SNOWFALL_MM = "Сніг (мм)";
const String TXT_SNOWFALL_IN = "Сніг (дюйм)";
const String TXT_PRECIPITATION_SOON = "Опади";


// Сонце
const String TXT_SUNRISE  = "Схід";
const String TXT_SUNSET   = "Захід";

// Фази Місяця
const String TXT_MOON_NEW             = "Новий";
const String TXT_MOON_WAXING_CRESCENT = "Молодий";
const String TXT_MOON_FIRST_QUARTER   = "1-ша чверть";
const String TXT_MOON_WAXING_GIBBOUS  = "Прибуває";
const String TXT_MOON_FULL            = "Повний";
const String TXT_MOON_WANING_GIBBOUS  = "Спадає";
const String TXT_MOON_THIRD_QUARTER   = "3-тя чверть";
const String TXT_MOON_WANING_CRESCENT = "Старий";

// Живлення, WiFi
const String TXT_POWER  = "Живлення";
const String TXT_WIFI   = "WiFi";
const String TXT_UPDATED = "Оновлено:";


// Вітер
const String TXT_WIND_SPEED_DIRECTION = "Швидкість/напрямок вітру";
// Сторони світу латиницею (N/E/S/W), як в англійській версії
const String TXT_N   = "N";
const String TXT_NNE = "NNE";
const String TXT_NE  = "NE";
const String TXT_ENE = "ENE";
const String TXT_E   = "E";
const String TXT_ESE = "ESE";
const String TXT_SE  = "SE";
const String TXT_SSE = "SSE";
const String TXT_S   = "S";
const String TXT_SSW = "SSW";
const String TXT_SW  = "SW";
const String TXT_WSW = "WSW";
const String TXT_W   = "W";
const String TXT_WNW = "WNW";
const String TXT_NW  = "NW";
const String TXT_NNW = "NNW";

// Одиниці
const String TXT_UNIT_MPS = "м/с";
const String TXT_UNIT_MPH = "миль/год";
const String TXT_UNIT_MM  = "мм";
const String TXT_UNIT_IN  = "дюйм";
const String TXT_UNIT_M   = "м";     // видимість, метри
const String TXT_UNIT_HPA = "гПа";
const String TXT_UNIT_V   = "В";
const String TXT_UNIT_A   = "А";     // струм АКБ у верхньому рядку
const String TXT_UNIT_DAY = "д";     // вісь x графіків: 0д 1д 2д

// Дні тижня (tm_wday, з неділі)
const char* const weekday_D[] = { "Нд", "Пн", "Вт", "Ср", "Чт", "Пт", "Сб" };

// Місяці
const char* const month_M[] = { "січ", "лют", "бер", "кві", "тра", "чер", "лип", "сер", "вер", "жов", "лис", "гру" };

// Символів у рядку опису погоди на e-paper; на Tab5 перенесення йде за шириною в пікселях, константа не використовується
#define TXT_LINE_WIDTH 26

// Екран карти тривог
const String TXT_ALERTS_TITLE          = "ТРИВОГИ";
const String TXT_SWITCH_TO_ALERTS      = "Тривоги";   // кнопка на екрані погоди
const String TXT_SWITCH_TO_WEATHER     = "Погода";    // кнопка на екрані тривог
const String TXT_ALERTS_NODATA         = "НЕМАЄ ДАНИХ";

// Додано для Tab5: кольоровий екран, WiFi і час налаштовуються на самому пристрої
const String TXT_APP_NAME          = "Метеостанція";
const String TXT_STARTING          = "Запуск...";
const String TXT_LAST_CRASH        = "Попередній запуск завершився збоєм:";
const String TXT_WEATHER_LOADING   = "Завантаження погоди...";
const String TXT_HUMIDITY          = "вологість";
const String TXT_FEELS_LIKE        = "відчувається як";
const String TXT_NO_WEATHER        = "Немає даних погоди";
const String TXT_NO_WEATHER_HINT   = "Перевірте WiFi і ключ OpenWeatherMap. Дотик до екрана повторює запит.";
const String TXT_TIME_BUTTON       = "Час";
const String TXT_CANCEL            = "Скасувати";

// Карта тривог (API ukrainealarm.com); назви типів відповідають enum AlertType зі swagger
const String TXT_AT_UNKNOWN        = "Невідома";
const String TXT_AT_AIR            = "Повітряна";
const String TXT_AT_ARTILLERY      = "Артобстріл";
const String TXT_AT_URBAN          = "Вуличні бої";
const String TXT_AT_CHEMICAL       = "Хімічна";
const String TXT_AT_NUCLEAR        = "Радіаційна";
const String TXT_AT_INFO           = "Інформація";
const String TXT_AT_CUSTOM         = "Інша";
const String TXT_AT_THREAT         = "Загроза (Yellow)";
const String TXT_MY_REGION         = "Мій регіон";
const String TXT_REGION_NOT_SET    = "не вибрано";
const String TXT_ALARM_ON          = "ТРИВОГА";
const String TXT_ALARM_THREAT      = "ЗАГРОЗА";
const String TXT_ALARM_OFF         = "Тихо";
const String TXT_SINCE             = "з";
const String TXT_HOURS_SHORT       = "год";
const String TXT_MIN_SHORT         = "хв";
const String TXT_CNT_STATES        = "областей:";
const String TXT_CNT_DISTRICTS     = "районів:";
const String TXT_CNT_COMMUNITIES   = "громад:";
const String TXT_CHANGE_REGION     = "Змінити регіон";
const String TXT_SOUND_ON          = "Звук увімк.";
const String TXT_SOUND_OFF         = "Звук вимк.";
const String TXT_SOUND_TEST        = "Тест";
const String TXT_REGION_TITLE      = "Мій регіон";
const String TXT_BACK              = "Назад";
const String TXT_CHOOSE_STATE      = "Виберіть область";
const String TXT_WHOLE_STATE       = "Вся область";
const String TXT_WHOLE_DISTRICT    = "Весь район";

// Екран WiFi
const String TXT_WIFI_TITLE        = "Підключення WiFi";
const String TXT_WIFI_NETWORKS     = "Доступні мережі";
const String TXT_WIFI_SCANNING     = "Пошук мереж...";
const String TXT_WIFI_SCAN_FAILED  = "Пошук не вдався";
const String TXT_WIFI_NONE_FOUND   = "Мереж не знайдено";
const String TXT_WIFI_RESCAN       = "Оновити";
const String TXT_WIFI_CONNECTED    = "Підключено:";
const String TXT_WIFI_NOT_CONNECTED = "Немає підключення до WiFi";
const String TXT_WIFI_NETWORK      = "Мережа:";
const String TXT_WIFI_PASSWORD     = "пароль";
const String TXT_WIFI_SHOW         = "Показати";
const String TXT_WIFI_HIDE         = "Сховати";
const String TXT_WIFI_CONNECT      = "Підключити";
const String TXT_WIFI_CONNECTING   = "Підключення до";
const String TXT_WIFI_FAILED       = "Не вдалось підключитись. Перевірте пароль.";
const String TXT_KB_SPACE          = "пробіл";

// Екран часу
const String TXT_TIME_TITLE        = "Час і часовий пояс";
const String TXT_TIMEZONE          = "Часовий пояс";
const String TXT_TIME_NOT_SET      = "час не встановлено";
const String TXT_NTP_LAST          = "остання синхронізація";
const String TXT_NTP_NEVER         = "ще не синхронізовано";
const String TXT_NTP_AUTO_ON       = "Авто NTP: увімк.";
const String TXT_NTP_AUTO_OFF      = "Авто NTP: вимк.";
const String TXT_NTP_SYNC_NOW      = "Синхронізувати";
const String TXT_NTP_SYNCING       = "Синхронізація часу NTP...";
const String TXT_NTP_OK            = "Час синхронізовано";
const String TXT_NTP_FAILED        = "Сервер NTP не відповів";
const String TXT_MANUAL_TIME       = "Встановити вручну";
const String TXT_FIELD_DAY         = "день";
const String TXT_FIELD_MONTH       = "місяць";
const String TXT_FIELD_YEAR        = "рік";
const String TXT_FIELD_HOUR        = "година";
const String TXT_FIELD_MIN         = "хвилина";
const String TXT_SET_TIME          = "Встановити час";
const String TXT_TIME_SET_OK       = "Час встановлено";
const String TXT_MANUAL_NTP_NOTE   = "NTP перезапише час";
const String TXT_TZ_SAVED          = "Пояс збережено";
// Екран інвертора Deye (дані зі шлюзу TelegramBot по Modbus TCP)
const String TXT_DEYE_BUTTON       = "Deye";
const String TXT_DEYE_TITLE        = "Інвертор Deye";
const String TXT_DEYE_FLOW         = "Потоки енергії";
const String TXT_DEYE_PV           = "Сонячні панелі";
const String TXT_DEYE_BATT         = "Акумулятор";
const String TXT_DEYE_LOAD         = "Навантаження (UPS)";
const String TXT_DEYE_GEN          = "Генератор";
const String TXT_DEYE_GRID         = "Мережа";
const String TXT_DEYE_ON_GRID      = "Мережа є";
const String TXT_DEYE_OFF_GRID     = "Немає мережі";
const String TXT_DEYE_INVERTER     = "Інвертор";
const String TXT_DEYE_WAITING      = "Очікування даних від шлюзу...";
const String TXT_DEYE_STANDBY      = "Очікування";
const String TXT_DEYE_SELFCHECK    = "Самоперевірка";
const String TXT_DEYE_NORMAL       = "Норма";
const String TXT_DEYE_ALARM        = "Попередження";
const String TXT_DEYE_FAULT        = "Аварія";
const String TXT_DEYE_UNKNOWN      = "Невідомо";
const String TXT_DEYE_VOLT         = "Напруга";
const String TXT_DEYE_CURR         = "Струм";
const String TXT_DEYE_POWER        = "Потужність";
const String TXT_DEYE_TEMP         = "Температура";
const String TXT_DEYE_CHARGING     = "Заряджається";
const String TXT_DEYE_DISCHARGING  = "Розряджається";
const String TXT_DEYE_IDLE         = "Без заряду і розряду";
const String TXT_DEYE_FREQ         = "Частота";
const String TXT_DEYE_STATE        = "Режим";
const String TXT_DEYE_PV_TODAY     = "PV за сьогодні";
const String TXT_DEYE_TOTAL        = "Разом";
const String TXT_SEC_AGO           = "с тому";
const String TXT_UNIT_W            = "Вт";
const String TXT_UNIT_KW           = "кВт";
const String TXT_UNIT_KWH          = "кВт·год";
const String TXT_UNIT_HZ           = "Гц";