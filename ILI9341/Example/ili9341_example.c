/* Пример: заливка экрана и вывод строки, с чтением касания,
   если модуль MSP2402 с тачскрином. Фрагменты - в блоки USER CODE. */

#include "main.h"
#include "ili9341.h"

extern SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */
static Ili9341 tft;
/* USER CODE END PV */

/* Вызвать после MX_SPI1_Init() и MX_GPIO_Init() */
void tftSetup(void)
{
    ili9341Init(&tft, &hspi1, CS_GPIO_Port, CS_Pin,
                              DC_GPIO_Port, DC_Pin,
                              RST_GPIO_Port, RST_Pin);

    /* Только для модуля с тачскрином. Делитель берётся с запасом,
       чтобы SPI на время чтения касания опустился ниже 2 МГц. */
    ili9341InitTouch(&tft, TCS_GPIO_Port, TCS_Pin, SPI_BAUDRATEPRESCALER_64);

    ili9341Fill(&tft, ILI9341_BLACK);
    ili9341DrawString(&tft, 10, 10, "MSP2402 ready", ILI9341_WHITE, ILI9341_BLACK);
}

/* Вызывать в цикле while (1) */
void tftPoll(void)
{
    Ili9341Point point;

    if (ili9341ReadTouch(&tft, &point)) {
        /* point.x и point.y - координаты пальца в пикселях */
        ili9341FillRect(&tft, point.x, point.y, 4, 4, ILI9341_RED);
    }
}
