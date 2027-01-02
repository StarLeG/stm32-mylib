# Bluetooth

Библиотека для Bluetooth-модулей HC-05 и HC-06 на STM32 (HAL). Это классический
Bluetooth SPP: после сопряжения модуль выглядит как обычный UART, «виртуальный COM-порт».

Два режима. В рабочем данные просто уходят и приходят через `btSend()` и `btReceive()`.
Настройка имени, PIN и скорости — AT-командами, обычно один раз на столе. У HC-05 и HC-06
вход в AT-режим устроен по-разному, и библиотека это учитывает.

`btReceive()` и AT-команды ждут ответ в вызывающем коде, поэтому их вызывают из главного
цикла, а не из прерывания.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/bt_module.h` | Публичный API |
| `Src/bt_module.c` | Реализация |
| `Example/bt_data_example.c` | Обмен данными с уже настроенным HC-06 |
| `Example/bt_hc05_setup_example.c` | Разовая настройка HC-05: имя, PIN, роль ведомого |

Положите заголовок в `Core/Inc`, исходник в `Core/Src` и добавьте его в сборку
(`target_sources()` в CMake или в проект STM32CubeIDE).

## Подключение

Провода UART идут крест-накрест: TX модуля на RX USART, RX модуля на TX USART. Общий GND
обязателен.

Готовые платы с регулятором на борту питаются от 3,6–6 В на VCC. «Голый» модуль без платы —
строго 3,3 В. Логика STM32 тоже 3,3 В, поэтому делитель на RX модуля не нужен: уровни
и так совпадают. На Arduino с 5 В логикой он был бы обязателен.

В STM32CubeMX USART настраивается как `Asynchronous`, 8N1. Рабочая скорость — та, что
выставлена на модуле, обычно 9600. EXTI не нужен.

## HC-05 и HC-06

| | HC-06 | HC-05 |
|---|---|---|
| Роль | Только ведомый | Ведомый или ведущий (`btSetRole()`) |
| AT-режим | Сам понимает команды на рабочей скорости, пока к нему никто не подключён | Классический режим всегда на 38400 |
| KEY/EN | Не нужен, в `btInit()` передаётся `NULL` | Высокий уровень на KEY/EN и перезагрузка питания |

У HC-05 без перезагрузки питания с уже поднятым KEY/EN многие платы в AT-режим не входят.
Это особенность модуля, программно её не обойти: `btEnterAtMode()` только поднимает вывод,
а питание перезагружаете сами — кнопкой или отключив и подключив VCC. KEY/EN можно не
подключать к GPIO и держать перемычкой, тогда в `btInit()` тоже передаётся `NULL`.

У клонов HC-06 синтаксис AT-команд сильно отличается между прошивками: где-то нужен знак
`=`, где-то нет. Если `btSetName()` и `btSetPin()` не сработали, отправьте точную команду
из документации на ваш модуль через `btSendCommand()`.

Вывод STATE есть не на всех платах. Если он разведён и передан в `btInit()`,
`btIsConnected()` скажет, есть ли сейчас сопряжение. Без вывода функция всегда возвращает
`false`.

## API

```c
void btInit(BtModule *bt, UART_HandleTypeDef *huart, BtModuleType type,
            GPIO_TypeDef *keyPort, uint16_t keyPin,
            GPIO_TypeDef *statePort, uint16_t statePin);

void btSend(BtModule *bt, const uint8_t *data, uint16_t len);
uint16_t btReceive(BtModule *bt, uint8_t *buf, uint16_t maxLen, uint32_t timeoutMs);
bool btIsConnected(BtModule *bt);

void btEnterAtMode(BtModule *bt);          /* поднять KEY/EN, только HC-05 */
void btExitAtMode(BtModule *bt);
void btSetUartBaud(BtModule *bt, uint32_t baud);   /* скорость USART самого STM32 */

BtStatus btSendCommand(BtModule *bt, const char *command,
                       char *response, uint16_t responseSize, uint32_t timeoutMs);
BtStatus btSetName(BtModule *bt, const char *name, uint32_t timeoutMs);
BtStatus btSetPin(BtModule *bt, const char *pinCode, uint32_t timeoutMs);
BtStatus btSetBaudRate(BtModule *bt, uint32_t baud, uint32_t timeoutMs);
BtStatus btSetRole(BtModule *bt, bool master, uint32_t timeoutMs);   /* только HC-05 */
```

`btSetUartBaud()` меняет скорость USART контроллера, а не модуля. Она нужна, чтобы попасть
на 38400 при входе в AT-режим HC-05 и вернуться на рабочую скорость после настройки.
Скорость самого модуля меняет `btSetBaudRate()`.

У HC-06 `btSetBaudRate()` принимает не саму скорость, а её номер в таблице модуля.
Поддерживаются 1200, 2400, 4800, 9600, 19200, 38400, 57600 и 115200; другая скорость
вернёт `BT_INVALID_PARAM`. У HC-05 скорость передаётся как есть (`AT+UART=<скорость>,0,0`).

`btSendCommand()` сама дописывает `\r\n`. Ответ можно не сохранять — передайте `response`
равным `NULL`.

Коды возврата: `BT_OK`, `BT_TIMEOUT` (модуль не ответил), `BT_INVALID_PARAM`,
`BT_NOT_SUPPORTED` (команда недоступна для этого модуля — например, роль у HC-06).

## Пример: обмен данными

HC-06 уже настроен и сопряжён. Пришедшее с телефона отправляется обратно.

```c
#include "bt_module.h"

extern UART_HandleTypeDef huart3;
static BtModule bt;

/* после MX_USART3_UART_Init() */
btInit(&bt, &huart3, BT_HC06, NULL, 0, NULL, 0);

/* в цикле while (1) */
uint8_t buf[64];
uint16_t len = btReceive(&bt, buf, sizeof(buf), 50);
if (len > 0U) {
    btSend(&bt, buf, len);
}
```

Полный пример — в `Example/bt_data_example.c`.

## Пример: разовая настройка HC-05

Выполняется один раз на столе, не в обычном рабочем цикле.

```c
btInit(&bt, &huart3, BT_HC05, KEY_GPIO_Port, KEY_Pin, NULL, 0);

btEnterAtMode(&bt);          /* поднять KEY, затем вручную перезагрузить питание модуля */
btSetUartBaud(&bt, 38400);   /* классический AT-режим HC-05 всегда на 38400 */

btSendCommand(&bt, "AT", response, sizeof(response), 500);   /* ждём "OK" */
btSetName(&bt, "MyRobot", 500);
btSetPin(&bt, "1234", 500);
btSetRole(&bt, false, 500);  /* false — ведомый, обычный режим для телефона */

btExitAtMode(&bt);
btSetUartBaud(&bt, 9600);    /* рабочая скорость модуля по умолчанию */
```

Полный пример — в `Example/bt_hc05_setup_example.c`.

HC-06 настраивается проще: AT-режим отдельно включать не нужно, скорость USART не меняется.

```c
btInit(&bt, &huart3, BT_HC06, NULL, 0, NULL, 0);
btSetName(&bt, "MyDevice", 500);
btSetPin(&bt, "1234", 500);
```

## Если не работает

- AT-команды HC-05 не отвечают — модуль не перезагружали с уже поднятым KEY/EN или USART
  не переключили на 38400 через `btSetUartBaud()`.
- AT-команды HC-06 не отвечают — к модулю уже подключено другое Bluetooth-устройство.
  Пока оно в паре, AT-режим недоступен.
- Данные приходят «кракозябрами» — скорость UART модуля и USART не совпадают. Частые
  варианты: 9600, 38400, 115200.
- `btSetName()` на клоне HC-06 ничего не меняет — у этой прошивки другой синтаксис.
  Отправьте команду из документации модуля через `btSendCommand()`.
