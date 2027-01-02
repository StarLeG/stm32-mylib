# Термометры DS18B20, шина 1-Wire. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/ds18b20)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_ds18b20)
add_library(stm32_ds18b20 STATIC Src/ds18b20.c)

target_include_directories(stm32_ds18b20 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_ds18b20 PUBLIC stm32cubemx)
