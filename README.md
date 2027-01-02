# STM32 MyLib

Набор небольших библиотек на C для STM32 (HAL): периферия, датчики и регуляторы.
Каждая библиотека живёт в своей папке и подключается отдельно — берите только то,
что нужно. Описание, подключение и примеры у каждой библиотеки в её собственном `README.md`.

## Библиотеки

| Папка | Что делает | Интерфейс |
|---|---|---|
| [EncButton](EncButton/README.md) | Квадратурный энкодер и кнопка, без блокировок | GPIO, опрос 1 мс |
| [Button](Button/README.md) | Одна кнопка: клик, двойной клик, удержание | GPIO, опрос 1 мс |
| [ds1307](ds1307/README.md) | Часы реального времени DS1307 | I2C |
| [rc522](rc522/README.md) | RFID-модуль RC522, карты ISO 14443A | SPI |
| [EEPROM](EEPROM/README.md) | SPI NOR Flash серии W25Q | SPI |
| [Eth](Eth/README.md) | Ethernet-модуль W5500, TCP-сокеты | SPI |
| [ModBus](ModBus/README.md) | Modbus RTU (RS485) и Modbus TCP | USART, W5500 |
| [Sensor DHT](Sensor%20DHT/README.md) | Датчики DHT11, DHT22, DHT21 | GPIO + таймер |
| [ds18b20](ds18b20/README.md) | Термометры DS18B20, шина 1-Wire | GPIO + таймер |
| [Servo](Servo/README.md) | Сервоприводы SG90, MG90S, MG996R | ШИМ таймера |
| [PID](PID/README.md) | ПИД-регулятор с anti-windup | чистый C |
| [Hyst2](Hyst2/README.md) | Двухступенчатый регулятор с гистерезисом | чистый C |
| [PWMrelay](PWMrelay/README.md) | Низкочастотный ШИМ для реле | GPIO, HAL_GetTick |
| [Bluetooth](Bluetooth/README.md) | Модули HC-05 и HC-06, обмен и AT-настройка | USART |
| [WiFi](WiFi/README.md) | Модуль ESP-01 (ESP8266): Wi-Fi и TCP-клиент | USART |
| [GPRS](GPRS/README.md) | Модуль SIM800L: сеть, SMS и звонки | USART |

## Как подключить

1. Скопируйте папку нужной библиотеки в проект.
2. Положите `.h` в `Core/Inc`, `.c` в `Core/Src` (или оставьте как есть и поправьте пути включения).
3. Добавьте `.c` в сборку — в CMake это `target_sources()`, в STM32CubeIDE файл достаточно добавить в проект.
4. Настройте периферию в STM32CubeMX так, как написано в README библиотеки.

Большинство библиотек написано под STM32F4 HAL и подключает `main.h` из проекта CubeMX,
так что определения GPIO и хэндлы периферии берутся оттуда. PID и Hyst2 от HAL не зависят
и собираются на любом контроллере.

## Требования

- STM32 с HAL (проверялось на STM32F4)
- STM32CubeMX для настройки периферии
- C99

## Лицензия

Код распространяется по лицензии [MIT](LICENSE).

## Автор

Oleg Starinskiy (StarLeG)

Вопросы и ошибки — через Issues на GitHub.
