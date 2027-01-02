/* Пример: обычная кнопка - клик переключает режим, долгое нажатие
   сбрасывает счётчик. Добавьте эти фрагменты в блоки USER CODE main.c */

#include "main.h"
#include "button.h"

/* USER CODE BEGIN PV */
Button btn;

uint32_t clickCounter = 0;
uint8_t mode = 0;
/* USER CODE END PV */

/* Вызвать после MX_GPIO_Init() */
void buttonSetup(void)
{
    /* activeLow = true - кнопка замыкает вывод на GND (Pull-up в CubeMX) */
    buttonInit(&btn, BTN_GPIO_Port, BTN_Pin, true);
}

/* Вызывать в цикле while (1) */
void buttonPoll(void)
{
    uint8_t events = buttonGetEvents(&btn);

    if (events & BUTTON_EVENT_CLICK) {
        clickCounter++;
    }
    if (events & BUTTON_EVENT_DOUBLE_CLICK) {
        mode = (uint8_t)((mode + 1U) % 3U); /* переключение режима */
    }
    if (events & BUTTON_EVENT_LONG_PRESS) {
        clickCounter = 0; /* сброс по удержанию */
    }
}

/*
    Файл stm32f4xx_it.c:

    USER CODE BEGIN Includes:
        #include "button.h"
        extern Button btn;

    void SysTick_Handler(void)
    {
        HAL_IncTick();
        // USER CODE BEGIN SysTick_IRQn 1
        buttonTick(&btn);
        // USER CODE END SysTick_IRQn 1
    }
*/
