# Символьные дисплеи LCD 1602 и 1604 через I2C-переходник (PCF8574).
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/LCD16xx)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_lcd16xx)
add_library(stm32_lcd16xx STATIC Src/lcd16xx.c)

target_include_directories(stm32_lcd16xx PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_lcd16xx PUBLIC stm32cubemx)
