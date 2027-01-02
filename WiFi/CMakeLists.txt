# Модуль ESP-01 (ESP8266): Wi-Fi и TCP-клиент. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/WiFi)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_esp01)
add_library(stm32_esp01 STATIC Src/esp01.c)

target_include_directories(stm32_esp01 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_esp01 PUBLIC stm32cubemx)
