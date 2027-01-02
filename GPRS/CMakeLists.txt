# Модуль SIM800L: сеть, SMS и звонки. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/GPRS)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_sim800)
add_library(stm32_sim800 STATIC Src/sim800.c)

target_include_directories(stm32_sim800 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_sim800 PUBLIC stm32cubemx)
