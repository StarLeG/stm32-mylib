#ifndef STM32_FAMILY_H
#define STM32_FAMILY_H

/*
    Выбор заголовка HAL по семейству контроллера.

    Семейства объявляют себя по-разному, и библиотека должна понимать оба
    варианта. Новые серии (G0, G4, H7, L4, L5, U5, WB, WL) задают макрос
    STM32xxx прямо в командной строке сборки. Старые (F1, F2, F4, F7, L0, L1)
    задают только конкретный чип, например STM32F411xE, а признак семейства
    STM32F4 объявляют внутри своего заголовка устройства. Поэтому для них
    сначала подключается stm32f4xx.h и только потом проверяется макрос.

    Семейства, которых нет в списке, останавливают компиляцию, а не молча
    подключают чужой HAL.
*/

#if defined(STM32F0xx) || defined(STM32F030x6) || defined(STM32F030x8) || \
    defined(STM32F031x6) || defined(STM32F038xx) || defined(STM32F042x6) || \
    defined(STM32F048xx) || defined(STM32F051x8) || defined(STM32F058xx) || \
    defined(STM32F070x6) || defined(STM32F070xB) || defined(STM32F071xB) || \
    defined(STM32F072xB) || defined(STM32F078xx) || defined(STM32F091xC) || \
    defined(STM32F098xx)
#include "stm32f0xx_hal.h"
#elif defined(STM32G0xx)
#include "stm32g0xx_hal.h"
#elif defined(STM32F1xx) || defined(STM32F100xB) || defined(STM32F100xE) || \
    defined(STM32F101x6) || defined(STM32F101xB) || defined(STM32F101xE) || \
    defined(STM32F101xG) || defined(STM32F102x6) || defined(STM32F102xB) || \
    defined(STM32F103x6) || defined(STM32F103xB) || defined(STM32F103xE) || \
    defined(STM32F103xG) || defined(STM32F105xC) || defined(STM32F107xC)
#include "stm32f1xx_hal.h"
#elif defined(STM32F2xx) || defined(STM32F205xx) || defined(STM32F207xx) || \
    defined(STM32F215xx) || defined(STM32F217xx)
#include "stm32f2xx_hal.h"
#elif defined(STM32F3xx)
#include "stm32f3xx_hal.h"
#elif defined(STM32F4xx) || defined(STM32F401xC) || defined(STM32F401xE) || \
    defined(STM32F405xx) || defined(STM32F407xx) || defined(STM32F410Cx) || \
    defined(STM32F410Rx) || defined(STM32F410Tx) || defined(STM32F411xE) || \
    defined(STM32F412Cx) || defined(STM32F412Rx) || defined(STM32F412Vx) || \
    defined(STM32F412Zx) || defined(STM32F413xx) || defined(STM32F415xx) || \
    defined(STM32F417xx) || defined(STM32F423xx) || defined(STM32F427xx) || \
    defined(STM32F429xx) || defined(STM32F437xx) || defined(STM32F439xx) || \
    defined(STM32F446xx) || defined(STM32F469xx) || defined(STM32F479xx)
#include "stm32f4xx_hal.h"
#elif defined(STM32F7xx) || defined(STM32F722xx) || defined(STM32F723xx) || \
    defined(STM32F732xx) || defined(STM32F733xx) || defined(STM32F745xx) || \
    defined(STM32F746xx) || defined(STM32F750xx) || defined(STM32F756xx) || \
    defined(STM32F765xx) || defined(STM32F767xx) || defined(STM32F768xx) || \
    defined(STM32F769xx) || defined(STM32F777xx) || defined(STM32F779xx)
#include "stm32f7xx_hal.h"
#elif defined(STM32G4xx)
#include "stm32g4xx_hal.h"
#elif defined(STM32H5xx) || defined(STM32H5)
#include "stm32h5xx_hal.h"
#elif defined(STM32H7xx) || defined(STM32H7)
#include "stm32h7xx_hal.h"
#elif defined(STM32L0xx) || defined(STM32L010x4) || defined(STM32L010x6) || \
    defined(STM32L010x8) || defined(STM32L010xB) || defined(STM32L011xx) || \
    defined(STM32L021xx) || defined(STM32L031xx) || defined(STM32L041xx) || \
    defined(STM32L051xx) || defined(STM32L052xx) || defined(STM32L053xx) || \
    defined(STM32L062xx) || defined(STM32L063xx) || defined(STM32L071xx) || \
    defined(STM32L072xx) || defined(STM32L073xx) || defined(STM32L081xx) || \
    defined(STM32L082xx) || defined(STM32L083xx)
#include "stm32l0xx_hal.h"
#elif defined(STM32L1xx) || defined(STM32L100xB) || defined(STM32L100xBA) || \
    defined(STM32L100xC) || defined(STM32L151xB) || defined(STM32L151xBA) || \
    defined(STM32L151xC) || defined(STM32L151xCA) || defined(STM32L151xD) || \
    defined(STM32L151xDX) || defined(STM32L151xE) || defined(STM32L152xB) || \
    defined(STM32L152xBA) || defined(STM32L152xC) || defined(STM32L152xCA) || \
    defined(STM32L152xD) || defined(STM32L152xDX) || defined(STM32L152xE) || \
    defined(STM32L162xC) || defined(STM32L162xCA) || defined(STM32L162xD) || \
    defined(STM32L162xDX) || defined(STM32L162xE)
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

#endif /* STM32_FAMILY_H */
