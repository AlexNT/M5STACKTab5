// Дані інвертора Deye по Modbus TCP від шлюзу з проєкту D:\Projects_Arduino\TelegramBot.
//
// Шлюз (ESP32 з ботом) сам опитує Deye по RS485 і віддає ті самі регістри по Modbus TCP
// (порт 502, лише функція 0x03, до 64 регістрів за запит, адреси без змінної = 0).
// Адреси, масштаби й зміщення взято з його README («Карта регістрів», джерело Modbus_DEYE_V118)
// і src/modbus_client.cpp; тут нічого не додано.
//
// Опитування в окремій задачі deye_net (стек у внутрішній SRAM), раз на DEYE_POLL_MS:
// блок 150..196 одним запитом (атомарно, як і в шлюзі) плюс регістри 18, 59, 108.
#pragma once
#include <Arduino.h>

constexpr uint32_t DEYE_POLL_MS = 5000;
constexpr uint32_t DEYE_OFFLINE_MS = 30000;  // без відповіді довше: «немає зв'язку»

struct DeyeData {
  bool    valid;          // хоч раз прочитано
  uint32_t okMs;          // millis() останнього успішного читання
  // Регістри і масштаби за картою TelegramBot
  uint16_t runState;      // 59: 0 Standby, 1 Self-check, 2 Normal, 3 Alarm, 4 Fault
  uint8_t mpptCount;      // 18, старший байт [MI], не підтверджено для Hybrid
  uint8_t phaseCount;     // 18, молодший байт
  float battTempC;        // 182: (raw-1000)*0.1
  float battVoltage;      // 183: *0.01
  float battSoc;          // 184: %
  float battPowerW;       // 190: S16, мінус заряд, плюс розряд
  float battCurrentA;     // 191: S16 *0.01
  float gridVoltA, gridVoltB;  // 150, 151: *0.1
  float gridCurrentA;     // 160: S16 *0.01
  float gridPowerW;       // 169: S16, плюс купівля з мережі, мінус продаж
  float freqHz;           // 193: *0.01, частота на виході інвертора
  float inverterPowerW;   // 175: S16
  float loadPowerW;       // 178: S16, порт Load (на порталі Deye це «UPS»)
  float loadPowerA, loadPowerB;      // 176, 177
  float loadVoltA, loadVoltB;        // 157, 158: *0.1
  float loadCurrA, loadCurrB;        // 179, 180: S16 *0.01
  float pvDailyKWh;       // 108: *0.1
  bool  gridRelayOn;      // 194: 1 є мережа, 0 немає (0/1 у шлюзі позначено як припущення)
  float pvPowerW[4];      // 186..189
  float pvTotalW;         // сума PV1..PV4
  float genVoltage;       // 181: *0.1
  float genPowerW;        // 166: S16
  float genFreqHz;        // 196: *0.01
  uint16_t genRelay;      // 195, молодші 4 біти
};

// Запускає задачу опитування (виклик один раз при старті)
void DeyeInit();
// Забирає новий знімок, якщо задача його підготувала. true = дані змінились.
bool DeyeTick();
// Поточний знімок (оновлюється лише в DeyeTick, у головному циклі)
const DeyeData &Deye();
// Зв'язок є: останнє успішне читання не старше DEYE_OFFLINE_MS
bool DeyeOnline();
// Текст останньої помилки ("" якщо все добре)
const String &DeyeLastError();
