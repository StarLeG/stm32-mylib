# EncButton

Неблокирующая библиотека для квадратурного энкодера и кнопки на STM32 (HAL).
Входы с подтяжкой к питанию, замыкание на землю: активный уровень — 0.

Библиотека считает щелчки энкодера и события кнопки сама. Опрос делается раз в миллисекунду
из SysTick, а в главном цикле вы только забираете готовые значения. Долгих ожиданий нет,
из прерывания вызывается только `encButtonTick()`.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/EncButton.h` | Публичный API |
| `Scr/EncButton.c` | Реализация |

Положите заголовок в `Core/Inc`, исходник в `Core/Src` и добавьте его в сборку
(`target_sources()` в CMake или в проект STM32CubeIDE).

## Подключение

Кнопка — между входом и GND. Энкодер: фаза A и фаза B на два входа, общий вывод на GND.

В STM32CubeMX все три вывода настраиваются как `GPIO_Input` с `Pull-up`. EXTI не нужен:
библиотека опрашивает выводы сама.

Выводы по умолчанию — PB12 (кнопка), PB13 (фаза A), PB14 (фаза B). Их можно переопределить
до подключения заголовка макросами `KEY`, `KEY_PORT`, `ENC_A`, `ENC_A_PORT`, `ENC_B`, `ENC_B_PORT`
или задать прямо в коде через `encButtonInitPins()`.

## Настройки

Время задано в миллисекундах и меняется в заголовке:

| Макрос | По умолчанию | Что задаёт |
|---|---|---|
| `ENCBUTTON_DEBOUNCE_MS` | 20 | Антидребезг кнопки |
| `ENCBUTTON_DOUBLE_CLICK_MS` | 300 | Пауза, за которую второе нажатие считается двойным кликом |
| `ENCBUTTON_LONG_PRESS_MS` | 700 | Длинное нажатие |
| `ENCBUTTON_STEPS_PER_CLICK` | 4 | Переходов квадратуры на один щелчок: 4 или 2 |

## API

```c
void encButtonInit(EncButton *self);
void encButtonInitPins(EncButton *self, EncButtonPin key, EncButtonPin a, EncButtonPin b);

void encButtonTick(EncButton *self);          /* строго раз в 1 мс */

int16_t encButtonGetSteps(EncButton *self);         /* щелчки без нажатия, со сбросом */
int16_t encButtonGetPressedSteps(EncButton *self);  /* щелчки с нажатой кнопкой, со сбросом */
uint8_t encButtonGetEvents(EncButton *self);        /* маска событий, со сбросом */
bool encButtonIsPressed(const EncButton *self);     /* true, пока кнопка удерживается */
```

`encButtonGetSteps()` возвращает положительное число за вращение по часовой стрелке
и отрицательное — против. Все функции `Get*` обнуляют свой счётчик, поэтому каждое
значение забирается ровно один раз.

События кнопки — битовые флаги:

| Флаг | Когда приходит |
|---|---|
| `ENCBUTTON_EVENT_PRESS` | Кнопка нажата |
| `ENCBUTTON_EVENT_RELEASE` | Кнопка отпущена |
| `ENCBUTTON_EVENT_CLICK` | Одиночный клик, после паузы `ENCBUTTON_DOUBLE_CLICK_MS` |
| `ENCBUTTON_EVENT_DOUBLE_CLICK` | Двойной клик |
| `ENCBUTTON_EVENT_LONG_PRESS` | Длинное нажатие, один раз, пока кнопка ещё удерживается |

Результат `encButtonGetEvents()` читайте один раз за проход цикла и проверяйте флаги
в сохранённой переменной. Если энкодер крутили с нажатой кнопкой, клик и длинное
нажатие не выдаются — это считается регулировкой, а не нажатием.

## Пример

```c
#include "EncButton.h"

EncButton encoder;   /* глобально, без static: понадобится в обработчике SysTick */

/* после MX_GPIO_Init() */
encButtonInit(&encoder);

/* в цикле while (1) */
int16_t steps = encButtonGetSteps(&encoder);            /* обычное вращение */
int16_t fast  = encButtonGetPressedSteps(&encoder);     /* вращение с нажатой кнопкой */
value += steps + 10 * fast;

uint8_t ev = encButtonGetEvents(&encoder);
if (ev & ENCBUTTON_EVENT_CLICK)        { /* одиночный клик */ }
if (ev & ENCBUTTON_EVENT_DOUBLE_CLICK) { /* двойной клик */ }
if (ev & ENCBUTTON_EVENT_LONG_PRESS)   { /* длинное нажатие */ }
```

Опрос раз в миллисекунду, в `stm32f4xx_it.c`:

```c
#include "EncButton.h"
extern EncButton encoder;

void SysTick_Handler(void)
{
    HAL_IncTick();
    encButtonTick(&encoder);   /* блок USER CODE */
}
```

## Второй энкодер

Каждый энкодер — отдельная структура и отдельный вызов `encButtonTick()`:

```c
EncButton encoder2;
encButtonInitPins(&encoder2,
                  (EncButtonPin){ GPIOC, GPIO_PIN_0 },   /* кнопка */
                  (EncButtonPin){ GPIOC, GPIO_PIN_1 },   /* фаза A */
                  (EncButtonPin){ GPIOC, GPIO_PIN_2 });  /* фаза B */
```

Выводы второго энкодера тоже нужно завести в CubeMX как входы с подтяжкой.

## Если не работает

- Направление обратное — поменяйте местами фазы A и B.
- Значение меняется через щелчок — поставьте `ENCBUTTON_STEPS_PER_CLICK` равным 2.
- Ничего не происходит — проверьте, что `encButtonTick()` реально вызывается каждую миллисекунду.
