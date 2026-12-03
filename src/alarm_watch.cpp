// Тривога у вибраному регіоні. Опис у include/alarm_watch.h.

#include "alarm_watch.h"

#include "alarm_api.h"
#include "settings_store.h"

// true, якщо регіон a є регіоном b або лежить усередині нього (b серед предків a)
static bool InsideOrSame(int a, int b) {
  for (int i = a; i >= 0; i = ALARM_REGIONS[i].parent)
    if (i == b) return true;
  return false;
}

MyAlarmState GetMyAlarm() {
  MyAlarmState s = {};
  int me = AlarmRegionIndex(Settings.alarmRegionId);
  if (me < 0 || !AlarmRed) return s;  // AlarmRed == nullptr: PSRAM під буфери не виділилась
  s.valid = true;
  const uint8_t infoMask = 1 << AT_INFO;  // інформаційні повідомлення не вважаються тривогою
  for (int i = 0; i < ALARM_REGION_COUNT; i++) {
    if (!AlarmRed[i] && !AlarmYellow[i]) continue;
    // Регіон i стосується мене: він мій предок (тривога на весь район чи область) або моя частина
    if (!InsideOrSame(me, i) && !InsideOrSame(i, me)) continue;
    s.redTypes |= AlarmRed[i] & ~infoMask;
    s.yellowTypes |= AlarmYellow[i] & ~infoMask;
    if (AlarmSince[i] && (s.since == 0 || AlarmSince[i] < s.since)) s.since = AlarmSince[i];
  }
  s.red = s.redTypes != 0;
  s.yellow = !s.red && s.yellowTypes != 0;
  return s;
}

String ShortRegionName(const char *name) {
  String s = name;
  // «м. Миргород та Миргородська територіальна громада» -> «м. Миргород»
  int ta = s.indexOf(" та ");
  if (s.startsWith("м. ") && ta > 0) return s.substring(0, ta);
  static const char *suffixes[] = {" територіальна громада", " міська громада", " селищна громада",
                                   " сільська громада", " область"};
  for (const char *suf : suffixes) s.replace(suf, "");
  s.replace("Автономна Республіка Крим", "АР Крим");
  return s;
}

String MyRegionName() {
  int me = AlarmRegionIndex(Settings.alarmRegionId);
  return me < 0 ? String("") : ShortRegionName(ALARM_REGIONS[me].name);
}
