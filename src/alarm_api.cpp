// Опитування API ukrainealarm.com. Опис у include/alarm_api.h.
//
// Формат відповідей перевірено запитами з ключем користувача (02.12.2026):
//   GET /api/v3/alerts/status -> {"lastActionIndex":639318422768087203}  (64-бітне число)
//   GET /api/v3/alerts        -> [ {"regionId":"353","regionType":"Community","regionName":...,
//        "activeAlerts":[ {"regionId":"353","type":"AIR","lastUpdate":"...",
//          "activeAlertLevels":[ {"alertLevel":"Yellow","reason":"","createdAt":"2026-09-17T10:06:09.751296Z"} ] } ] }, ... ]
// Заголовок авторизації: "Authorization: <ключ>" без префікса. Cloudflare перед API пропускає
// User-Agent ESP32 (перевірено curl з "ESP32HTTPClient"), Python urllib відхиляє.
//
// Потоки: задача AlarmNetTask робить запити і заповнює staging-буфери; головний цикл у
// AlarmApiTick забирає їх під спін-локом (memcpy ~16 КБ, мікросекунди). Задача сама нічого
// не малює і не пише в NVS.

#include "alarm_api.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <esp_heap_caps.h>

#include "net_wifi.h"
#include "owm_credentials.h"

uint8_t *AlarmRed = nullptr;
uint8_t *AlarmYellow = nullptr;
time_t  *AlarmSince = nullptr;

// Буфери задачі (PSRAM): заповнюються під час розбору, у головний цикл копіюються готовими
static uint8_t *stRed = nullptr, *stYellow = nullptr;
static time_t  *stSince = nullptr;

static uint16_t sortedIdx[ALARM_REGION_COUNT];  // індекси регіонів, відсортовані за id (3,2 КБ)

// Спільний стан задачі й головного циклу, лише під spin
static portMUX_TYPE spin = portMUX_INITIALIZER_UNLOCKED;
static volatile bool resultReady = false;  // задача поклала новий список у st*
static volatile bool paused = false;
static volatile uint32_t lastOkMs = 0;      // остання успішна відповідь (будь-який запит)
static volatile bool haveData = false;
static volatile time_t lastUpdate = 0;
static char errBuf[64] = "";                // текст помилки від задачі
static String lastError;                    // копія для екрана (лише головний цикл)

static const char *API_HOST = "https://api.ukrainealarm.com/api/v3/";

int AlarmRegionIndex(uint16_t id) {
  int lo = 0, hi = ALARM_REGION_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint16_t v = ALARM_REGIONS[sortedIdx[mid]].id;
    if (v == id) return sortedIdx[mid];
    if (v < id) lo = mid + 1; else hi = mid - 1;
  }
  return -1;
}

static int TypeFromString(const char *s) {
  static const char *names[AT_COUNT] = {"UNKNOWN", "AIR", "ARTILLERY", "URBAN_FIGHTS", "CHEMICAL", "NUCLEAR", "INFO", "CUSTOM"};
  if (!s) return AT_UNKNOWN;
  for (int i = 0; i < AT_COUNT; i++) if (strcmp(s, names[i]) == 0) return i;
  return AT_UNKNOWN;  // новий тип, якого немає в swagger: показується як невідомий
}

// "2026-09-17T10:06:09.751296Z" -> time_t UTC. Дні від 1970 за алгоритмом days_from_civil
// (Говард Хіннант), без mktime, бо mktime застосовує місцевий часовий пояс.
static time_t ParseIsoUtc(const char *s) {
  int y, mo, d, h, mi, se;
  if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
  y -= mo <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = (long)era * 146097 + doe - 719468;
  return (time_t)days * 86400 + h * 3600 + mi * 60 + se;
}

static void SetError(const char *text) {
  portENTER_CRITICAL(&spin);
  strncpy(errBuf, text, sizeof(errBuf) - 1);
  errBuf[sizeof(errBuf) - 1] = 0;
  portEXIT_CRITICAL(&spin);
  if (*text) Serial.printf("[ALARM] %s\n", text);
}

// Скільки чекати після 429, мс (0 = невідомо, тоді ALARM_BACKOFF_MS). Сервер пише в тілі
// відповіді «Please wait 9 seconds and try again» (перевірено curl 02.12.2026); число береться звідти.
static uint32_t retryAfterMs = 0;

// GET запит до API. code: HTTP-код або від'ємна помилка клієнта.
static bool ApiGet(NetworkClientSecure &tls, const char *path, String &body, int &code) {
  HTTPClient http;
  http.begin(tls, String(API_HOST) + path);
  http.setTimeout(10000);
  http.setUserAgent("ESP32HTTPClient");
  http.addHeader("Authorization", UAlarmApiKey);
  code = http.GET();
  bool ok = code == HTTP_CODE_OK;
  if (ok) body = http.getString();  // getString сам розбирає chunked-відповідь
  if (code == 429) {
    String msg = http.getString();
    int p = msg.indexOf("wait ");
    int sec = p >= 0 ? msg.substring(p + 5).toInt() : 0;
    retryAfterMs = (sec > 0 && sec <= 120) ? (sec + 1) * 1000UL : 0;
  }
  http.end();
  return ok;
}

static void HttpError(int code) {
  char t[64];
  if (code == 401 || code == 403) snprintf(t, sizeof(t), "API: ключ відхилено (%d)", code);
  else if (code == 429) snprintf(t, sizeof(t), "API: забагато запитів, пауза");
  else if (code < 0) snprintf(t, sizeof(t), "API: немає з'єднання");
  else snprintf(t, sizeof(t), "API: HTTP %d", code);
  SetError(t);
}

// Повний список активних тривог -> st*-буфери. true при успіху.
static bool FetchAlerts(NetworkClientSecure &tls, bool &got429) {
  String body;
  int code;
  got429 = false;
  if (!ApiGet(tls, "alerts", body, code)) { got429 = code == 429; HttpError(code); return false; }

  // Фільтр: з кожного регіону лише id і для кожної тривоги тип, рівні й час початку
  StaticJsonDocument<256> filter;
  filter[0]["regionId"] = true;
  filter[0]["activeAlerts"][0]["type"] = true;
  filter[0]["activeAlerts"][0]["activeAlertLevels"][0]["alertLevel"] = true;
  filter[0]["activeAlerts"][0]["activeAlertLevels"][0]["createdAt"] = true;
  // Розмір документа з запасом на кілька сотень регіонів; великий блок malloc бере з PSRAM
  DynamicJsonDocument doc(body.length() + 32768);
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) {
    char t[64];
    snprintf(t, sizeof(t), "API: JSON %s", err.c_str());
    SetError(t);
    return false;
  }

  // Поки головний цикл не забрав попередній результат, буфери не чіпати
  while (resultReady) vTaskDelay(pdMS_TO_TICKS(50));
  memset(stRed, 0, ALARM_REGION_COUNT);
  memset(stYellow, 0, ALARM_REGION_COUNT);
  memset(stSince, 0, ALARM_REGION_COUNT * sizeof(time_t));
  int unknownRegions = 0;
  for (JsonObject reg : doc.as<JsonArray>()) {
    int idx = AlarmRegionIndex((uint16_t)atoi(reg["regionId"] | "0"));
    if (idx < 0) { unknownRegions++; continue; }  // регіон, якого не було на час генерації карти
    for (JsonObject a : reg["activeAlerts"].as<JsonArray>()) {
      int t = TypeFromString(a["type"]);
      for (JsonObject lv : a["activeAlertLevels"].as<JsonArray>()) {
        const char *level = lv["alertLevel"] | "Red";
        if (strcmp(level, "Yellow") == 0) stYellow[idx] |= 1 << t;
        else stRed[idx] |= 1 << t;  // Red і будь-який невідомий рівень вважаються тривогою
        time_t c = ParseIsoUtc(lv["createdAt"]);
        if (c && (stSince[idx] == 0 || c < stSince[idx])) stSince[idx] = c;
      }
    }
  }
  if (unknownRegions) Serial.printf("[ALARM] %d регіонів без запису в alarm_map.h (оновити tools/gen_alarm_map.py)\n", unknownRegions);
  Serial.printf("[ALARM] список отримано, регіонів з тривогами %d\n", (int)doc.size());
  portENTER_CRITICAL(&spin);
  resultReady = true;
  haveData = true;
  lastUpdate = time(nullptr);
  lastOkMs = millis();
  errBuf[0] = 0;
  portEXIT_CRITICAL(&spin);
  return true;
}

// Задача опитування.
//
// Чому без /alerts/status: номер lastActionIndex змінюється при будь-якій зміні в будь-якій
// з ~1600 громад, тобто в активний час майже на кожній перевірці. Тоді схема «статус, потім
// список» давала два запити за цикл (~12 на хвилину при циклі 10 с), і сервер відповідав 429
// (лог користувача 03.12.2026). Тепер один запит /alerts за цикл.
//
// Інтервал адаптивний: старт ALARM_STATUS_POLL_MS (10 с, вибір користувача); після кожної 429
// він зростає на 5 с (до 60 с), після 20 успішних запитів поспіль зменшується на 2 с, але не
// нижче 10 с. Так станція сама знаходить частоту, яку дозволяє ліміт ключа.
static void AlarmNetTask(void *) {
  NetworkClientSecure tls;
  // Сертифікат сервера не перевіряється: у прошивці немає набору кореневих сертифікатів.
  // Наслідок: ключ API можна перехопити підміною сервера в мережі (MITM).
  tls.setInsecure();
  uint32_t interval = ALARM_STATUS_POLL_MS;
  int okStreak = 0;
  while (true) {
    if (paused || !WifiConnected()) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    bool got429 = false;
    bool ok = FetchAlerts(tls, got429);
    uint32_t wait = interval;
    if (ok) {
      if (++okStreak >= 20 && interval > ALARM_STATUS_POLL_MS) {
        interval = max(ALARM_STATUS_POLL_MS, interval - 2000);
        okStreak = 0;
        Serial.printf("[ALARM] інтервал опитування %u с\n", (unsigned)(interval / 1000));
      }
    } else {
      okStreak = 0;
      if (got429) {
        interval = min<uint32_t>(interval + 5000, 60000);
        Serial.printf("[ALARM] 429: сервер просить чекати %u с, новий інтервал %u с\n",
                      (unsigned)(retryAfterMs / 1000), (unsigned)(interval / 1000));
        wait = max(interval, retryAfterMs);
      } else {
        wait = ALARM_BACKOFF_MS;
      }
    }
    retryAfterMs = 0;
    vTaskDelay(pdMS_TO_TICKS(wait));
  }
}

void AlarmApiInit() {
  for (uint16_t i = 0; i < ALARM_REGION_COUNT; i++) sortedIdx[i] = i;
  std::sort(sortedIdx, sortedIdx + ALARM_REGION_COUNT,
            [](uint16_t a, uint16_t b) { return ALARM_REGIONS[a].id < ALARM_REGIONS[b].id; });

  auto ps = [](size_t n) { return heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); };
  AlarmRed    = (uint8_t *)ps(ALARM_REGION_COUNT);
  AlarmYellow = (uint8_t *)ps(ALARM_REGION_COUNT);
  AlarmSince  = (time_t *)ps(ALARM_REGION_COUNT * sizeof(time_t));
  stRed       = (uint8_t *)ps(ALARM_REGION_COUNT);
  stYellow    = (uint8_t *)ps(ALARM_REGION_COUNT);
  stSince     = (time_t *)ps(ALARM_REGION_COUNT * sizeof(time_t));
  if (!AlarmRed || !AlarmYellow || !AlarmSince || !stRed || !stYellow || !stSince) {
    Serial.println("[ALARM] немає PSRAM під буфери, опитування вимкнено");
    return;
  }

  // Стек задачі явно у внутрішній SRAM: з дозволеним FREERTOS_TASK_CREATE_ALLOW_EXT_MEM
  // звичайний xTaskCreate може дати стек у PSRAM, а TLS і драйвер WiFi з таким стеком
  // ризиковані. 12 КБ: TLS-рукостискання mbedTLS ~6-8 КБ стеку плюс розбір JSON.
  static constexpr uint32_t STACK = 12 * 1024;
  StackType_t *stack = (StackType_t *)heap_caps_malloc(STACK, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  StaticTask_t *tcb = (StaticTask_t *)heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!stack || !tcb) {
    Serial.println("[ALARM] немає внутрішньої пам'яті під задачу, опитування вимкнено");
    return;
  }
  xTaskCreateStaticPinnedToCore(AlarmNetTask, "alarm_net", STACK, nullptr, 1, stack, tcb, tskNO_AFFINITY);
  Serial.printf("[ALARM] задача запущена, вільно внутрішньої SRAM %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

bool AlarmApiTick() {
  if (!stRed) return false;
  bool changed = false;
  // Без блокування: поки resultReady == true, задача st*-буфери не чіпає (чекає в FetchAlerts),
  // тож копіювання тут безпечне; бар'єр пам'яті, щоб побачити дані, записані до прапорця
  if (resultReady) {
    __sync_synchronize();
    memcpy(AlarmRed, stRed, ALARM_REGION_COUNT);
    memcpy(AlarmYellow, stYellow, ALARM_REGION_COUNT);
    memcpy(AlarmSince, stSince, ALARM_REGION_COUNT * sizeof(time_t));
    __sync_synchronize();
    resultReady = false;
    changed = true;  // перемалювати навіть без змін масок: оновився час і свіжість даних
  }
  // Текст помилки копіюється під спін-локом у буфер на стеку; String будується вже поза ним
  // (у критичній секції не можна виділяти пам'ять)
  char e[sizeof(errBuf)];
  portENTER_CRITICAL(&spin);
  memcpy(e, errBuf, sizeof(e));
  portEXIT_CRITICAL(&spin);
  if (lastError != e) { lastError = e; changed = true; }
  return changed;
}

void AlarmApiPause(bool pause) { paused = pause; }

bool AlarmDataFresh() {
  return haveData && millis() - lastOkMs < 120000;
}

time_t AlarmLastUpdate() { return lastUpdate; }

const String &AlarmLastError() { return lastError; }
