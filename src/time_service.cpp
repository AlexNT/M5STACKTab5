// Годинник: RTC, NTP, ручне встановлення, рядки дати і часу. Опис у include/time_service.h.

#include "time_service.h"

#include <M5Unified.h>
#include <esp_sntp.h>
#include <sys/time.h>

#include "lang_ua.h"
#include "net_wifi.h"
#include "owm_credentials.h"
#include "settings_store.h"

String Date_str = "-- --- ----";
String Time_str = "--:--";
int CurrentHour = 0, CurrentMin = 0, CurrentSec = 0;

static time_t lastNtpSync = 0;

// 1704067200 = 2024-01-01 00:00:00 UTC. Раніше цього годинник вважається не виставленим
// (після повного розряду іоністора RTC стартує з 2000 року).
static const time_t VALID_TIME_MIN = 1704067200;

bool TimeValid() {
  return time(nullptr) >= VALID_TIME_MIN;
}

void TimeApplyTz(const String &tz) {
  setenv("TZ", tz.c_str(), 1);
  tzset();
}

// Записує поточний системний час у RTC (в UTC)
static void WriteRtcFromSystem() {
  if (!M5.Rtc.isEnabled()) return;
  time_t now = time(nullptr);
  struct tm utc;
  gmtime_r(&now, &utc);
  M5.Rtc.setDateTime(&utc);
  Serial.println("Час: записано в RTC");
}

void TimeInit() {
  TimeApplyTz(Settings.tz);
  if (M5.Rtc.isEnabled()) {
    M5.Rtc.setSystemTimeFromRtc();
    Serial.println(TimeValid() ? "Час: взято з RTC" : "Час: RTC не виставлений");
  } else {
    Serial.println("Час: RTC не знайдено");
  }
  UpdateLocalTime();
}

bool TimeNtpSync(uint32_t timeoutMs) {
  if (!WifiConnected()) return false;
  Serial.println("Час: синхронізація NTP з " + String(ntpServer));
  // configTzTime сам ставить TZ; до трьох серверів, опитуються по черзі
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTzTime(Settings.tz.c_str(), ntpServer, "pool.ntp.org", "time.google.com");
  uint32_t start = millis();
  while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED && millis() - start < timeoutMs) delay(100);
  if (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED || !TimeValid()) {
    Serial.println("Час: NTP не відповів");
    return false;
  }
  lastNtpSync = time(nullptr);
  WriteRtcFromSystem();
  UpdateLocalTime();
  Serial.println("Час: NTP синхронізовано, " + Date_str + " " + Time_str);
  return true;
}

void TimeSetManual(const struct tm &local) {
  struct tm t = local;
  t.tm_isdst = -1;  // хай mktime сам визначить літній час за правилами TZ
  time_t epoch = mktime(&t);
  struct timeval tv = {epoch, 0};
  settimeofday(&tv, nullptr);
  WriteRtcFromSystem();
  UpdateLocalTime();
  Serial.println("Час: встановлено вручну " + Date_str + " " + Time_str);
}

void TimeTick() {
  if (!Settings.ntpAuto || !WifiConnected()) return;
  time_t now = time(nullptr);
  bool due = lastNtpSync == 0 || (now - lastNtpSync) >= (time_t)NtpSyncHours * 3600;
  // Невдалу спробу повторювати не частіше разу на 10 хв, щоб не гальмувати інтерфейс
  static uint32_t lastTryMs = 0;
  if (due && (lastTryMs == 0 || millis() - lastTryMs > 600000UL)) {
    lastTryMs = millis();
    TimeNtpSync(5000);
  }
}

time_t TimeLastNtpSync() {
  return lastNtpSync;
}

bool UpdateLocalTime() {
  if (!TimeValid()) return false;
  time_t now = time(nullptr);
  struct tm ti;
  localtime_r(&now, &ti);
  CurrentHour = ti.tm_hour;
  CurrentMin  = ti.tm_min;
  CurrentSec  = ti.tm_sec;
  char buf[64];  // кириличні назви займають 2 байти на літеру
  if (Units == "M") {
    snprintf(buf, sizeof(buf), "%s, %02d %s %04d", weekday_D[ti.tm_wday], ti.tm_mday, month_M[ti.tm_mon], ti.tm_year + 1900);
    Date_str = buf;
    strftime(buf, sizeof(buf), "%H:%M", &ti);
  } else {
    strftime(buf, sizeof(buf), "%a %b-%d-%Y", &ti);
    Date_str = buf;
    strftime(buf, sizeof(buf), "%I:%M %p", &ti);
  }
  Time_str = buf;
  return true;
}
