# Часы реального времени DS1307, I2C. Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/ds1307)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_ds1307)
add_library(stm32_ds1307 STATIC ds1307.c)

target_include_directories(stm32_ds1307 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_ds1307 PUBLIC stm32cubemx)
