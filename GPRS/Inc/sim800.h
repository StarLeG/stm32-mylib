#ifndef SIM800_H
#define SIM800_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для GSM-модуля SIM800L (UART, AT-команды). Сеть, SMS
    (отправка и приём по уведомлению), базовый набор для звонков.

    ВАЖНО ПРО ПОДКЛЮЧЕНИЕ - САМАЯ ЧАСТАЯ ПРИЧИНА "МОДУЛЬ НЕ РАБОТАЕТ"

    1. Питание - это критично, не как у ESP-01!
       SIM800L нужно 3.4-4.4 В (НЕ 3.3 В!), обычно используют 4.0 В.
       От стабилизатора 3.3 В платы STM32 он работать не будет вовсе
       или будет работать нестабильно.
       Во время передачи модуль даёт импульсы тока ДО 2 А на частоте
       около 217 Гц (это особенность GSM/TDMA, а не разовый бросок) -
       обычный маломощный стабилизатор с этим не справится, даже если
       формально выдаёт нужное напряжение.
       Нужен отдельный понижающий преобразователь (например, на MP1584)
       на 4.0 В, способный отдавать пиковый ток от 2 А, запитанный от
       отдельного источника 5 В (не от USB-порта отладчика).
       ОБЯЗАТЕЛЬНО поставьте конденсатор большой ёмкости (1000-3300 мкФ,
       низкое ESR) прямо на выводах питания модуля - без него модуль
       будет самопроизвольно перезагружаться точно в момент передачи
       (регистрация в сети, отправка SMS) - это самая частая жалоба
       на SIM800L в интернете, и в 9 случаях из 10 дело именно в этом.

    2. Логический уровень UART
       У SIM800L уровни UART привязаны к его питанию (~4 В), а не
       фиксированы на 3.3 В, как можно подумать. Направление STM32 TX ->
       SIM800L RX обычно работает без делителя (3.3 В модуль распознаёт
       как логическую единицу). Направление SIM800L TX -> STM32 RX -
       более рискованное: модуль может выдавать более высокий уровень,
       чем рассчитан вход STM32. На практике многие подключают напрямую
       и это работает, но не на 100% плат - если есть сомнения или видите
       нестабильный приём, поставьте делитель напряжения (например,
       2x10 кОм) на линии SIM800L TX -> STM32 RX.

    3. SIM-карта и антенна
       Вставьте активную SIM-карту. Если на карте установлен PIN-код,
       до всех остальных команд отправьте AT+CPIN=<код>, иначе сеть и
       SMS работать не будут. Подключите антенну (разъём IPEX/u.FL) -
       без неё модуль не зарегистрируется в сети или будет делать это
       очень долго и ненадёжно.

    4. PWRKEY
       У части плат модуль включается сразу при подаче VCC, у части
       нужен короткий импульс низкого уровня на PWRKEY для включения -
       проверьте свою плату (если через 3-5 с после питания AT не
       отвечает вообще - скорее всего, нужен этот импульс).

    5. CubeMX
       USARTx: Asynchronous, 8N1, скорость обычно 9600 (проверьте
       espTest()-подобной проверкой AT, как в примере).

    6. Файлы
       sim800.h в Core/Inc, sim800.c в Core/Src.
       Для CMake добавить Core/Src/sim800.c в target_sources().

    7. Запуск и сеть
       Sim800 sim;
       sim800Init(&sim, &huart3);

       HAL_Delay(3000);                      дать модулю время на старт
       sim800Test(&sim, 1000);               проверка связи, ждём "OK"
       sim800WaitForNetwork(&sim, 30000);     регистрация в сети, до 30 с

       uint8_t rssi;
       sim800GetSignalQuality(&sim, &rssi, 1000);  0..31 (больше - лучше), 99 - нет данных

    8. Отправка SMS
       sim800SendSms(&sim, "+79991234567", "Привет с STM32!", 10000);

    9. Приём SMS (по уведомлению, без постоянного опроса всех сообщений)
       sim800EnableSmsNotify(&sim, 1000);    один раз при старте

       В цикле while (1):
       char sender[20], text[140];
       if (sim800CheckIncomingSms(&sim, sender, sizeof(sender),
                                  text, sizeof(text), 100)) {
           ... пришло новое SMS от sender с текстом text ...
       }

    10. Звонки (минимальный набор)
        sim800Dial(&sim, "+79991234567", 5000);   позвонить
        sim800AnswerCall(&sim, 2000);             принять входящий
        sim800HangUp(&sim, 2000);                 сбросить/положить трубку
        if (sim800CheckIncomingCall(&sim, 100)) { ... идёт входящий звонок ... }

    11. Если не работает
        AT не отвечает вовсе: проверить PWRKEY (см. пункт 4), питание
        (пункт 1 - без достаточного конденсатора модуль может даже не
        стартовать до конца), скорость UART.
        Сеть не регистрируется (sim800WaitForNetwork таймаут): нет
        антенны, не вставлена/заблокирована SIM-карта, нет PIN
        (см. пункт 3), слабый сигнал в помещении.
        SMS не отправляется: номер телефона в международном формате
        (+код_страны...), SIM-карта поддерживает SMS (не "только данные").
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
    SIM800_OK = 0,
    SIM800_TIMEOUT, /* модуль не ответил за отведённое время */
    SIM800_ERROR    /* модуль явно ответил ERROR или формат ответа не распознан */
} Sim800Status;

typedef struct {
    UART_HandleTypeDef *huart;
} Sim800;

void sim800Init(Sim800 *sim, UART_HandleTypeDef *huart);

/* Проверка связи - отправляет "AT", ждём "OK" */
Sim800Status sim800Test(Sim800 *sim, uint32_t timeoutMs);

/* Отправить произвольную AT-команду (без \r\n - добавляется сама) и
   получить текстовый ответ. response может быть NULL, если не нужен. */
Sim800Status sim800SendCommand(Sim800 *sim, const char *command,
                               char *response, uint16_t responseSize,
                               uint32_t timeoutMs);

/* ---------- Сеть ---------- */

/* Дождаться регистрации в сотовой сети (дом/роуминг). Обычно несколько
   секунд, иногда до 30-60 с при слабом сигнале. */
Sim800Status sim800WaitForNetwork(Sim800 *sim, uint32_t timeoutMs);

/* Уровень сигнала: 0..31 (чем больше, тем лучше), 99 - неизвестно/нет данных */
Sim800Status sim800GetSignalQuality(Sim800 *sim, uint8_t *rssi, uint32_t timeoutMs);

/* ---------- SMS ---------- */

/* Отправить SMS. phoneNumber - в международном формате ("+7..."). */
Sim800Status sim800SendSms(Sim800 *sim, const char *phoneNumber,
                           const char *text, uint32_t timeoutMs);

/* Включить уведомление модуля о новых входящих SMS (вызвать один раз
   при старте) - без этого sim800CheckIncomingSms() ничего не увидит. */
Sim800Status sim800EnableSmsNotify(Sim800 *sim, uint32_t timeoutMs);

/* Проверить и прочитать новое входящее SMS (если за timeoutMs модуль
   прислал уведомление о нём). true, если сообщение получено - sender и
   text заполнены. Прочитанное сообщение удаляется из памяти SIM. */
bool sim800CheckIncomingSms(Sim800 *sim, char *sender, uint16_t senderSize,
                            char *text, uint16_t textSize, uint32_t timeoutMs);

/* ---------- Звонки (минимальный набор) ---------- */

Sim800Status sim800Dial(Sim800 *sim, const char *phoneNumber, uint32_t timeoutMs);
Sim800Status sim800HangUp(Sim800 *sim, uint32_t timeoutMs);
Sim800Status sim800AnswerCall(Sim800 *sim, uint32_t timeoutMs);

/* true, если за timeoutMs модуль прислал "RING" (идёт входящий звонок) */
bool sim800CheckIncomingCall(Sim800 *sim, uint32_t timeoutMs);

#ifdef __cplusplus
}
#endif

#endif /* SIM800_H */
