#ifndef ILI9341_H
#define ILI9341_H

/*
    author: Oleg Starinskiy
    date: 03.01.2027

    Библиотека для цветного TFT 240x320 на контроллере ILI9341, шина SPI.
    Рассчитана на модуль 2.4 дюйма MSP2402. Тачскрин на таких модулях
    бывает не всегда: это отдельная микросхема XPT2046 на той же шине SPI,
    и её функции можно просто не вызывать.

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение (питание модуля 3.3 В, логика тоже 3.3 В)
       VCC  - 3.3 В, GND - общий
       SCK, MISO, MOSI - к SPI
       CS   - выбор дисплея, любой GPIO
       DC   - команда или данные, любой GPIO
       RST  - сброс, любой GPIO
       LED  - подсветка, на 3.3 В (или через транзистор, если яркость
              нужно менять)
       T_CS - выбор тачскрина, любой GPIO. Не подключать, если тача нет.

    2. CubeMX
       SPI: Full-Duplex Master, 8 бит, MSB First, CPOL Low, CPHA 1 Edge,
            NSS Software. Дисплей тянет до 10 МГц при записи, тачскрин
            надёжнее на 2 МГц и ниже - библиотека переключает скорость
            сама, если задать её в ili9341InitTouch().
       CS, DC, RST, T_CS: GPIO_Output, начальный уровень High.

    3. Файлы
       ili9341.h в Core/Inc, ili9341.c в Core/Src.
       Для CMake добавить Core/Src/ili9341.c в target_sources().

    4. Дисплей
       Ili9341 tft;
       ili9341Init(&tft, &hspi1, CS_GPIO_Port, CS_Pin,
                                  DC_GPIO_Port, DC_Pin,
                                  RST_GPIO_Port, RST_Pin);

       ili9341Fill(&tft, ILI9341_BLACK);
       ili9341DrawString(&tft, 10, 10, "Hello", ILI9341_WHITE, ILI9341_BLACK);

       Рисование идёт сразу на экран, буфера кадра нет: полный кадр
       240x320 занял бы 150 КБ, это больше оперативки многих контроллеров.

    5. Тачскрин (только если модуль с ним)
       ili9341InitTouch(&tft, TCS_GPIO_Port, TCS_Pin);

       Ili9341Point point;
       if (ili9341ReadTouch(&tft, &point)) {
           ... point.x, point.y в пикселях экрана ...
       }

    6. Если не работает
       Белый или серый экран после инициализации: перепутаны CS и DC,
       или SPI настроен не в mode 0.
       Картинка есть, но цвета инверсны: на части модулей контроллер
       ждёт команду инверсии. Это свойство конкретной платы, а не
       библиотеки.
       Тач не отвечает: модуль без тачскрина, либо T_CS не подключён.
*/

#include <stdbool.h>
#include <stdint.h>

#include "stm32_family.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ILI9341_WIDTH  240U
#define ILI9341_HEIGHT 320U

/* Цвет в формате RGB565: 5 бит красного, 6 зелёного, 5 синего */
#define ILI9341_BLACK   0x0000U
#define ILI9341_WHITE   0xFFFFU
#define ILI9341_RED     0xF800U
#define ILI9341_GREEN   0x07E0U
#define ILI9341_BLUE    0x001FU
#define ILI9341_YELLOW  0xFFE0U
#define ILI9341_CYAN    0x07FFU
#define ILI9341_MAGENTA 0xF81FU

/* Ширина и высота символа встроенного шрифта, в пикселях */
#define ILI9341_FONT_WIDTH  6U
#define ILI9341_FONT_HEIGHT 8U

/* Точка касания в координатах экрана */
typedef struct {
    uint16_t x;
    uint16_t y;
} Ili9341Point;

typedef struct {
    SPI_HandleTypeDef *spi;
    GPIO_TypeDef *csPort;
    uint16_t csPin;
    GPIO_TypeDef *dcPort;
    uint16_t dcPin;
    GPIO_TypeDef *rstPort;
    uint16_t rstPin;

    /* Тачскрин. hasTouch становится true только после ili9341InitTouch(). */
    bool hasTouch;
    GPIO_TypeDef *tcsPort;
    uint16_t tcsPin;
    uint32_t touchPrescaler; /* делитель SPI на время чтения касания */
} Ili9341;

/* Сброс и настройка контроллера. После неё экран чёрный, ориентация
   книжная: 240 по горизонтали, 320 по вертикали. */
void ili9341Init(Ili9341 *tft, SPI_HandleTypeDef *spi,
                 GPIO_TypeDef *csPort, uint16_t csPin,
                 GPIO_TypeDef *dcPort, uint16_t dcPin,
                 GPIO_TypeDef *rstPort, uint16_t rstPin);

/* Подключить тачскрин. touchPrescaler - делитель SPI из HAL (например
   SPI_BAUDRATEPRESCALER_64), чтобы опустить скорость ниже 2 МГц на время
   чтения. Без этого вызова функции касания ничего не делают. */
void ili9341InitTouch(Ili9341 *tft, GPIO_TypeDef *tcsPort, uint16_t tcsPin,
                      uint32_t touchPrescaler);

/* Залить весь экран одним цветом */
void ili9341Fill(Ili9341 *tft, uint16_t color);

/* Залить прямоугольник по левому верхнему углу, ширине и высоте */
void ili9341FillRect(Ili9341 *tft, uint16_t x, uint16_t y,
                     uint16_t width, uint16_t height, uint16_t color);

/* Один пиксель. Координаты за пределами экрана молча пропускаются. */
void ili9341DrawPixel(Ili9341 *tft, uint16_t x, uint16_t y, uint16_t color);

/* Символ встроенным шрифтом 5x7. Цвет символа и цвет фона задаются
   отдельно: шрифт не прозрачный. */
void ili9341DrawChar(Ili9341 *tft, uint16_t x, uint16_t y, char symbol,
                     uint16_t color, uint16_t background);

/* Строка с позиции (x, y). Символы идут вправо, перевода строки нет. */
void ili9341DrawString(Ili9341 *tft, uint16_t x, uint16_t y, const char *text,
                       uint16_t color, uint16_t background);

/* Прочитать касание. true и заполненная point - палец на экране,
   false - касания нет или тачскрин не подключён. Координаты уже
   пересчитаны в пиксели экрана. */
bool ili9341ReadTouch(Ili9341 *tft, Ili9341Point *point);

#ifdef __cplusplus
}
#endif

#endif /* ILI9341_H */
