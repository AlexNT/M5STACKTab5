// Захист від циклу перезавантажень на старті: займає всю пам'ять TCM (SPM) ESP32-P4 ще до
// створення головної задачі, щоб у неї не потрапив стек main_task.
//
// Що відбувалось (логи користувача 03.12.2026, двічі): assert у cache_utils.c:127
// (esp_task_stack_is_sane_cache_disabled) ще до setup(), у initArduino ->
// esp_ota_get_running_partition -> spi_flash_mmap. SP = 0x3010_1xxx, тобто стек задачі лежав
// у TCM (8 КБ з адреси 0x30100000). ESP-IDF дозволяє вимикати кеш для операцій з флешем лише
// коли стек у звичайній внутрішній DRAM, TCM ця перевірка не приймає.
//
// Чому то працювало, то ні: TCM у цій збірці додано в загальну купу з правами INTERNAL|8BIT
// і з нижчою адресою, тому алокатор бере її першою. До створення main_task (стек 4 КБ) у TCM
// потрапляють дрібні виділення глобальних конструкторів (String тощо). Якщо після них у TCM
// лишається більше ~4 КБ, туди сідає стек main_task і пристрій падає; якщо менше, стек іде в
// DRAM і все працює. Будь-яка зміна набору глобальних об'єктів зсуває цю межу.
//
// Рішення: конструктор з найвищим пріоритетом серед користувацьких (101) забирає всі вільні
// блоки TCM. Пам'ять лишається зайнятою назавжди: 8 КБ проти 512 КБ внутрішньої SRAM.

#include <Arduino.h>
#include <esp_heap_caps.h>

static size_t tcmReserved = 0;

// Діапазон TCM ESP32-P4 (технічний опис, карта пам'яті): 8 КБ з 0x30100000
static bool InTcm(const void *p) {
  uintptr_t a = (uintptr_t)p;
  return a >= 0x30100000 && a < 0x30102000;
}

__attribute__((constructor(101))) static void ReserveTcm() {
  // 1) Якщо купа TCM позначена прапорцем MALLOC_CAP_SPM, забрати її блоки напряму
  for (int i = 0; i < 8; i++) {
    size_t n = heap_caps_get_largest_free_block(MALLOC_CAP_SPM);
    if (n < 16) break;
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPM);
    if (!p) break;
    tcmReserved += n;
  }
  // 2) Запасний шлях, якщо прапорця немає: звичайні внутрішні виділення по 256 байт, поки
  //    алокатор віддає адреси з TCM; перше виділення поза TCM звільняється, і цикл зупиняється.
  //    Не більше 40 кроків (8 КБ / 256 = 32 блоки плюс службові заголовки).
  for (int i = 0; i < 40; i++) {
    void *p = heap_caps_malloc(256, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!p) break;
    if (!InTcm(p)) { heap_caps_free(p); break; }
    tcmReserved += 256;
  }
}

// Для журналу в setup(): скільки байт TCM зарезервовано
size_t TcmReservedBytes() { return tcmReserved; }
