# Ethernet-модуль W5500, SPI. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/Eth)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_w5500)
add_library(stm32_w5500 STATIC Src/w5500.c)

target_include_directories(stm32_w5500 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_w5500 PUBLIC stm32cubemx)
