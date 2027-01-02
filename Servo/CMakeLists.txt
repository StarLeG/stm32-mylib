# Сервоприводы SG90, MG90S, MG996R. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/Servo)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_servo)
add_library(stm32_servo STATIC Src/servo.c)

target_include_directories(stm32_servo PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_servo PUBLIC stm32cubemx)
