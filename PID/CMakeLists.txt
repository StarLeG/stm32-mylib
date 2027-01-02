# ПИД-регулятор с anti-windup. Чистый C, от HAL не зависит.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/PID)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_pid)
add_library(stm32_pid STATIC Src/pid.c)

target_include_directories(stm32_pid PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>)
