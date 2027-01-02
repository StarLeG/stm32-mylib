# OLED-дисплей 128x64 на контроллере SSD1306, шина I2C.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/SSD1306)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_ssd1306)
add_library(stm32_ssd1306 STATIC Src/ssd1306.c)

target_include_directories(stm32_ssd1306 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_ssd1306 PUBLIC stm32cubemx)
