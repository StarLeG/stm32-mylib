# Кнопка: клик, двойной клик, удержание. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/Button)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_button)
add_library(stm32_button STATIC Src/button.c)

target_include_directories(stm32_button PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_button PUBLIC stm32cubemx)
