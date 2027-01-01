#############################################################################################################################
# file:  CMakeLists.txt
# brief: CMakeLists.txt for STM32G070RB MODBUS Bridge example.
#        The bridge acts as Modbus slave (USART2, upstream) and Modbus master (USART1, downstream)
#        simultaneously, forwarding data collected from the downstream subnet to the upstream network.
#
# NOTE: STM32G070xx CMSIS device headers are in the local Drivers/CMSIS tree:
#         Drivers/CMSIS/Device/  (stm32g070xx.h, stm32g0xx.h)
#         Drivers/CMSIS/Include/ (core_cm0plus.h, cmsis_gcc.h, etc.)
#
# usage: cmake -S ./ -B Debug -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
#        make -C Debug all
#############################################################################################################################
cmake_minimum_required(VERSION 3.20)

set(CMAKE_TOOLCHAIN_FILE ../config/STM32/Toolchain-arm-gcc.cmake)

project(STM32G070RB_MODBUS_BRIDGE C ASM)

# Modbus configuration
set(MODBUS_MCU STM32G070)
set(MODBUS_REQUIRED_ROLE BRIDGE)
set(MODBUS_MASTER_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_master" CACHE PATH "Modbus master driver")
set(MODBUS_SLAVE_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_slave" CACHE PATH "Modbus slave driver")

set(INCLUDE_DIRS
    Core/Inc
    Drivers/CMSIS/Device
    Drivers/CMSIS/Include

    ../src

    .
)

set(C_SRCS
    Core/Src/main.c

    Core/Src/modbus_master_data_interface.c
    ../src/main_app_bridge.c
    ../STM32G070RB_MODBUS_SLAVE/Core/Src/syscalls.c
    ../STM32G070RB_MODBUS_SLAVE/Core/Src/sysmem.c
    ../STM32G070RB_MODBUS_MASTER/Core/Src/core_init.c
)

set(ASM_SRCS
    ../STM32G070RB_MODBUS_SLAVE/Core/Startup/startup_stm32g070rbtx.s
)

set(GLOBAL_DEFINES
    -DSTM32G070xx
)

include_directories(${INCLUDE_DIRS})
add_definitions(${GLOBAL_DEFINES})

set(MCPU "-mcpu=cortex-m0plus")
include(../config/STM32/compiler_flags.cmake)

add_arm_executable(${CMAKE_PROJECT_NAME} ${C_SRCS} ${ASM_SRCS})
add_subdirectory(../../lib/modbus modbus)
target_link_libraries(${CMAKE_PROJECT_NAME}.elf PRIVATE modbus_lib)
