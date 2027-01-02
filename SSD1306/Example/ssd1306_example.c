/* Пример: бегущая строка состояния на OLED 128x64.
   Верхняя строка - заголовок, ниже три строки с показаниями.
   Добавьте фрагменты в блоки USER CODE файла main.c. */

#include "main.h"
#include "ssd1306.h"

#include <stdio.h>

extern I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */
static Ssd1306 oled;
/* USER CODE END PV */

/* Вызвать после MX_I2C1_Init() */
void oledSetup(void)
{
    if (ssd1306Init(&oled, &hi2c1, 0x3C) != HAL_OK) {
        return; /* дисплей не ответил - проверить адрес и питание */
    }

    ssd1306DrawString(&oled, 0, 0, "STM32 + SSD1306");
    ssd1306Update(&oled);
}

/* Вызывать в цикле while (1). temperature и humidity приходят
   от ваших датчиков, здесь они просто выводятся. */
void oledShow(int temperature, int humidity)
{
    char line[22];

    ssd1306Clear(&oled);

    ssd1306DrawString(&oled, 0, 0, "STM32 + SSD1306");

    snprintf(line, sizeof(line), "T: %d C", temperature);
    ssd1306DrawString(&oled, 0, 16, line);

    snprintf(line, sizeof(line), "H: %d %%", humidity);
    ssd1306DrawString(&oled, 0, 28, line);

    ssd1306Update(&oled);
}
