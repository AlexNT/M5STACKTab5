# CLAUDE.md проєкту M5STACKTab5

Доповнює загальні правила. Тут внутрішня кухня коду; що це і як прошити, в README.md.

## Збірка

PlatformIO, `pio` не в PATH:

```bash
~/.platformio/penv/Scripts/pio.exe run -e tab5      # ESP32-P4 до rev.3 (за замовчуванням)
~/.platformio/penv/Scripts/pio.exe run -e tab5-r3   # ESP32-P4 rev.3+
```

Результат: `.pio/build/<env>/firmware.bin` і `firmware.factory.bin`. Після зміни коду збирати обидва
середовища (вони відрізняються лише `board_build.chip_variant`). Платформа pioarduino за адресою
`.../releases/download/stable/...` (на ПК встановлена 55.3.312, Arduino-ESP32 3.3.12). Перша
збірка з нуля ~5 хв (завантаження бібліотек), далі ~45 с.

## Що в якому файлі

- `src/app.cpp`: єдине місце зі станом застосунку (`screen`, `needRedraw`, таймери). Екрани про
  існування один одного не знають: повертають `ScreenId` з обробника дотику, перехід робить
  `EnterScreen` тут. Новий екран: значення в `enum ScreenId` (`status_bar.h`), `XxxEnter/DrawXxx/XxxTap`
  у власному файлі, гілки в `EnterScreen`, `DrawCurrent`, `HandleTap`.
- `src/gfx.cpp` + `include/gfx.h`: кадровий буфер `Gfx` (M5Canvas 1280x720x16 біт у PSRAM),
  палітра `Col::` (через constexpr `rgb()`), `SetFont/DrawText/DrawPanel/DrawButton`, `UiButton`.
  Усе малюється в `Gfx`, на дисплей потрапляє лише через `GfxPush()`. Кнопка малюється і
  перевіряється на дотик тим самим `UiButton`, координати не дублювати.
- `src/status_bar.cpp`: верхній рядок 64 px, його кнопки і `StatusBarHit`. Дотики з `y < 64`
  `app.cpp` віддає сюди, решту екрану.
- `src/weather_screen.cpp`: лише малювання погоди, розмітка описана в шапці файлу.
- `src/weather_data.cpp`: OWM, `FetchWeather()`, глобальні `WxConditions`, `WxForecast`, масиви графіків.
- `src/alarm_api.cpp`: ukrainealarm API. Запити в задачі `alarm_net`, `AlarmApiTick` (`app.cpp`) лише забирає результат;
  стан у масках `AlarmRed/AlarmYellow[ALARM_REGION_COUNT]` (біт = `AlarmType`, порядок enum зі swagger),
  пошук регіону за id двійковим пошуком (`AlarmRegionIndex`). Ліміт API жорсткий: не додавати запитів
  без потреби. Лише `/alerts`, один запит за цикл, адаптивний інтервал 10-60 с (`alerts/status` прибрано:
  індекс змінювався майже щоразу і подвоював кількість запитів, 429 у лозі користувача 03.12.2026).
- `src/alarm_watch.cpp`: стан свого регіону (предки й нащадки в ієрархії), `ShortRegionName`.
- `src/alarm_sound.cpp`: сирена `M5.Speaker.playRaw` з `include/siren_pcm.h` (згенерований `tools/gen_siren.py`,
  15 с, 16 кГц, 480 КБ flash), відбій тонами; динамік вмикається лише перед першим звуком.
- `src/alerts_screen.cpp`: малювання карти шарами; сірі області кешуються в окремому спрайті
  `baseMap` 980x640 (1,25 МБ PSRAM). Заливка регіону за правилом парності по всіх його кільцях разом
  (дірка Київської області навколо Києва). Перехід на екран і сирену робить `app.cpp` (`AlarmTimer`).
- `src/region_screen.cpp`: вибір свого регіону, `Settings.alarmRegionId` (NVS `alarmreg`, `alarmsnd`).
- `include/alarm_map.h`: згенерований `tools/gen_alarm_map.py`, масиви `inline` (C++17), тому
  заголовок можна підключати в кількох `.cpp`. Регіони впорядковані: області, райони, громади;
  `parent` = індекс у тому ж масиві.
- `src/wifi_screen.cpp` + `src/keyboard.cpp`: список мереж, клавіатура. Клавіатура перебудовує
  розкладку при кожному `DrawKeyboard`, тому після дотику до неї екран обов'язково перемальовувати
  (це й так робить `app.cpp`: `needRedraw = true` після кожного дотику).
- `src/time_screen.cpp`: пояси (`TZ_PRESETS`, POSIX-рядки), ручне встановлення.
- `src/time_service.cpp`: RTC (UTC), NTP (`configTzTime` + `sntp_get_sync_status`), `Date_str/Time_str`.
- `src/settings_store.cpp`: NVS, простір імен `wxstation`, ключі `ssid pass tz tzname ntpauto`.
- `include/owm_credentials.h`: особисті налаштування, змінні `inline` (C++17), тому файл можна
  підключати в будь-якому `.cpp` (у LilyGo-версії це було заборонено).
- `include/lang_ua.h`: усі рядки інтерфейсу. Новий текст додавати сюди, не в `.cpp`.
- `include/fonts/*.h`, `include/alarm_map.h`, `include/siren_pcm.h`: згенеровані, вручну не правити.
- Кольори карти тривог: константи на початку `alerts_screen.cpp` (`TYPE_COL`, `YELLOW_COL`, `LAND_COL`,
  `DIST_EDGE` межі районів, `STATE_EDGE` сірі межі областей за проханням користувача).

## Шрифти

VLW, генератор `tools/gen_vlw_fonts.py` (Pillow, без freetype-py). Перевірено в коді M5GFX
(`lgfx_fonts.cpp`, `VLWfont::loadFont`): гліфи мають іти за зростанням коду (двійковий пошук),
ширина і крок гліфа зберігаються в `uint8_t`, тобто гліф не ширший за 255 px. F96 містить лише
` 0123456789.,-+:%°`: будь-яка літера в ньому не намалюється. `SetFont` перезавантажує шрифт лише
при зміні розміру; кожне `loadFont` виділяє таблиці гліфів, тому не викликати `Gfx.loadFont` напряму.

## Ширини підписів

Розмітка перевірена обчисленням ширини тексту тим самим TTF через Pillow (`ImageFont.getlength`),
а не на екрані. Приклади: «Хмельницький» 32 px = 270 px (місце до кнопок 270), «Підключення WiFi»
32 px = 339 px, тому `DrawStatusBar` переходить на 24 px для довгих заголовків; «-12.5°» 96 px = 325 px.
При зміні текстів у `lang_ua.h` перевіряти ширини так само.

## Не перевірено на залізі

Прошивка на Tab5 стартувала, з `DisplayRotation = 1` зображення було перевернуте, тому поставлено 3;
дотик іде за поворотом дисплея сам (`Touch_Class.inl` викликає `convertRawXY`). Неперевірене: відповідність ревізії P4
середовищу, робота WiFi через ESP32-C6 (esp_hosted), читання батареї (`M5.Power.getBatteryVoltage`
для Tab5 бере шину INA226 і повертає напругу всього пакета в мВ, судячи з коду M5Unified 0.2.29),
знак струму АКБ (`status_bar.cpp`: показується як є з `M5.Power.getBatteryCurrent()`, «+» заряд, «-» розряд),
швидкість перемальовки повного кадру (з картою тривог: сотні тисяч перевірок ребер на кадр при багатьох тривогах),
звук динаміка (M5.Speaker на Tab5), час блокування інтерфейсу HTTPS-запитом до ukrainealarm.

## API ukrainealarm: перевірено запитами

Python urllib Cloudflare відхиляє (error 1010), curl і User-Agent `ESP32HTTPClient` проходять. Після
кількох запитів за хвилину відповідь 429 з текстом «Please wait N seconds», ліміт рахується на ключ:
03.12.2026, поки пристрій користувача опитував API, усі 9 моїх запитів з ПК раз на 10 с отримали 429. Опитування
раз на 10 с (`ALARM_STATUS_POLL_MS`) вибрав користувач; після 429 задача чекає названі сервером секунди. Формати відповідей описані в шапці `src/alarm_api.cpp`.
Swagger (`/swagger`) з цього ПК віддає 403; enum `AlertType` взято зі скріншота користувача.

## Пам'ять і задачі (перевірено на пристрої 03.12.2026)

- Не збільшувати стек loop через `SET_LOOP_TASK_STACK_SIZE`: у збірці для P4 дозволено стеки задач у PSRAM
  (`CONFIG_FREERTOS_TASK_CREATE_ALLOW_EXT_MEM`), і запис у NVS з `setup()` падав з
  `assert ... esp_task_stack_is_sane_cache_disabled` (цикл перезавантажень, чорний екран).
- Важка мережева робота (TLS + JSON ukrainealarm) іде в задачі `alarm_net` з явно внутрішнім стеком
  (`heap_caps_malloc(MALLOC_CAP_INTERNAL)` + `xTaskCreateStaticPinnedToCore`). Задача не малює і не пише в NVS;
  обмін з головним циклом через прапорець `resultReady` і staging-буфери (`alarm_api.cpp`).
- Великі масиви (стан регіонів) виділяти в PSRAM; внутрішня SRAM потрібна mbedTLS
  (`CONFIG_MBEDTLS_INTERNAL_MEM_ALLOC`) і стекам задач.