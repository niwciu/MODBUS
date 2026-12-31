#############################################################################################################################
# file:  CMakeLists.txt
# brief: Template "CMakeLists.txt" for building of executables and static libraries.
#
# usage: Edit MCPU-Variable to suit STM32 project requirements.
#        For debug build using Unix Makefiles:
#          cmake -S ./ -B Debug -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
#          make -C Debug all (optional with VERBOSE=1  and -jxx ->xx numnber of cores)
#        For debug build using Ninja:
#          cmake -S ./ -B Debug -G"Ninja" -DCMAKE_BUILD_TYPE=Debug
#          ninja -C Debug (optional with -V  and -jxx ->xx numnber of cores)
# 
#        For release build Unix Makefiles:
#          cmake -S ./ -B Release -G"Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
#          make all -C Release VERBOSE=1 -j12 (optional with VERBOSE=1  and -jxx ->xx numnber of cores)
#        For Release build using Ninja:
#          cmake -S ./ -B Release -G"Ninja" -DCMAKE_BUILD_TYPE=Release
#          ninja -C Release (optional -V  and -jxx ->xx numnber of cores)
#############################################################################################################################
cmake_minimum_required(VERSION 3.20)

set(CMAKE_TOOLCHAIN_FILE ../config/STM32/Toolchain-arm-gcc.cmake)

project(STM32G474RE_MODBUS_BRIDGE C ASM)

# Modbus configuration
set(MODBUS_MCU STM32G474)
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
    ../STM32G474RE_MODBUS_SLAVE/Core/Src/core_init.c
)

set(ASM_SRCS
    ../STM32G474RE_MODBUS_SLAVE/Core/Startup/startup_stm32g474retx.s
)

set(GLOBAL_DEFINES
    -DSTM32G474xx
)

include_directories(${INCLUDE_DIRS})
add_definitions(${GLOBAL_DEFINES})

set(MCPU "-mcpu=cortex-m4")
include(../config/STM32/compiler_flags.cmake)

add_arm_executable(${CMAKE_PROJECT_NAME} ${C_SRCS} ${ASM_SRCS})
add_subdirectory(../../lib/modbus modbus)
target_link_libraries(${CMAKE_PROJECT_NAME}.elf PRIVATE modbus_lib)
