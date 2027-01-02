# Модули HC-05 и HC-06. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/Bluetooth)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_bluetooth)
add_library(stm32_bluetooth STATIC Src/bt_module.c)

target_include_directories(stm32_bluetooth PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_bluetooth PUBLIC stm32cubemx)
