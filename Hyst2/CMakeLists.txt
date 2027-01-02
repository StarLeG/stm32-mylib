# Двухступенчатый регулятор с гистерезисом. Чистый C, от HAL не зависит.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/Hyst2)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_hyst2)
add_library(stm32_hyst2 STATIC Src/hyst2.c)

target_include_directories(stm32_hyst2 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>)
