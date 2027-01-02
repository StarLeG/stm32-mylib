# Button

Неблокирующая библиотека для одной кнопки на STM32 (HAL): антидребезг, клик, двойной клик
и долгое нажатие. Это не энкодер — только кнопка без вращающейся части. Для энкодера
с кнопкой есть [EncButton](../EncButton/README.md).

Библиотека сама считает события. Опрос делается раз в миллисекунду из SysTick, а в главном
цикле вы только забираете готовую маску. Долгих ожиданий нет, из прерывания вызывается
только `buttonTick()`.

## Файлы

| Файл | Назначение |
|---|---|
| `Inc/button.h` | Публичный API |
| `Src/button.c` | Реализация |
| `Example/button_example.c` | Клик считает, двойной клик переключает режим, удержание сбрасывает счётчик |

Положите заголовок в `Core/Inc`, исходник в `Core/Src` и добавьте его в сборку
(`target_sources()` в CMake или в проект STM32CubeIDE).

## Подключение

По умолчанию кнопка замыкает вход на GND, а вывод подтянут к питанию — активный уровень
низкий (`activeLow = true`). Если кнопка замыкает вход на VCC и подтянута к земле, передайте
`activeLow = false`.

В STM32CubeMX вывод настраивается как `GPIO_Input`: `Pull-up`, если `activeLow = true`,
и `Pull-down`, если `false`. EXTI не нужен: библиотека опрашивает вывод сама.

## Настройки

Время задано в миллисекундах и меняется в заголовке или через параметры компилятора:

| Макрос | По умолчанию | Что задаёт |
|---|---|---|
| `BUTTON_DEBOUNCE_MS` | 20 | Антидребезг |
| `BUTTON_DOUBLE_MS` | 300 | Пауза, за которую второе нажатие считается двойным кликом |
| `BUTTON_LONG_MS` | 600 | Долгое нажатие |

## API

```c
void buttonInit(Button *btn, GPIO_TypeDef *port, uint16_t pin, bool activeLow);
void buttonTick(Button *btn);                 /* строго раз в 1 мс */
uint8_t buttonGetEvents(Button *btn);          /* маска событий, со сбросом */
bool buttonIsPressed(const Button *btn);       /* true, пока кнопка удерживается */
```

`activeLow = true` — кнопка замыкает вывод на GND (обычный случай с Pull-up),
`false` — на VCC (Pull-down).

События — битовые флаги:

| Флаг | Когда приходит |
|---|---|
| `BUTTON_EVENT_PRESS` | Кнопка нажата |
| `BUTTON_EVENT_RELEASE` | Кнопка отпущена |
| `BUTTON_EVENT_CLICK` | Одиночный клик, после паузы `BUTTON_DOUBLE_MS` |
| `BUTTON_EVENT_DOUBLE_CLICK` | Двойной клик |
| `BUTTON_EVENT_LONG_PRESS` | Долгое нажатие, один раз, пока кнопка ещё удерживается |

Результат `buttonGetEvents()` читайте один раз за проход цикла и проверяйте флаги
в сохранённой переменной — при чтении накопленные события сбрасываются.

`CLICK` выдаётся не сразу по отпусканию, а после паузы `BUTTON_DOUBLE_MS`: только тогда
ясно, что второго клика не будет. `LONG_PRESS` выдаётся один раз, пока кнопка ещё
удерживается, и после него клик и двойной клик по отпусканию уже не считаются.

## Пример

Клик увеличивает счётчик, двойной клик переключает режим, удержание сбрасывает счётчик.

```c
#include "button.h"

Button btn;   /* глобально, без static: понадобится в обработчике SysTick */

/* после MX_GPIO_Init() */
buttonInit(&btn, BTN_GPIO_Port, BTN_Pin, true);   /* true — замыкает на GND */

/* в цикле while (1) */
uint8_t events = buttonGetEvents(&btn);
if (events & BUTTON_EVENT_CLICK)        { clickCounter++; }
if (events & BUTTON_EVENT_DOUBLE_CLICK) { mode = (uint8_t)((mode + 1U) % 3U); }
if (events & BUTTON_EVENT_LONG_PRESS)   { clickCounter = 0; }

if (buttonIsPressed(&btn)) { /* кнопка сейчас зажата */ }
```

Опрос раз в миллисекунду, в `stm32f4xx_it.c`:

```c
#include "button.h"
extern Button btn;

void SysTick_Handler(void)
{
    HAL_IncTick();
    buttonTick(&btn);   /* блок USER CODE */
}
```

Полный пример — в `Example/button_example.c`.

## Несколько кнопок

Каждая кнопка — отдельная структура и отдельный вызов `buttonTick()` в SysTick:

```c
Button btn2;
buttonInit(&btn2, BTN2_GPIO_Port, BTN2_Pin, true);
```

## Если не работает

- События не приходят вовсе — не совпадают `activeLow` и Pull в CubeMX: кнопка физически
  работает наоборот тому, что задано в `buttonInit()`.
- Ложные клики при нажатии — увеличьте `BUTTON_DEBOUNCE_MS`, у кнопки сильный дребезг контактов.
- Ничего не происходит — проверьте, что `buttonTick()` реально вызывается каждую миллисекунду.
