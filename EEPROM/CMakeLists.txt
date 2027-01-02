# SPI NOR Flash серии W25Q. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/EEPROM)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_w25q)
add_library(stm32_w25q STATIC Src/w25q.c)

target_include_directories(stm32_w25q PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_w25q PUBLIC stm32cubemx)
