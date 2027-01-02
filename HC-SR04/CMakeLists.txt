# Ультразвуковой дальномер HC-SR04. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/HC-SR04)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_hcsr04)
add_library(stm32_hcsr04 STATIC Src/hcsr04.c)

target_include_directories(stm32_hcsr04 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_hcsr04 PUBLIC stm32cubemx)
