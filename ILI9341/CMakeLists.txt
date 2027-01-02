# Цветной TFT 240x320 на контроллере ILI9341, шина SPI.
# Тачскрин XPT2046 необязателен: на части модулей MSP2402 его нет.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/ILI9341)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_ili9341)
add_library(stm32_ili9341 STATIC Src/ili9341.c)

target_include_directories(stm32_ili9341 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_ili9341 PUBLIC stm32cubemx)
