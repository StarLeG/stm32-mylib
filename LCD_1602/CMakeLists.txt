# Символьный дисплей LCD 1602 через I2C-переходник (PCF8574).
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/LCD_1602)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_lcd1602)
add_library(stm32_lcd1602 STATIC Src/lcd1602.c)

target_include_directories(stm32_lcd1602 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_lcd1602 PUBLIC stm32cubemx)
