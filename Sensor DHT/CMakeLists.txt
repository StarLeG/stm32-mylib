# Датчики DHT11, DHT22, DHT21. Подключение из проекта CubeMX:
#   add_subdirectory("путь/к/stm32-mylib/Sensor DHT")
#   target_link_libraries(${CMAKE_PROJECT_NAME} stm32_dht)
# Путь в кавычках обязателен: в имени папки есть пробел.
add_library(stm32_dht STATIC Src/dht.c)

target_include_directories(stm32_dht PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>)

target_link_libraries(stm32_dht PUBLIC stm32cubemx)
