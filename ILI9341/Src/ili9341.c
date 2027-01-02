#include "ili9341.h"

/* Команды контроллера ILI9341 */
#define CMD_RESET          0x01U
#define CMD_SLEEP_OUT      0x11U
#define CMD_PIXEL_FORMAT   0x3AU
#define CMD_DISPLAY_ON     0x29U
#define CMD_COLUMN_ADDRESS 0x2AU
#define CMD_PAGE_ADDRESS   0x2BU
#define CMD_MEMORY_WRITE   0x2CU
#define CMD_MEMORY_ACCESS  0x36U

/* Команды тачскрина XPT2046. Старшие биты задают ось и режим 12 бит. */
#define TOUCH_CMD_X 0xD0U
#define TOUCH_CMD_Y 0x90U
#define TOUCH_CMD_Z 0xB0U

/* Сырые показания XPT2046 по краям экрана. Подогнаны под модуль MSP2402
   в книжной ориентации, на другой плате могут потребовать правки. */
#define TOUCH_X_MIN 200U
#define TOUCH_X_MAX 3900U
#define TOUCH_Y_MIN 200U
#define TOUCH_Y_MAX 3900U

/* Порог силы нажатия: ниже считаем, что пальца на экране нет */
#define TOUCH_PRESSURE_MIN 200U

#define SPI_TIMEOUT_MS 100U

/* Шрифт 5x7: пять столбцов на символ, младший бит - верхняя точка.
   Символы от пробела (0x20) до тильды (0x7E). */
static const uint8_t font5x7[][5] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x5F, 0x00, 0x00 },
    { 0x00, 0x07, 0x00, 0x07, 0x00 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 },
    { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 0x08, 0x64, 0x62 },
    { 0x36, 0x49, 0x55, 0x22, 0x50 }, { 0x00, 0x05, 0x03, 0x00, 0x00 },
    { 0x00, 0x1C, 0x22, 0x41, 0x00 }, { 0x00, 0x41, 0x22, 0x1C, 0x00 },
    { 0x14, 0x08, 0x3E, 0x08, 0x14 }, { 0x08, 0x08, 0x3E, 0x08, 0x08 },
    { 0x00, 0x50, 0x30, 0x00, 0x00 }, { 0x08, 0x08, 0x08, 0x08, 0x08 },
    { 0x00, 0x60, 0x60, 0x00, 0x00 }, { 0x20, 0x10, 0x08, 0x04, 0x02 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0x00, 0x42, 0x7F, 0x40, 0x00 },
    { 0x42, 0x61, 0x51, 0x49, 0x46 }, { 0x21, 0x41, 0x45, 0x4B, 0x31 },
    { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 },
    { 0x3C, 0x4A, 0x49, 0x49, 0x30 }, { 0x01, 0x71, 0x09, 0x05, 0x03 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x06, 0x49, 0x49, 0x29, 0x1E },
    { 0x00, 0x36, 0x36, 0x00, 0x00 }, { 0x00, 0x56, 0x36, 0x00, 0x00 },
    { 0x08, 0x14, 0x22, 0x41, 0x00 }, { 0x14, 0x14, 0x14, 0x14, 0x14 },
    { 0x00, 0x41, 0x22, 0x14, 0x08 }, { 0x02, 0x01, 0x51, 0x09, 0x06 },
    { 0x32, 0x49, 0x79, 0x41, 0x3E }, { 0x7E, 0x11, 0x11, 0x11, 0x7E },
    { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 },
    { 0x7F, 0x41, 0x41, 0x22, 0x1C }, { 0x7F, 0x49, 0x49, 0x49, 0x41 },
    { 0x7F, 0x09, 0x09, 0x09, 0x01 }, { 0x3E, 0x41, 0x49, 0x49, 0x7A },
    { 0x7F, 0x08, 0x08, 0x08, 0x7F }, { 0x00, 0x41, 0x7F, 0x41, 0x00 },
    { 0x20, 0x40, 0x41, 0x3F, 0x01 }, { 0x7F, 0x08, 0x14, 0x22, 0x41 },
    { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 0x02, 0x0C, 0x02, 0x7F },
    { 0x7F, 0x04, 0x08, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 0x09, 0x09, 0x09, 0x06 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E },
    { 0x7F, 0x09, 0x19, 0x29, 0x46 }, { 0x46, 0x49, 0x49, 0x49, 0x31 },
    { 0x01, 0x01, 0x7F, 0x01, 0x01 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F },
    { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 0x08, 0x14, 0x63 }, { 0x07, 0x08, 0x70, 0x08, 0x07 },
    { 0x61, 0x51, 0x49, 0x45, 0x43 }, { 0x00, 0x7F, 0x41, 0x41, 0x00 },
    { 0x02, 0x04, 0x08, 0x10, 0x20 }, { 0x00, 0x41, 0x41, 0x7F, 0x00 },
    { 0x04, 0x02, 0x01, 0x02, 0x04 }, { 0x40, 0x40, 0x40, 0x40, 0x40 },
    { 0x00, 0x01, 0x02, 0x04, 0x00 }, { 0x20, 0x54, 0x54, 0x54, 0x78 },
    { 0x7F, 0x48, 0x44, 0x44, 0x38 }, { 0x38, 0x44, 0x44, 0x44, 0x20 },
    { 0x38, 0x44, 0x44, 0x48, 0x7F }, { 0x38, 0x54, 0x54, 0x54, 0x18 },
    { 0x08, 0x7E, 0x09, 0x01, 0x02 }, { 0x0C, 0x52, 0x52, 0x52, 0x3E },
    { 0x7F, 0x08, 0x04, 0x04, 0x78 }, { 0x00, 0x44, 0x7D, 0x40, 0x00 },
    { 0x20, 0x40, 0x44, 0x3D, 0x00 }, { 0x7F, 0x10, 0x28, 0x44, 0x00 },
    { 0x00, 0x41, 0x7F, 0x40, 0x00 }, { 0x7C, 0x04, 0x18, 0x04, 0x78 },
    { 0x7C, 0x08, 0x04, 0x04, 0x78 }, { 0x38, 0x44, 0x44, 0x44, 0x38 },
    { 0x7C, 0x14, 0x14, 0x14, 0x08 }, { 0x08, 0x14, 0x14, 0x18, 0x7C },
    { 0x7C, 0x08, 0x04, 0x04, 0x08 }, { 0x48, 0x54, 0x54, 0x54, 0x20 },
    { 0x04, 0x3F, 0x44, 0x40, 0x20 }, { 0x3C, 0x40, 0x40, 0x20, 0x7C },
    { 0x1C, 0x20, 0x40, 0x20, 0x1C }, { 0x3C, 0x40, 0x30, 0x40, 0x3C },
    { 0x44, 0x28, 0x10, 0x28, 0x44 }, { 0x0C, 0x50, 0x50, 0x50, 0x3C },
    { 0x44, 0x64, 0x54, 0x4C, 0x44 }, { 0x00, 0x08, 0x36, 0x41, 0x00 },
    { 0x00, 0x00, 0x7F, 0x00, 0x00 }, { 0x00, 0x41, 0x36, 0x08, 0x00 },
    { 0x08, 0x08, 0x2A, 0x1C, 0x08 }
};

static void selectDisplay(Ili9341 *tft, bool active)
{
    HAL_GPIO_WritePin(tft->csPort, tft->csPin,
                      active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

static void sendCommand(Ili9341 *tft, uint8_t command)
{
    HAL_GPIO_WritePin(tft->dcPort, tft->dcPin, GPIO_PIN_RESET);
    selectDisplay(tft, true);
    HAL_SPI_Transmit(tft->spi, &command, 1, SPI_TIMEOUT_MS);
    selectDisplay(tft, false);
}

static void sendData(Ili9341 *tft, const uint8_t *data, uint16_t len)
{
    HAL_GPIO_WritePin(tft->dcPort, tft->dcPin, GPIO_PIN_SET);
    selectDisplay(tft, true);
    HAL_SPI_Transmit(tft->spi, (uint8_t *)data, len, SPI_TIMEOUT_MS);
    selectDisplay(tft, false);
}

static void sendByte(Ili9341 *tft, uint8_t value)
{
    sendData(tft, &value, 1);
}

/* Задать прямоугольное окно, в которое ляжет следующий Memory Write */
static void setWindow(Ili9341 *tft, uint16_t x, uint16_t y,
                      uint16_t width, uint16_t height)
{
    uint8_t column[4] = {
        (uint8_t)(x >> 8), (uint8_t)x,
        (uint8_t)((x + width - 1U) >> 8), (uint8_t)(x + width - 1U)
    };
    uint8_t page[4] = {
        (uint8_t)(y >> 8), (uint8_t)y,
        (uint8_t)((y + height - 1U) >> 8), (uint8_t)(y + height - 1U)
    };

    sendCommand(tft, CMD_COLUMN_ADDRESS);
    sendData(tft, column, sizeof(column));
    sendCommand(tft, CMD_PAGE_ADDRESS);
    sendData(tft, page, sizeof(page));
    sendCommand(tft, CMD_MEMORY_WRITE);
}

void ili9341Init(Ili9341 *tft, SPI_HandleTypeDef *spi,
                 GPIO_TypeDef *csPort, uint16_t csPin,
                 GPIO_TypeDef *dcPort, uint16_t dcPin,
                 GPIO_TypeDef *rstPort, uint16_t rstPin)
{
    tft->spi = spi;
    tft->csPort = csPort;
    tft->csPin = csPin;
    tft->dcPort = dcPort;
    tft->dcPin = dcPin;
    tft->rstPort = rstPort;
    tft->rstPin = rstPin;
    tft->hasTouch = false;

    selectDisplay(tft, false);

    /* Аппаратный сброс */
    HAL_GPIO_WritePin(rstPort, rstPin, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(rstPort, rstPin, GPIO_PIN_SET);
    HAL_Delay(120);

    sendCommand(tft, CMD_RESET);
    HAL_Delay(10);

    sendCommand(tft, CMD_SLEEP_OUT);
    HAL_Delay(120);

    /* Формат пикселя: 16 бит на точку */
    sendCommand(tft, CMD_PIXEL_FORMAT);
    sendByte(tft, 0x55);

    /* Ориентация: книжная, начало координат в левом верхнем углу */
    sendCommand(tft, CMD_MEMORY_ACCESS);
    sendByte(tft, 0x48);

    sendCommand(tft, CMD_DISPLAY_ON);

    ili9341Fill(tft, ILI9341_BLACK);
}

void ili9341InitTouch(Ili9341 *tft, GPIO_TypeDef *tcsPort, uint16_t tcsPin,
                      uint32_t touchPrescaler)
{
    tft->tcsPort = tcsPort;
    tft->tcsPin = tcsPin;
    tft->touchPrescaler = touchPrescaler;
    tft->hasTouch = true;

    HAL_GPIO_WritePin(tcsPort, tcsPin, GPIO_PIN_SET);
}

void ili9341FillRect(Ili9341 *tft, uint16_t x, uint16_t y,
                     uint16_t width, uint16_t height, uint16_t color)
{
    uint8_t pixel[2] = { (uint8_t)(color >> 8), (uint8_t)color };
    uint32_t count = (uint32_t)width * height;
    uint32_t i;

    if (width == 0U || height == 0U || x >= ILI9341_WIDTH || y >= ILI9341_HEIGHT) {
        return;
    }

    setWindow(tft, x, y, width, height);

    HAL_GPIO_WritePin(tft->dcPort, tft->dcPin, GPIO_PIN_SET);
    selectDisplay(tft, true);
    for (i = 0; i < count; i++) {
        HAL_SPI_Transmit(tft->spi, pixel, sizeof(pixel), SPI_TIMEOUT_MS);
    }
    selectDisplay(tft, false);
}

void ili9341Fill(Ili9341 *tft, uint16_t color)
{
    ili9341FillRect(tft, 0, 0, ILI9341_WIDTH, ILI9341_HEIGHT, color);
}

void ili9341DrawPixel(Ili9341 *tft, uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= ILI9341_WIDTH || y >= ILI9341_HEIGHT) {
        return;
    }

    ili9341FillRect(tft, x, y, 1, 1, color);
}

void ili9341DrawChar(Ili9341 *tft, uint16_t x, uint16_t y, char symbol,
                     uint16_t color, uint16_t background)
{
    uint8_t column;
    uint8_t row;

    if (symbol < ' ' || symbol > '~') {
        symbol = ' ';
    }

    for (column = 0; column < 5U; column++) {
        uint8_t bits = font5x7[(uint8_t)symbol - (uint8_t)' '][column];

        for (row = 0; row < 8U; row++) {
            uint16_t pixel = (row < 7U && (bits & (uint8_t)(1U << row)) != 0U)
                           ? color : background;
            ili9341DrawPixel(tft, (uint16_t)(x + column), (uint16_t)(y + row), pixel);
        }
    }

    /* столбец просвета между символами */
    for (row = 0; row < 8U; row++) {
        ili9341DrawPixel(tft, (uint16_t)(x + 5U), (uint16_t)(y + row), background);
    }
}

void ili9341DrawString(Ili9341 *tft, uint16_t x, uint16_t y, const char *text,
                       uint16_t color, uint16_t background)
{
    while (*text != '\0') {
        if (x > ILI9341_WIDTH - ILI9341_FONT_WIDTH) {
            break;
        }
        ili9341DrawChar(tft, x, y, *text, color, background);
        x = (uint16_t)(x + ILI9341_FONT_WIDTH);
        text++;
    }
}

/* Прочитать одну ось тачскрина. Команда задаёт ось, ответ - 12 бит. */
static uint16_t readTouchAxis(Ili9341 *tft, uint8_t command)
{
    uint8_t tx[3] = { command, 0, 0 };
    uint8_t rx[3] = { 0, 0, 0 };

    HAL_GPIO_WritePin(tft->tcsPort, tft->tcsPin, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(tft->spi, tx, rx, sizeof(tx), SPI_TIMEOUT_MS);
    HAL_GPIO_WritePin(tft->tcsPort, tft->tcsPin, GPIO_PIN_SET);

    return (uint16_t)(((uint16_t)rx[1] << 4) | (rx[2] >> 4));
}

/* Пересчитать сырое показание оси в пиксели экрана */
static uint16_t scaleToScreen(uint16_t raw, uint16_t rawMin, uint16_t rawMax,
                              uint16_t screenMax)
{
    if (raw <= rawMin) {
        return 0;
    }
    if (raw >= rawMax) {
        return (uint16_t)(screenMax - 1U);
    }

    return (uint16_t)((uint32_t)(raw - rawMin) * (screenMax - 1U) / (rawMax - rawMin));
}

bool ili9341ReadTouch(Ili9341 *tft, Ili9341Point *point)
{
    uint16_t pressure;
    uint16_t rawX;
    uint16_t rawY;
    uint32_t savedPrescaler;

    if (!tft->hasTouch) {
        return false;
    }

    /* Тачскрин требует более низкой скорости SPI, чем дисплей */
    savedPrescaler = tft->spi->Init.BaudRatePrescaler;
    tft->spi->Init.BaudRatePrescaler = tft->touchPrescaler;
    HAL_SPI_Init(tft->spi);

    pressure = readTouchAxis(tft, TOUCH_CMD_Z);
    rawX = readTouchAxis(tft, TOUCH_CMD_X);
    rawY = readTouchAxis(tft, TOUCH_CMD_Y);

    tft->spi->Init.BaudRatePrescaler = savedPrescaler;
    HAL_SPI_Init(tft->spi);

    if (pressure < TOUCH_PRESSURE_MIN) {
        return false;
    }

    point->x = scaleToScreen(rawX, TOUCH_X_MIN, TOUCH_X_MAX, ILI9341_WIDTH);
    point->y = scaleToScreen(rawY, TOUCH_Y_MIN, TOUCH_Y_MAX, ILI9341_HEIGHT);

    return true;
}
