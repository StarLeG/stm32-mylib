/* author: Oleg Starinskiy date: 03.01.2027
   Библиотека для символьных LCD 1602 и 1604 через I2C-переходник (PCF8574).
   Вывод текста, управление курсором, подсветкой и пользовательскими символами. */

/* КАК ПОЛЬЗОВАТЬСЯ БИБЛИОТЕКОЙ
   1. Подключение
      LCD подключается через I2C-адаптер (PCF8574) к шине I2C.
      Стандартные адреса: 0x27 или 0x3F (7-битный, без сдвига).
   2. CubeMX
      I2C1 (или другой): Enable, Analog Mode disabled.
      Пины SCL/SDA: GPIO_AF4_I2C, Pull-up.
      Внешние подтягивающие резисторы на линии всё равно нужны.
   3. Файлы
      lcd16xx.h и lcd16xx.c в проекте.
      Для CMake добавить lcd16xx.c в target_sources().
   4. main.c
      #include "lcd16xx.h"
      Lcd16xx lcd;  // глобально, без static
      После MX_I2C_Init():
      Lcd16xx_Init(&lcd, &hi2c1, 0x27, LCD16XX_1602);  // или LCD16XX_1604
      В цикле while (1):
      Lcd16xx_PrintAt(&lcd, 0, 0, "Hello, STM32!");
   5. Функции
      Lcd16xx_Init()           инициализация структуры и дисплея
      Lcd16xx_Clear()          очистка экрана
      Lcd16xx_Home()           курсор в начало (0,0)
      Lcd16xx_SetCursor()      установка курсора (col, row)
      Lcd16xx_Print()          вывод строки с текущей позиции
      Lcd16xx_PrintAt()        вывод строки в указанную позицию
      Lcd16xx_Backlight()      включение/выключение подсветки
      Lcd16xx_Display()        включение/выключение дисплея
      Lcd16xx_Cursor()         показ/скрытие курсора
      Lcd16xx_Blink()          мигание курсора
      Lcd16xx_CreateChar()     создание пользовательского символа
*/

#ifndef LCD16XX_H
#define LCD16XX_H

#include <stdbool.h>
#include <stdint.h>
#include "stm32_family.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------- Макросы настроек ---------- */

/* Адрес I2C-адаптера по умолчанию (7-битный, без сдвига).
   Можно переопределить перед включением заголовка. */
#ifndef LCD16XX_ADDRESS
#define LCD16XX_ADDRESS 0x27U
#endif

/* Задержка после команд очистки/возврата курсора, мс */
#ifndef LCD16XX_CLEAR_DELAY_MS
#define LCD16XX_CLEAR_DELAY_MS 2U
#endif

/* ---------- Структура дисплея ---------- */

/* Какой модуль подключён. От этого зависят число строк и адреса
   строк в памяти дисплея. 1604 занимает в памяти четыре строки по
   20 символов, хотя на экране видны 16. */
typedef enum {
    LCD16XX_1602 = 0, /* 16 столбцов, 2 строки */
    LCD16XX_1604      /* 16 столбцов, 4 строки */
} Lcd16xxType;

typedef struct {
    I2C_HandleTypeDef *i2c;
    uint8_t address;      /* 7-битный адрес PCF8574 */
    uint8_t backlight;    /* 1 — подсветка включена, 0 — выключена */
    Lcd16xxType type;
} Lcd16xx;

/* ---------- Инициализация ---------- */

/* Адрес — 7-битный, без сдвига. Допустимы адреса от 0x08 до 0x77.
   type выбирает модуль: LCD16XX_1602 или LCD16XX_1604.
   Возвращает HAL_OK при успешной инициализации. */
HAL_StatusTypeDef Lcd16xx_Init(Lcd16xx *lcd, I2C_HandleTypeDef *i2c,
                             uint8_t address, Lcd16xxType type);

/* ---------- Управление экраном ---------- */

HAL_StatusTypeDef Lcd16xx_Clear(const Lcd16xx *lcd);
HAL_StatusTypeDef Lcd16xx_Home(const Lcd16xx *lcd);
HAL_StatusTypeDef Lcd16xx_SetCursor(const Lcd16xx *lcd, uint8_t col, uint8_t row);

/* ---------- Вывод текста ---------- */

HAL_StatusTypeDef Lcd16xx_Print(const Lcd16xx *lcd, const char *str);
HAL_StatusTypeDef Lcd16xx_PrintAt(const Lcd16xx *lcd, uint8_t col, uint8_t row, const char *str);

/* ---------- Настройки дисплея ---------- */

HAL_StatusTypeDef Lcd16xx_Backlight(const Lcd16xx *lcd, bool on);
HAL_StatusTypeDef Lcd16xx_Display(const Lcd16xx *lcd, bool on);
HAL_StatusTypeDef Lcd16xx_Cursor(const Lcd16xx *lcd, bool on);
HAL_StatusTypeDef Lcd16xx_Blink(const Lcd16xx *lcd, bool on);

/* ---------- Пользовательские символы ---------- */

/* location: 0..7, charmap: 8 байт (по 5 бит на строку) */
HAL_StatusTypeDef Lcd16xx_CreateChar(const Lcd16xx *lcd, uint8_t location, const uint8_t charmap[]);

#ifdef __cplusplus
}
#endif

#endif /* LCD16XX_H */