# Modbus RTU по RS485. Подключается из ModBus/CMakeLists.txt.
add_library(stm32_modbus_rtu STATIC Src/modbus_rtu.c)

target_include_directories(stm32_modbus_rtu PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../..>)

target_link_libraries(stm32_modbus_rtu PUBLIC stm32cubemx)
