#ifndef BT_MODULE_H
#define BT_MODULE_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для Bluetooth-модулей HC-05 и HC-06 (UART, классический
    Bluetooth SPP - "виртуальный COM-порт").

    КАК ПОЛЬЗОВАТЬСЯ

    1. Подключение
       Модуль TX -> вывод RX вашего USART
       Модуль RX -> вывод TX вашего USART   (именно крест-накрест)
       Общий GND обязателен.
       Питание: у большинства готовых плат (с регулятором на борту) -
       3.6-6 В на VCC. У "голых" модулей без платы - строго 3.3 В.
       Для STM32 (логика 3.3 В) делитель на RX модуля НЕ нужен - в
       отличие от Arduino с его 5 В логикой, тут уровни и так совпадают.

    2. HC-05: вывод KEY/EN (перевод в режим настройки AT)
       Чтобы войти в классический режим AT (скорость настройки ВСЕГДА
       38400, независимо от рабочей скорости модуля):
       - подать высокий уровень на KEY/EN
       - подать (или перезагрузить) питание модуля, удерживая KEY/EN высоким
       Без перезагрузки питания многие платы в AT-режим не войдут -
       это особенность самого модуля, программно это не обойти.
       KEY/EN можно и не подключать к GPIO, если управляете им вручную
       перемычкой - тогда передайте NULL вместо keyPort.

    3. HC-06: AT-режим отдельно включать не нужно
       HC-06 сам понимает AT-команды на рабочей скорости UART, пока к
       нему не подключилось Bluetooth-устройство - KEY/EN не нужен
       (параметр keyPort можно передать NULL).
       ВАЖНО: синтаксис AT-команд у клонов HC-06 сильно отличается
       между прошивками (где-то нужен знак "=", где-то нет). Если
       готовые функции (btSetName/btSetPin и т.п.) не сработали - пришлите
       точный синтаксис из документации на ваш конкретный модуль и
       отправьте команду напрямую через btSendCommand().

    4. CubeMX
       USARTx: Asynchronous, 8N1. Рабочая скорость - какую выставили на
       модуле (обычно 9600 по умолчанию). Для входа в AT-режим HC-05
       скорость нужно сменить на 38400 - см. btSetUartBaud() ниже.
       KEY/EN и STATE (если используете) - обычные GPIO_Output/Input.

    5. Файлы
       bt_module.h в Core/Inc, bt_module.c в Core/Src.
       Для CMake добавить Core/Src/bt_module.c в target_sources().

    6. Обычная работа (передача данных, модуль уже настроен и в паре)
       BtModule bt;
       btInit(&bt, &huart3, BT_HC06, NULL, 0, NULL, 0);
                                     KEY/EN не используем   STATE не используем

       btSend(&bt, (uint8_t *)"hello\r\n", 7);

       uint8_t buf[64];
       uint16_t len = btReceive(&bt, buf, sizeof(buf), 100);
       if (len > 0) { ... buf[0..len-1] ... }

    7. Настройка модуля (имя, PIN, скорость) - один раз, обычно на столе
       HC-06 (AT-режим на рабочей скорости модуля, менять UART не нужно):
       BtModule bt;
       btInit(&bt, &huart3, BT_HC06, NULL, 0, NULL, 0);
       btSetName(&bt, "MyDevice", 500);
       btSetPin(&bt, "1234", 500);

       HC-05 (нужно войти в AT-режим на 38400):
       BtModule bt;
       btInit(&bt, &huart3, BT_HC05, KEY_GPIO_Port, KEY_Pin, NULL, 0);
       btEnterAtMode(&bt);             поднимает KEY - перезагрузите модуль
                                        (кнопкой/тумблером питания) вручную
       btSetUartBaud(&bt, 38400);      переключаем сам STM32 USART на 38400
       btSetName(&bt, "MyDevice", 500);
       btSetRole(&bt, false, 500);     false - ведомый (slave), true - ведущий
       btExitAtMode(&bt);
       btSetUartBaud(&bt, 9600);       возвращаем рабочую скорость модуля

    8. Проверка соединения (если у платы разведён вывод STATE)
       bool connected = btIsConnected(&bt);   false, если statePort == NULL

    9. Если не работает
       AT-команды не отвечают: для HC-05 - не забыли перезагрузить модуль
       с поднятым KEY и переключить USART на 38400? Для HC-06 - возможно,
       к модулю уже подключено другое Bluetooth-устройство (тогда AT-режим
       недоступен, нужно отключиться).
       Данные идут "кракозябрами": не совпадает скорость UART модуля и
       вашего btInit() - проверьте текущую скорость модуля через
       документацию или попробуйте частые варианты (9600/38400/115200).
*/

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

typedef enum {
    BT_HC06 = 0,
    BT_HC05
} BtModuleType;

typedef enum {
    BT_OK = 0,
    BT_TIMEOUT,        /* модуль не ответил */
    BT_INVALID_PARAM,
    BT_NOT_SUPPORTED   /* команда недоступна для этого типа модуля */
} BtStatus;

typedef struct {
    UART_HandleTypeDef *huart;
    BtModuleType type;

    GPIO_TypeDef *keyPort; /* вывод KEY/EN (только HC-05), можно NULL */
    uint16_t keyPin;

    GPIO_TypeDef *statePort; /* вывод STATE (есть не на всех платах), можно NULL */
    uint16_t statePin;
} BtModule;

void btInit(BtModule *bt, UART_HandleTypeDef *huart, BtModuleType type,
           GPIO_TypeDef *keyPort, uint16_t keyPin,
           GPIO_TypeDef *statePort, uint16_t statePin);

/* ---------- Режим настройки (AT-команды) ---------- */

/* Поднять KEY/EN (только HC-05) - после этого нужно перезагрузить питание
   модуля вручную, чтобы он действительно вошёл в AT-режим на 38400 */
void btEnterAtMode(BtModule *bt);

/* Опустить KEY/EN - вернуться в обычный режим работы */
void btExitAtMode(BtModule *bt);

/* Сменить скорость UART у САМОГО STM32 (не модуля!) - нужно при входе
   в AT-режим HC-05 (38400) и при возврате на рабочую скорость */
void btSetUartBaud(BtModule *bt, uint32_t baud);

/* Отправить произвольную AT-команду (без \r\n - добавляется сама) и
   получить текстовый ответ. response может быть NULL, если ответ не нужен. */
BtStatus btSendCommand(BtModule *bt, const char *command,
                       char *response, uint16_t responseSize,
                       uint32_t timeoutMs);

/* Удобные обёртки над типичными командами настройки.
   У клонов HC-06 синтаксис может отличаться - см. пункт 3 выше. */
BtStatus btSetName(BtModule *bt, const char *name, uint32_t timeoutMs);
BtStatus btSetPin(BtModule *bt, const char *pinCode, uint32_t timeoutMs);
BtStatus btSetBaudRate(BtModule *bt, uint32_t baud, uint32_t timeoutMs);
BtStatus btSetRole(BtModule *bt, bool master, uint32_t timeoutMs); /* только HC-05 */

/* ---------- Обычная работа (передача данных) ---------- */

void btSend(BtModule *bt, const uint8_t *data, uint16_t len);
uint16_t btReceive(BtModule *bt, uint8_t *buf, uint16_t maxLen, uint32_t timeoutMs);

/* true, если подключено Bluetooth-устройство (только если разведён
   вывод STATE и statePort задан в btInit()) */
bool btIsConnected(BtModule *bt);

#ifdef __cplusplus
}
#endif

#endif /* BT_MODULE_H */
