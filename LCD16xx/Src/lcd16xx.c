#include "lcd16xx.h"

/* ---------- Внутренние константы ---------- */

/* Биты PCF8574 */
#define LCD_RS 0x01U  /* Register Select */
#define LCD_RW 0x02U  /* Read/Write */
#define LCD_E  0x04U  /* Enable */
#define LCD_BL 0x08U  /* Backlight */

/* Команды HD44780 */
#define LCD_CMD_CLEAR       0x01U
#define LCD_CMD_HOME        0x02U
#define LCD_CMD_ENTRY_MODE  0x06U
#define LCD_CMD_DISPLAY_OFF 0x08U
#define LCD_CMD_DISPLAY_ON  0x0CU
#define LCD_CMD_FUNCTION_SET 0x28U  /* 4-бит, 2 строки, 5x8 */
#define LCD_CMD_SET_DDRAM   0x80U

/* ---------- Внутренние функции ---------- */

static HAL_StatusTypeDef lcd_sendNibble(const Lcd16xx *lcd, uint8_t nibble, uint8_t rs)
{
    uint8_t data = (uint8_t)((nibble & 0x0FU) << 4);
    if (rs) {
        data |= LCD_RS;
    }
    if (lcd->backlight) {
        data |= LCD_BL;
    }

    /* Устанавливаем E */
    uint8_t withE = data | LCD_E;
    if (HAL_I2C_Master_Transmit(lcd->i2c, (uint16_t)(lcd->address << 1), &withE, 1, 10) != HAL_OK) {
        return HAL_ERROR;
    }

    /* Сбрасываем E */
    if (HAL_I2C_Master_Transmit(lcd->i2c, (uint16_t)(lcd->address << 1), &data, 1, 10) != HAL_OK) {
        return HAL_ERROR;
    }

    return HAL_OK;
}

static HAL_StatusTypeDef lcd_sendByte(const Lcd16xx *lcd, uint8_t byte, uint8_t rs)
{
    if (lcd_sendNibble(lcd, (uint8_t)(byte >> 4), rs) != HAL_OK) {
        return HAL_ERROR;
    }
    return lcd_sendNibble(lcd, (uint8_t)(byte & 0x0FU), rs);
}

static HAL_StatusTypeDef lcd_writeCommand(const Lcd16xx *lcd, uint8_t cmd)
{
    return lcd_sendByte(lcd, cmd, 0);
}

static HAL_StatusTypeDef lcd_writeData(const Lcd16xx *lcd, uint8_t data)
{
    return lcd_sendByte(lcd, data, 1);
}

/* ---------- Публичные функции ---------- */

HAL_StatusTypeDef Lcd16xx_Init(Lcd16xx *lcd, I2C_HandleTypeDef *i2c,
                             uint8_t address, Lcd16xxType type)
{
    if (lcd == NULL || i2c == NULL) {
        return HAL_ERROR;
    }
    if (address < 0x08U || address > 0x77U) {
        return HAL_ERROR;
    }

    lcd->i2c = i2c;
    lcd->address = address;
    lcd->backlight = 1;  /* подсветка включена по умолчанию */
    lcd->type = type;

    HAL_Delay(50);  /* ожидание питания дисплея */

    /* Последовательность инициализации 4-битного режима */
    lcd_sendNibble(lcd, 0x03, 0);
    HAL_Delay(5);
    lcd_sendNibble(lcd, 0x03, 0);
    HAL_Delay(1);
    lcd_sendNibble(lcd, 0x03, 0);
    lcd_sendNibble(lcd, 0x02, 0);  /* переход в 4-битный режим */

    /* Настройка дисплея. Бит N один и тот же для двух и четырёх строк:
       у 1604 вторая пара строк включается раскладкой памяти, а не им. */
    lcd_writeCommand(lcd, LCD_CMD_FUNCTION_SET);
    lcd_writeCommand(lcd, LCD_CMD_DISPLAY_OFF);
    lcd_writeCommand(lcd, LCD_CMD_CLEAR);
    HAL_Delay(LCD16XX_CLEAR_DELAY_MS);
    lcd_writeCommand(lcd, LCD_CMD_ENTRY_MODE);
    lcd_writeCommand(lcd, LCD_CMD_DISPLAY_ON);

    return HAL_OK;
}

HAL_StatusTypeDef Lcd16xx_Clear(const Lcd16xx *lcd)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    if (lcd_writeCommand(lcd, LCD_CMD_CLEAR) != HAL_OK) {
        return HAL_ERROR;
    }
    HAL_Delay(LCD16XX_CLEAR_DELAY_MS);
    return HAL_OK;
}

HAL_StatusTypeDef Lcd16xx_Home(const Lcd16xx *lcd)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    if (lcd_writeCommand(lcd, LCD_CMD_HOME) != HAL_OK) {
        return HAL_ERROR;
    }
    HAL_Delay(LCD16XX_CLEAR_DELAY_MS);
    return HAL_OK;
}

HAL_StatusTypeDef Lcd16xx_SetCursor(const Lcd16xx *lcd, uint8_t col, uint8_t row)
{
    /* 1602 хранит строки с адресов 0x00 и 0x40.
       1604 занимает в памяти четыре строки по 20 символов: видимые 16
       идут с адресов 0x00, 0x40, 0x14 и 0x54. */
    static const uint8_t rows1602[] = { 0x00U, 0x40U };
    static const uint8_t rows1604[] = { 0x00U, 0x40U, 0x14U, 0x54U };
    uint8_t lastRow = (lcd->type == LCD16XX_1604) ? 3U : 1U;
    const uint8_t *rows = (lcd->type == LCD16XX_1604) ? rows1604 : rows1602;

    if (lcd == NULL || col > 15U || row > lastRow) {
        return HAL_ERROR;
    }

    return lcd_writeCommand(lcd, (uint8_t)(LCD_CMD_SET_DDRAM | (rows[row] + col)));
}

HAL_StatusTypeDef Lcd16xx_Print(const Lcd16xx *lcd, const char *str)
{
    if (lcd == NULL || str == NULL) {
        return HAL_ERROR;
    }
    while (*str) {
        if (lcd_writeData(lcd, (uint8_t)*str++) != HAL_OK) {
            return HAL_ERROR;
        }
    }
    return HAL_OK;
}

HAL_StatusTypeDef Lcd16xx_PrintAt(const Lcd16xx *lcd, uint8_t col, uint8_t row, const char *str)
{
    if (Lcd16xx_SetCursor(lcd, col, row) != HAL_OK) {
        return HAL_ERROR;
    }
    return Lcd16xx_Print(lcd, str);
}

HAL_StatusTypeDef Lcd16xx_Backlight(const Lcd16xx *lcd, bool on)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    Lcd16xx *mutable_lcd = (Lcd16xx *)lcd;
    mutable_lcd->backlight = on ? 1U : 0U;

    /* Отправляем пустой байт, чтобы обновить состояние подсветки */
    uint8_t data = lcd->backlight ? LCD_BL : 0;
    return HAL_I2C_Master_Transmit(lcd->i2c, (uint16_t)(lcd->address << 1), &data, 1, 10);
}

HAL_StatusTypeDef Lcd16xx_Display(const Lcd16xx *lcd, bool on)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    uint8_t cmd = on ? LCD_CMD_DISPLAY_ON : LCD_CMD_DISPLAY_OFF;
    return lcd_writeCommand(lcd, cmd);
}

HAL_StatusTypeDef Lcd16xx_Cursor(const Lcd16xx *lcd, bool on)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    uint8_t cmd = on ? (LCD_CMD_DISPLAY_ON | 0x02U) : LCD_CMD_DISPLAY_ON;
    return lcd_writeCommand(lcd, cmd);
}

HAL_StatusTypeDef Lcd16xx_Blink(const Lcd16xx *lcd, bool on)
{
    if (lcd == NULL) {
        return HAL_ERROR;
    }
    uint8_t cmd = on ? (LCD_CMD_DISPLAY_ON | 0x01U) : LCD_CMD_DISPLAY_ON;
    return lcd_writeCommand(lcd, cmd);
}

HAL_StatusTypeDef Lcd16xx_CreateChar(const Lcd16xx *lcd, uint8_t location, const uint8_t charmap[])
{
    if (lcd == NULL || charmap == NULL || location > 7U) {
        return HAL_ERROR;
    }

    /* Адрес CGRAM: 0x40 + (location * 8) */
    uint8_t addr = (uint8_t)(0x40U + (location * 8U));
    if (lcd_writeCommand(lcd, addr) != HAL_OK) {
        return HAL_ERROR;
    }

    for (uint8_t i = 0; i < 8U; i++) {
        if (lcd_writeData(lcd, charmap[i]) != HAL_OK) {
            return HAL_ERROR;
        }
    }

    return HAL_OK;
}