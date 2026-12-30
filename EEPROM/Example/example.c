#include "main.h"
#include "w25q/Inc/w25q.h"

extern SPI_HandleTypeDef hspi1;

W25Q_Handle flash;

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_SPI1_Init();

    if (W25Q_Init(&flash, &hspi1, FLASH_CS_GPIO_Port, FLASH_CS_Pin) != W25Q_OK) {
        // Ошибка инициализации / чип не отвечает
        Error_Handler();
    }

    uint8_t id[3];
    W25Q_ReadJEDECID(&flash, id);
    // id[0] == 0xEF, id[2] == 0x17 для W25Q64

    // Стереть сектор 0
    W25Q_EraseSector(&flash, 0x000000);
    W25Q_WaitBusy(&flash, 100);

    // Записать 512 байт (автоматически разобьётся на 2 страницы)
    uint8_t data[512];
    for (int i = 0; i < 512; i++) data[i] = (uint8_t)i;
    W25Q_Write(&flash, 0x000000, data, sizeof(data));

    // Прочитать обратно
    uint8_t readback[512];
    W25Q_Read(&flash, 0x000000, readback, sizeof(readback));

    // Сравнить
    for (int i = 0; i < 512; i++) {
        if (readback[i] != data[i]) {
            // Ошибка верификации
            break;
        }
    }

    while (1) { }
}