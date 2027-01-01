#############################################################################################################################
# file:  CMakeLists.txt
# brief: CMakeLists.txt for ATmega328P MODBUS Slave example
#
# usage: build using Unix Makefiles:
#          cmake -S ./ -B build -G"Unix Makefiles"
#          make -C build all
#        Ninja build:
#          cmake -S ./ -B build -G"Unix Makefiles"
#          make -C build all
#############################################################################################################################
cmake_minimum_required(VERSION 3.20)

set(CMAKE_TOOLCHAIN_FILE ../config/AVR/Toolchain-AVR-gcc.cmake)

project(ATmega328P_MODBUS_SLAVE)

set(MMCU     "atmega328p")
set(PROG_TYPE usbasp)
set(L_FUSE   0xff)   # 16 MHz external crystal
set(H_FUSE   0xde)
set(E_FUSE   0xff)

# Modbus configuration
set(MODBUS_MCU ATmega328P)
set(MODBUS_REQUIRED_ROLE SLAVE)
set(MODBUS_SLAVE_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_slave" CACHE PATH "Modbus slave driver")

set(INCLUDE_DIRS
    Core/Inc
    ../src
)

set(C_SRCS
    Core/Src/main.c
    Core/Src/LED_driver.c

    ../src/main_app_slave.c
)

set(GLOBAL_DEFINES
    -DF_CPU=16000000UL
)

include_directories(${INCLUDE_DIRS})
add_definitions(${GLOBAL_DEFINES})

include(../config/AVR/AVR_compiler_flags.cmake)
add_compile_options(${COMPILE_OPTIONS})

add_AVR_executable(${CMAKE_PROJECT_NAME} ${C_SRCS})
add_subdirectory(../../lib/modbus modbus)
target_link_libraries(${CMAKE_PROJECT_NAME}.elf PRIVATE modbus_lib)
