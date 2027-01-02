/* author: Oleg Starinskiy date: 02.01.2027
   Библиотека для символьного LCD 1602 через I2C-переходник (PCF8574).
   Вывод текста, управление курсором, подсветкой и пользовательскими символами. */

/* КАК ПОЛЬЗОВАТЬСЯ БИБЛИОТЕКОЙ
   1. Подключение
      LCD 1602 подключается через I2C-адаптер (PCF8574) к шине I2C.
      Стандартные адреса: 0x27 или 0x3F (7-битный, без сдвига).
   2. CubeMX
      I2C1 (или другой): Enable, Analog Mode disabled.
      Пины SCL/SDA: GPIO_AF4_I2C, Pull-up.
      Внешние подтягивающие резисторы на линии всё равно нужны.
   3. Файлы
      lcd1602.h и lcd1602.c в проекте.
      Для CMake добавить lcd1602.c в target_sources().
   4. main.c
      #include "lcd1602.h"
      LCD1602 lcd;  // глобально, без static
      После MX_I2C_Init():
      LCD1602_Init(&lcd, &hi2c1, 0x27);
      В цикле while (1):
      LCD1602_PrintAt(&lcd, 0, 0, "Hello, STM32!");
   5. I2C_Init()
      Инициализация I2C, вызывать после MX_I2C_Init().
   6. Функции
      LCD1602_Init()           инициализация структуры и дисплея
      LCD1602_Clear()          очистка экрана
      LCD1602_Home()           курсор в начало (0,0)
      LCD1602_SetCursor()      установка курсора (col, row)
      LCD1602_Print()          вывод строки с текущей позиции
      LCD1602_PrintAt()        вывод строки в указанную позицию
      LCD1602_Backlight()      включение/выключение подсветки
      LCD1602_Display()        включение/выключение дисплея
      LCD1602_Cursor()         показ/скрытие курсора
      LCD1602_Blink()          мигание курсора
      LCD1602_CreateChar()     создание пользовательского символа
*/

#ifndef LCD1602_H
#define LCD1602_H

#include <stdbool.h>
#include <stdint.h>
#if defined(STM32F0xx)
#include "stm32f0xx_hal.h"
#elif defined(STM32F1xx)
#include "stm32f1xx_hal.h"
#elif defined(STM32F2xx)
#include "stm32f2xx_hal.h"
#elif defined(STM32F3xx)
#include "stm32f3xx_hal.h"
#elif defined(STM32F4xx)
#include "stm32f4xx_hal.h"
#elif defined(STM32F7xx)
#include "stm32f7xx_hal.h"
#elif defined(STM32G0xx)
#include "stm32g0xx_hal.h"
#elif defined(STM32G4xx)
#include "stm32g4xx_hal.h"
#elif defined(STM32H7xx)
#include "stm32h7xx_hal.h"
#elif defined(STM32L0xx)
#include "stm32l0xx_hal.h"
#elif defined(STM32L1xx)
#include "stm32l1xx_hal.h"
#elif defined(STM32L4xx)
#include "stm32l4xx_hal.h"
#elif defined(STM32L5xx)
#include "stm32l5xx_hal.h"
#elif defined(STM32U5xx)
#include "stm32u5xx_hal.h"
#elif defined(STM32WBxx)
#include "stm32wbxx_hal.h"
#elif defined(STM32WLxx)
#include "stm32wlxx_hal.h"
#else
#error "Unsupported STM32 family"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- Макросы настроек ---------- */

/* Адрес I2C-адаптера по умолчанию (7-битный, без сдвига).
   Можно переопределить перед включением заголовка. */
#ifndef LCD1602_ADDRESS
#define LCD1602_ADDRESS 0x27U
#endif

/* Задержка после команд очистки/возврата курсора, мс */
#ifndef LCD1602_CLEAR_DELAY_MS
#define LCD1602_CLEAR_DELAY_MS 2U
#endif

/* ---------- Структура дисплея ---------- */

typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;      /* 7-битный адрес PCF8574 */
    uint8_t backlight;    /* 1 — подсветка включена, 0 — выключена */
} LCD1602;

/* ---------- Инициализация ---------- */

/* Адрес — 7-битный, без сдвига. Допустимы адреса от 0x08 до 0x77.
   Возвращает HAL_OK при успешной инициализации. */
HAL_StatusTypeDef LCD1602_Init(LCD1602 *lcd, I2C_HandleTypeDef *i2c, uint8_t address);

/* ---------- Управление экраном ---------- */

HAL_StatusTypeDef LCD1602_Clear(const LCD1602 *lcd);
HAL_StatusTypeDef LCD1602_Home(const LCD1602 *lcd);
HAL_StatusTypeDef LCD1602_SetCursor(const LCD1602 *lcd, uint8_t col, uint8_t row);

/* ---------- Вывод текста ---------- */

HAL_StatusTypeDef LCD1602_Print(const LCD1602 *lcd, const char *str);
HAL_StatusTypeDef LCD1602_PrintAt(const LCD1602 *lcd, uint8_t col, uint8_t row, const char *str);

/* ---------- Настройки дисплея ---------- */

HAL_StatusTypeDef LCD1602_Backlight(const LCD1602 *lcd, bool on);
HAL_StatusTypeDef LCD1602_Display(const LCD1602 *lcd, bool on);
HAL_StatusTypeDef LCD1602_Cursor(const LCD1602 *lcd, bool on);
HAL_StatusTypeDef LCD1602_Blink(const LCD1602 *lcd, bool on);

/* ---------- Пользовательские символы ---------- */

/* location: 0..7, charmap: 8 байт (по 5 бит на строку) */
HAL_StatusTypeDef LCD1602_CreateChar(const LCD1602 *lcd, uint8_t location, const uint8_t charmap[]);

#ifdef __cplusplus
}
#endif

#endif /* LCD1602_H */