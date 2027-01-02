#ifndef ESP01_H
#define ESP01_H

/*
    author: Oleg Starinskiy
    date: 30.12.2026

    Библиотека для Wi-Fi модуля ESP-01 (ESP8266, AT-прошивка) - UART.
    Подключение к Wi-Fi сети (режим станции) и работа по TCP в роли
    клиента (режим сервера - AT+CIPSERVER с несколькими соединениями -
    не реализован, формат ответов там другой; скажите, если нужен).

    ВАЖНО ПРО ПОДКЛЮЧЕНИЕ - САМАЯ ЧАСТАЯ ПРИЧИНА "МОДУЛЬ НЕ РАБОТАЕТ"

    1. Питание - НЕ от стабилизатора USB-UART переходника!
       ESP-01 питается строго 3.3 В (5 В сожжёт модуль), но в пике
       потребляет до 300-500 мА во время передачи по радио - дешёвые
       USB-UART адаптеры с маломощным стабилизатором 3.3 В этого не
       вытянут, модуль будет самопроизвольно перезагружаться или не
       выходить на связь. Питайте от отдельного стабилизатора 3.3 В
       не слабее 500-800 мА, поставьте конденсатор 100-470 мкФ прямо
       на выводах питания модуля.

    2. Обязательные выводы
       CH_PD (он же EN) - подтянуть к 3.3 В (через резистор 10 кОм или
       напрямую) - без этого модуль вообще не запустится или будет
       работать нестабильно. На части плат уже подтянут на самой плате -
       проверьте свою.
       GPIO0 - для обычной работы (не для прошивки) должен быть в
       высоком уровне - на части модулей уже подтянут внутри, на
       "голых" модулях может потребоваться внешняя подтяжка.
       RX модуля рассчитан на 3.3 В - для STM32 (логика 3.3 В) делитель
       не нужен, в отличие от Arduino с его 5 В логикой.

    3. Скорость UART и время готовности
       Скорость AT-прошивки по умолчанию отличается от партии к партии -
       встречается и 115200, и 9600. Если espTest() не отвечает "OK" -
       попробуйте другую скорость.
       После подачи питания или AT+RST модулю нужно 2-3 секунды, прежде
       чем он начнёт нормально откликаться - не шлите команды сразу.

    4. CubeMX
       USARTx: Asynchronous, 8N1, скорость - см. пункт 3.

    5. Файлы
       esp01.h в Core/Inc, esp01.c в Core/Src.
       Для CMake добавить Core/Src/esp01.c в target_sources().

    6. Подключение к Wi-Fi
       Esp01 esp;
       espInit(&esp, &huart2);

       espTest(&esp, 1000);                 проверка связи, ждём "OK"
       espJoinAp(&esp, "MySSID", "MyPass1234", 15000);
                                             подключение к сети может
                                             занять до 10-15 секунд

       uint8_t ip[4];
       espGetIp(&esp, ip, 1000);            свой IP-адрес в этой сети

    7. TCP-клиент (сами подключаемся к серверу)
       espTcpConnect(&esp, "192.168.1.10", 502, 5000);
                            можно и доменное имя - модуль сам его
                            резолвит через DNS (в отличие от W5500,
                            тут резолвинг делает сам модуль)

       const uint8_t msg[] = "ping\r\n";
       espTcpSend(&esp, msg, sizeof(msg) - 1, 1000);

       uint8_t buf[128];
       uint16_t len = espTcpReceive(&esp, buf, sizeof(buf), 500);
       if (len > 0) { ... buf[0..len-1] ... }

       espTcpClose(&esp);

    8. Если не работает
       espTest() не отвечает: другая скорость UART (см. пункт 3) или
       модулю не хватает питания (см. пункт 1).
       espJoinAp() вернула ESP_ERROR: неверный пароль/SSID, либо сеть
       работает на 5 ГГц (ESP8266 умеет только 2.4 ГГц).
       espTcpConnect() зависает/таймаут: проверить, что Wi-Fi реально
       подключен (espGetIp() отвечает реальным адресом), брандмауэр/
       роутер не блокирует порт назначения.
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
    ESP_OK = 0,
    ESP_TIMEOUT,  /* модуль не ответил за отведённое время */
    ESP_ERROR     /* модуль явно ответил ERROR/FAIL */
} EspStatus;

typedef struct {
    UART_HandleTypeDef *huart;
    bool connected; /* кэш: было ли TCP-соединение успешно открыто */
} Esp01;

void espInit(Esp01 *esp, UART_HandleTypeDef *huart);

/* Проверка связи - отправляет "AT", ждём "OK" */
EspStatus espTest(Esp01 *esp, uint32_t timeoutMs);

/* Программный сброс модуля (AT+RST). После неё дайте модулю 2-3 с
   перед следующей командой - см. пункт 3 выше. */
EspStatus espReset(Esp01 *esp, uint32_t timeoutMs);

/* Подключиться к Wi-Fi сети в режиме станции. Обычно занимает 5-15 с. */
EspStatus espJoinAp(Esp01 *esp, const char *ssid, const char *password,
                    uint32_t timeoutMs);

/* Получить свой IP-адрес в подключённой сети */
EspStatus espGetIp(Esp01 *esp, uint8_t ip[4], uint32_t timeoutMs);

/* Отправить произвольную AT-команду (без \r\n - добавляется сама) и
   получить текстовый ответ. response может быть NULL, если не нужен. */
EspStatus espSendCommand(Esp01 *esp, const char *command,
                         char *response, uint16_t responseSize,
                         uint32_t timeoutMs);

/* ---------- TCP-клиент ---------- */

/* host - IP-адрес строкой ("192.168.1.10") или доменное имя - модуль
   сам выполняет DNS-резолвинг. */
EspStatus espTcpConnect(Esp01 *esp, const char *host, uint16_t port,
                        uint32_t timeoutMs);

EspStatus espTcpSend(Esp01 *esp, const uint8_t *data, uint16_t len,
                    uint32_t timeoutMs);

/* Проверить, не пришли ли данные (кадр "+IPD,<длина>:..."), и прочитать
   их, если да. 0, если за timeoutMs ничего не пришло. */
uint16_t espTcpReceive(Esp01 *esp, uint8_t *buf, uint16_t maxLen,
                       uint32_t timeoutMs);

void espTcpClose(Esp01 *esp);

/* Кэшированное состояние последнего открытия/закрытия соединения */
bool espTcpIsConnected(Esp01 *esp);

#ifdef __cplusplus
}
#endif

#endif /* ESP01_H */
