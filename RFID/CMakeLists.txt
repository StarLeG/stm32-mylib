# RFID-модули: RC522 по SPI и PN532 по I2C.
# Подключение из проекта CubeMX, берите нужный модуль:
#   add_subdirectory(путь/к/stm32-mylib/RFID)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_rc522)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_pn532)
add_library(stm32_rc522 STATIC Src/rc522.c)
add_library(stm32_pn532 STATIC Src/pn532.c)

target_include_directories(stm32_rc522 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_include_directories(stm32_pn532 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_rc522 PUBLIC stm32cubemx)
target_link_libraries(stm32_pn532 PUBLIC stm32cubemx)
