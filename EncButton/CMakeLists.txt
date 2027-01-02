# Квадратурный энкодер и кнопка. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/EncButton)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_encbutton)
add_library(stm32_encbutton STATIC Scr/EncButton.c)

target_include_directories(stm32_encbutton PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_encbutton PUBLIC stm32cubemx)
