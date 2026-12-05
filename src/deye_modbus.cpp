// Modbus TCP клієнт до шлюзу TelegramBot. Опис у include/deye_modbus.h.
//
// Кадр Modbus TCP: MBAP (transaction 2 байти, protocol 0, length 2 байти, unit 1 байт)
// + PDU (функція 0x03, адреса 2 байти, кількість 2 байти). Відповідь: MBAP + 0x03 +
// кількість байт + дані big-endian. Помилка: функція | 0x80 і код винятку.
// Шлюз обслуговує одне з'єднання за раз і чекає повний запит не довше 200 мс, тому
// запит відправляється одним write.

#include "deye_modbus.h"

#include <NetworkClient.h>
#include <esp_heap_caps.h>

#include "net_wifi.h"
#include "owm_credentials.h"

static DeyeData live = {};        // знімок для екрана (лише головний цикл)
static DeyeData staged = {};      // знімок задачі
static volatile bool stagedReady = false;
static portMUX_TYPE spin = portMUX_INITIALIZER_UNLOCKED;
static char errBuf[64] = "";
static String lastError;

// Шлюз відповідає повільно: з ПК 03.12.2026 кожна відповідь приходила через 2,1-3,1 с (його
// loop() зайнятий Telegram і RS485), а перша після підключення могла не прийти взагалі до наступного
// запиту. Тому таймаут 6 с, і кадри читаються по довжині з MBAP: запізнілу відповідь на попередній
// запит (інший transaction id) пропускаємо і чекаємо свою, а не вважаємо «невірною».
static constexpr uint32_t REPLY_TIMEOUT_MS = 6000;

// Читає рівно n байт або повертає false (таймаут / з'єднання закрито)
static bool ReadExact(NetworkClient &c, uint8_t *buf, size_t n, uint32_t deadline, const char *&err) {
  size_t have = 0;
  while (have < n) {
    if ((int32_t)(millis() - deadline) > 0) { err = "таймаут відповіді (6 с)"; return false; }
    int a = c.available();
    if (a > 0) {
      int r = c.read(buf + have, min((size_t)a, n - have));
      if (r > 0) have += r;
    } else {
      if (!c.connected()) { err = "шлюз закрив з'єднання"; return false; }
      delay(5);
    }
  }
  return true;
}

// Читає qty регістрів з адреси addr. true при успіху. err: короткий опис помилки для лога й екрана.
static bool ReadHolding(NetworkClient &c, uint16_t addr, uint16_t qty, uint16_t *out, const char *&err) {
  static uint16_t tid = 0;
  tid++;
  uint8_t req[12] = {(uint8_t)(tid >> 8), (uint8_t)tid, 0, 0, 0, 6, DeyeModbusUnit,
                     0x03, (uint8_t)(addr >> 8), (uint8_t)addr, (uint8_t)(qty >> 8), (uint8_t)qty};
  if (c.write(req, sizeof(req)) != sizeof(req)) { err = "запит не відправлено"; return false; }

  uint32_t deadline = millis() + REPLY_TIMEOUT_MS;
  uint8_t hdr[7], pdu[2 + 128];
  while (true) {
    if (!ReadExact(c, hdr, 7, deadline, err)) return false;
    uint16_t rtid = (hdr[0] << 8) | hdr[1];
    uint16_t len = (hdr[4] << 8) | hdr[5];  // unit id + PDU
    if (len < 2 || len - 1 > sizeof(pdu)) { err = "невірна довжина кадру"; return false; }
    if (!ReadExact(c, pdu, len - 1, deadline, err)) return false;
    if (rtid != tid) {
      Serial.printf("[DEYE] пропущено запізнілу відповідь tid=%u (чекаю %u)\n", rtid, tid);
      continue;
    }
    if (pdu[0] & 0x80) {
      static char ex[40];
      snprintf(ex, sizeof(ex), "виняток Modbus %u (адреса %u)", pdu[1], addr);
      err = ex;
      return false;
    }
    if (pdu[0] != 0x03 || pdu[1] != qty * 2 || len - 1 < 2 + qty * 2) { err = "невірна відповідь"; return false; }
    for (uint16_t i = 0; i < qty; i++) out[i] = (uint16_t(pdu[2 + i * 2]) << 8) | pdu[3 + i * 2];
    return true;
  }
}
// Розбір блоку 150..196 за картою TelegramBot (адреса - 150 = індекс)
static void ParseMain(const uint16_t *r, DeyeData &d) {
  auto u = [&](int a) { return (float)r[a - 150]; };
  auto s = [&](int a) { return (float)(int16_t)r[a - 150]; };
  d.gridVoltA = u(150) * 0.1f;
  d.gridVoltB = u(151) * 0.1f;
  d.loadVoltA = u(157) * 0.1f;
  d.loadVoltB = u(158) * 0.1f;
  d.gridCurrentA = s(160) * 0.01f;
  d.genPowerW = s(166);
  d.gridPowerW = s(169);
  d.inverterPowerW = s(175);
  d.loadPowerA = s(176);
  d.loadPowerB = s(177);
  d.loadPowerW = s(178);
  d.loadCurrA = s(179) * 0.01f;
  d.loadCurrB = s(180) * 0.01f;
  d.genVoltage = u(181) * 0.1f;
  d.battTempC = (u(182) - 1000) * 0.1f;
  d.battVoltage = u(183) * 0.01f;
  d.battSoc = u(184);
  d.pvTotalW = 0;
  for (int i = 0; i < 4; i++) { d.pvPowerW[i] = u(186 + i); d.pvTotalW += d.pvPowerW[i]; }
  d.battPowerW = s(190);
  d.battCurrentA = s(191) * 0.01f;
  d.freqHz = u(193) * 0.01f;
  d.gridRelayOn = r[194 - 150] != 0;
  d.genRelay = r[195 - 150] & 0x0F;
  d.genFreqHz = u(196) * 0.01f;
}

static void SetError(const char *e) {
  portENTER_CRITICAL(&spin);
  strncpy(errBuf, e, sizeof(errBuf) - 1);
  errBuf[sizeof(errBuf) - 1] = 0;
  portEXIT_CRITICAL(&spin);
}

static void DeyeNetTask(void *) {
  NetworkClient c;
  uint16_t mainBlk[47], one;
  while (true) {
    vTaskDelay(pdMS_TO_TICKS(DEYE_POLL_MS));
    if (!WifiConnected()) continue;
    if (!c.connected()) {
      c.stop();
      if (!c.connect(DeyeModbusHost, DeyeModbusPort, 3000)) {
        char t[64];
        snprintf(t, sizeof(t), "немає зв'язку з %s:%u", DeyeModbusHost, (unsigned)DeyeModbusPort);
        SetError(t);
        continue;
      }
      c.setNoDelay(true);
    }
    const char *err = nullptr;
    DeyeData d = staged;
    // Кожен запит до шлюзу ~2 с, тому щоциклу лише головний блок 150..196 (47 регістрів, шлюз
    // дозволяє до 64); режим (59), MPPT/фази (18) і PV за день (108) раз на 6 циклів (~30 с).
    static int cycle = 0;
    bool ok = ReadHolding(c, 150, 47, mainBlk, err);
    if (ok) ParseMain(mainBlk, d);
    if (ok && (cycle % 6 == 0 || !d.valid)) {
      if (ok && (ok = ReadHolding(c, 59, 1, &one, err))) d.runState = one;
      if (ok && (ok = ReadHolding(c, 18, 1, &one, err))) { d.mpptCount = one >> 8; d.phaseCount = one & 0xFF; }
      if (ok && (ok = ReadHolding(c, 108, 1, &one, err))) d.pvDailyKWh = one * 0.1f;
    }
    cycle++;
    if (!ok) {
      char t[64];
      snprintf(t, sizeof(t), "Modbus: %s", err ? err : "помилка");
      SetError(t);
      Serial.printf("[DEYE] %s\n", t);
      c.stop();
      continue;
    }
    // Шлюз TelegramBot обслуговує лише одне TCP-з'єднання за раз (modbus_server.cpp): поки воно
    // відкрите, інші клієнти (Home Assistant, ПК) чекають. Тому після кожного циклу з'єднання
    // закривається, і між опитуваннями шлюз вільний.
    c.stop();
    d.valid = true;
    d.okMs = millis();
    // Головний цикл ще не забрав попередній знімок: просто перезаписати (struct дрібний)
    portENTER_CRITICAL(&spin);
    staged = d;
    stagedReady = true;
    errBuf[0] = 0;
    portEXIT_CRITICAL(&spin);
  }
}

void DeyeInit() {
  // Стек у внутрішній SRAM, як і в alarm_net (див. CLAUDE.md, «Пам'ять і задачі»)
  static constexpr uint32_t STACK = 6 * 1024;
  StackType_t *stack = (StackType_t *)heap_caps_malloc(STACK, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  StaticTask_t *tcb = (StaticTask_t *)heap_caps_malloc(sizeof(StaticTask_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!stack || !tcb) {
    Serial.println("[DEYE] немає внутрішньої пам'яті під задачу");
    return;
  }
  xTaskCreateStaticPinnedToCore(DeyeNetTask, "deye_net", STACK, nullptr, 1, stack, tcb, tskNO_AFFINITY);
}

bool DeyeTick() {
  bool changed = false;
  char e[sizeof(errBuf)];
  portENTER_CRITICAL(&spin);
  if (stagedReady) {
    live = staged;  // копія структури без виділення пам'яті, допустимо в критичній секції
    stagedReady = false;
    changed = true;
  }
  memcpy(e, errBuf, sizeof(e));
  portEXIT_CRITICAL(&spin);
  if (lastError != e) { lastError = e; changed = true; }
  return changed;
}

const DeyeData &Deye() { return live; }

bool DeyeOnline() { return live.valid && millis() - live.okMs < DEYE_OFFLINE_MS; }

const String &DeyeLastError() { return lastError; }
