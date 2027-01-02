# Modbus TCP поверх драйвера W5500. Подключается из ModBus/CMakeLists.txt
# и сам добавляет библиотеку stm32_w5500.
add_library(stm32_modbus_tcp STATIC Src/modbus_tcp.c)

target_include_directories(stm32_modbus_tcp PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>)

# W5500 - транспорт: без его заголовков и кода модуль не соберётся.
if(NOT TARGET stm32_w5500)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Eth
                     ${CMAKE_CURRENT_BINARY_DIR}/w5500)
endif()

target_link_libraries(stm32_modbus_tcp PUBLIC stm32cubemx stm32_w5500)
