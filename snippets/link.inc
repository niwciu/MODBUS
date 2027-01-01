cmake_minimum_required(VERSION 3.20)
project(application C)
set(MODBUS_MCU STM32G474)

set(MODBUS_ROLE SLAVE CACHE STRING "Modbus role")
set(MODBUS_SLAVE_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_slave" CACHE PATH "Modbus slave driver")

include_directories(Drivers/CMSIS/Device Drivers/CMSIS/Include)
add_compile_definitions(STM32G474xx)
add_compile_options(-mcpu=cortex-m4 -mthumb -Wall -Werror)

add_subdirectory(lib/modbus)
add_executable(firmware main.c)
target_link_options(firmware PRIVATE -mcpu=cortex-m4 -mthumb --specs=nosys.specs -nostartfiles -Wl,-e,main)
target_link_libraries(firmware PRIVATE modbus_lib)
