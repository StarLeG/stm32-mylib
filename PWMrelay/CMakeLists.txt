# Низкочастотный ШИМ для реле. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/PWMrelay)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_pwmrelay)
add_library(stm32_pwmrelay STATIC Src/pwm_relay.c)

target_include_directories(stm32_pwmrelay PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_pwmrelay PUBLIC stm32cubemx)
