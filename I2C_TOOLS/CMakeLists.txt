# Диагностика шины I2C: сканер адресов, чтение и запись регистров,
# восстановление зависшей шины, EEPROM 24Cxx и мультиплексор TCA9548A.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/I2C_TOOLS)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_i2c_tools)
add_library(stm32_i2c_tools STATIC Src/i2c_tools.c)

target_include_directories(stm32_i2c_tools PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_i2c_tools PUBLIC stm32cubemx)
