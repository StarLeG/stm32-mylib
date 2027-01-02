# Трёхосевой гироскоп и акселерометр MPU-6050 (плата GY-521), шина I2C.
# Подключение из проекта CubeMX:
#   add_subdirectory(путь/к/stm32-mylib/MPU-6050)
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_mpu6050)
add_library(stm32_mpu6050 STATIC Src/mpu6050.c)

target_include_directories(stm32_mpu6050 PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_mpu6050 PUBLIC stm32cubemx)
