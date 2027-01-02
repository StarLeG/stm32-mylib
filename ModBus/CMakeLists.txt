# Modbus RTU (RS485) и Modbus TCP поверх W5500.
# Подключение из проекта CubeMX - берите только нужный вариант:
#   add_subdirectory(путь/к/stm32-mylib/ModBus/RTU)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_modbus_rtu)
#
#   add_subdirectory(путь/к/stm32-mylib/ModBus/TCP)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_modbus_tcp)
# Modbus TCP сам подтягивает драйвер W5500, отдельно его подключать не нужно.
add_subdirectory(RTU)
add_subdirectory(TCP)
