# RFID-модуль RC522, SPI. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/rc522)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_rc522)
add_library(stm32_rc522 STATIC Scr/rc522.c)

target_include_directories(stm32_rc522 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_rc522 PUBLIC stm32cubemx)
