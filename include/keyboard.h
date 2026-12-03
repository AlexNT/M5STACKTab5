// Екранна клавіатура для введення пароля WiFi (латиниця, цифри, символи ASCII).
// Займає нижню частину екрана від KB_TOP. Сама лише малює і повертає натиснуту клавішу;
// що робити з текстом, вирішує екран, який її показує (wifi_screen.cpp).
#pragma once
#include <Arduino.h>

constexpr int KB_TOP = 300;

// Результат натискання
enum KbKey : int16_t {
  KB_NONE  = 0,
  KB_BKSP  = -1,  // стерти символ
  KB_ENTER = -2,  // підтвердити (кнопка «Підключити»)
  // Додатні значення: код ASCII введеного символу
};

void KeyboardReset();  // малі літери, основна розкладка
void DrawKeyboard(const String &enterLabel);
// Обробляє дотик. Перемикання регістру і розкладки клавіатура робить сама (повертає KB_NONE).
int16_t KeyboardTap(int x, int y);
