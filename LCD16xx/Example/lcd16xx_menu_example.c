/* Пример: меню на LCD 1602, которым управляет энкодер с кнопкой.
   Верхняя строка показывает пункт, нижняя — его значение.
   Вращение листает список, клик входит в пункт и меняет значение,
   удержание возвращает к списку.

   Фрагменты раскладываются по блокам USER CODE. Дисплей и энкодер
   подключаются своими библиотеками, см. корневой README.

   Выводы энкодера — по умолчанию из encbutton.h: кнопка PB12, фаза A
   на PB13, фаза B на PB14, все с подтяжкой к питанию и замыканием на
   землю. Если направления вращения и надписей не совпадут, поменяйте
   фазы A и B местами. */

#include "main.h"
#include "lcd16xx.h"
#include "encbutton.h"

#include <stdio.h>

extern I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static Lcd16xx lcd;
static EncButton encoder;

typedef enum {
    MENU_BROWSE = 0, /* листаем список пунктов */
    MENU_EDIT        /* меняем значение выбранного пункта */
} MenuMode;

static MenuMode menuMode = MENU_BROWSE;
static uint8_t menuIndex = 0;

static int menuValues[4] = { 0, 25, 50, 1 };

static const char *const menuTitles[4] = {
    "Speed",
    "Temper.",
    "Bright.",
    "Sound"
};

/* Куда и докуда можно крутить значение каждого пункта */
static const int menuMin[4] = { 0, 0, 0, 0 };
static const int menuMax[4] = { 100, 90, 100, 1 };
/* USER CODE END PV */

/* Перерисовать обе строки. Экран 16 символов, поэтому строки
   добиваются пробелами: иначе на месте старого длинного текста
   остаются его хвосты. */
static void menuDraw(void)
{
    char line[17];

    if (menuMode == MENU_BROWSE) {
        snprintf(line, sizeof(line), "> %-13s", menuTitles[menuIndex]);
    } else {
        snprintf(line, sizeof(line), "* %-13s", menuTitles[menuIndex]);
    }
    Lcd16xx_PrintAt(&lcd, 0, 0, line);

    if (menuIndex == 3U) {
        snprintf(line, sizeof(line), "%-16s", menuValues[3] != 0 ? "on" : "off");
    } else {
        snprintf(line, sizeof(line), "%-16d", menuValues[menuIndex]);
    }
    Lcd16xx_PrintAt(&lcd, 0, 1, line);
}

/* Вызвать после MX_I2C1_Init() и MX_GPIO_Init() */
void menuSetup(void)
{
    Lcd16xx_Init(&lcd, &hi2c1, 0x27, LCD16XX_1602); /* или 0x3F, если экран молчит */
    encButtonInit(&encoder);

    menuDraw();
}

/* Вызвать из SysTick_Handler(), опрос энкодера строго раз в 1 мс */
void menuTick(void)
{
    encButtonTick(&encoder);
}

/* Вызывать в цикле while (1) */
void menuPoll(void)
{
    bool changed = false;

    if (menuMode == MENU_BROWSE) {
        int16_t steps = encButtonGetSteps(&encoder);

        if (steps != 0) {
            int index = (int)menuIndex + (steps > 0 ? 1 : -1);

            if (index < 0) {
                index = 3;
            } else if (index > 3) {
                index = 0;
            }
            menuIndex = (uint8_t)index;
            changed = true;
        }
    } else {
        int16_t steps = encButtonGetSteps(&encoder);

        if (steps != 0) {
            int value = menuValues[menuIndex] + (int)steps;

            if (value < menuMin[menuIndex]) {
                value = menuMin[menuIndex];
            } else if (value > menuMax[menuIndex]) {
                value = menuMax[menuIndex];
            }
            menuValues[menuIndex] = value;
            changed = true;
        }
    }

    uint8_t events = encButtonGetEvents(&encoder);

    if ((events & ENCBUTTON_EVENT_CLICK) != 0U) {
        menuMode = (menuMode == MENU_BROWSE) ? MENU_EDIT : MENU_BROWSE;
        changed = true;
    } else if ((events & ENCBUTTON_EVENT_LONG_PRESS) != 0U && menuMode == MENU_EDIT) {
        menuMode = MENU_BROWSE;
        changed = true;
    }

    if (changed) {
        menuDraw();
    }
}
