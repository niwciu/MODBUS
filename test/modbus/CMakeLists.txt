#############################################################################################################################
# file:  CMakeLists.txt
# brief: Template "CMakeLists.txt" for building Unit test modules.
#
# usage:
#        For build using Unix Makefiles:
#          	1. cmake -S./ -B out -G"Unix Makefiles"
#			2. enter the "out" folder
#          	3. make all -o modbus_test.o (-jXX additionaly to speed up)
#        For build using Ninja:
#          	1. cmake -S./ -B out -G"Ninja"
# 			2. enter the "out" folder
#         	3. ninja -C out -o modbus_test.o (optional with -V  and -jxx ->xx numnber of cores)
# additional custom targets for this project:
# 		If lizard is installed and you are in the out folder:
# 			1. make ccm -> code complexity metrix print in console
# 			2. make ccmr -> code complexity metrics report generation
# 		If cppcheck is installed and you are in the out folder
# 			1. make cppcheck_src -> static analize  for src folder printed in console
# 			2. make cppcheck_test-> static analize  for src folder printed in console
# 		If gcovr is installed and you are in the out folder
# 			1. make ccr -> code coverage report generation 
# 
#############################################################################################################################
cmake_minimum_required(VERSION 3.13)

project (modbus_test C)

add_subdirectory(../unity unity)

set(CUSTOM_TARGETS_FILE_DIR ./custom_targets.cmake)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS  "${CMAKE_C_FLAGS} -Wall -Wextra")
if ("${CMAKE_C_COMPILER_ID}" STREQUAL "GNU")
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fdiagnostics-color=always")
elseif ("${CMAKE_C_COMPILER_ID}" STREQUAL "Clang")
	set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fcolor-diagnostics")
endif()

set(INCLUDE_DIRS
	../../lib/modbus
)

set(TEST_INCLUDE_DIRS
	../../lib/modbus
	../../lib/modbus/common
	../../lib/modbus/master_internall
	../../lib/modbus/slave_internall
	..
	.
)

set(SRCS
	../../lib/modbus/master_internall/modbus_master_PDU.c
	../../lib/modbus/master_internall/modbus_master_RTU.c
	../../lib/modbus/master_internall/modbus_queue.c
	../../lib/modbus/slave_internall/modbus_slave_PDU.c
	../../lib/modbus/slave_internall/modbus_slave_RTU.c
	../../lib/modbus/slave_internall/modbus_slave_data.c
	../../lib/modbus/common/buf_rw.c
	../../lib/modbus/common/modbus_crc.c
	../../lib/modbus/common/modbus_RTU.c
	../../lib/modbus/common/modbus_PDU_common.c
	../../lib/modbus/modbus_master.c
	../../lib/modbus/modbus_slave.c
)

set(TEST_SRCS
    modbus_test_main.c
	modbus_RTU_regression_test.c
	modbus_RTU_regression_test_runner.c
    master_PDU_req_test_runner.c
    master_PDU_req_test.c
	master_PDU_read_test_runner.c
	master_PDU_read_test.c
	slave_PDU_resp_test_runner.c
	slave_PDU_resp_test.c
	slave_PDU_exception_code_test_runner.c
	slave_PDU_exception_code_test.c
	# master_RTU_read_error_test_runner.c
	# master_RTU_read_error_test.c
	modbus_data_test.c
	modbus_data_test_runner.c
	modbus_CRC_test.c
	modbus_CRC_test_runner.c
	modbus_RTU_test.c
	modbus_RTU_test_runner.c
	modbus_queue_test.c
	modbus_queue_test_runner.c
	mock_slave_app_data.c
	mock_master_driver_interface.c
	mock_slave_driver_interface.c
	mock_master_data_interface.c

	master_RTU_init_test_runner.c
    master_RTU_init_test.c
	master_RTU_req_gen_test_runner.c
	master_RTU_req_gen_test.c
	master_RTU_test_runner.c
	master_RTU_test.c
	slave_RTU_init_test_runner.c
    slave_RTU_init_test.c
	slave_RTU_test_runner.c
	slave_RTU_test.c
	

	#mock_module.c
)

set(GLOBAL_DEFINES
	-DUNIT_TEST
)
# set -g3 flag for enabling debug on developing maching
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -g3")


include(${CUSTOM_TARGETS_FILE_DIR})

include_directories(${INCLUDE_DIRS} ${TEST_INCLUDE_DIRS})

link_libraries(unity)
add_executable(${PROJECT_NAME} ${SRCS} ${TEST_SRCS})

add_executable(avr_baud_test
    ../driver/avr_baud_test.c
    ../../examples/ATmega328P_MODBUS_MASTER/Drivers/modbus_master/modbus_driver_interface.c
    ../../examples/ATmega328P_MODBUS_SLAVE/Drivers/modbus_slave/modbus_driver_interface.c
    mock_master_data_interface.c
    ${SRCS}
)
target_compile_definitions(${PROJECT_NAME} PRIVATE ${GLOBAL_DEFINES})
target_compile_definitions(avr_baud_test PRIVATE ${GLOBAL_DEFINES})
target_compile_options(avr_baud_test PRIVATE -UNDEBUG)
target_include_directories(avr_baud_test PRIVATE ../driver/registers "../../examples/modbus driver templates/ATmega328P")

option(MODBUS_SANITIZERS "Enable ASan and UBSan for the library and application tests" OFF)
enable_testing()

set(BOARD "../../examples/STM32G070RB_MODBUS_BRIDGE/Drivers")
add_library(integration_core OBJECT mock_master_data_interface.c ${SRCS})

# Instrument completion reads for matching port modes. Mixed pairs use the original sources.
set(integration_sources ${SRCS})
list(REMOVE_ITEM integration_sources ../../lib/modbus/modbus_master.c ../../lib/modbus/modbus_slave.c)
add_library(integration_events OBJECT mock_master_data_interface.c ../integration/frame_event.c ${integration_sources})
foreach(role master slave)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/../../lib/modbus/modbus_${role}.c")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" code)
    string(REGEX REPLACE "([!=]= )([A-Z_]*TIMER_3_5_CHAR_FLAG)" "\\1read_frame_flag(&\\2)" code "${code}")
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${role}_events.c" CONTENT "#include \"integration/frame_event.h\"\n@code@" @ONLY)
    target_sources(integration_events PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/${role}_events.c")
endforeach()
set(TEST_TARGETS ${PROJECT_NAME} avr_baud_test integration_core integration_events)
set(PAIRS dma_sw dma_hw irq_sw irq_hw)
foreach(role master slave)
    string(TOUPPER "${role}" name)
    set(target integration_avr_${role})
    if(role STREQUAL "master")
        set(mock mock_slave_driver_interface.c)
    else()
        set(mock mock_master_driver_interface.c)
    endif()
    add_executable(${target} ../integration/avr_echo_test.c ${mock})
    if(role STREQUAL "master")
        target_compile_options(${target} PRIVATE -finstrument-functions)
    endif()
    target_link_libraries(${target} PRIVATE integration_core)
    target_include_directories(${target} PRIVATE ../driver/registers "../../examples/ATmega328P_MODBUS_${name}/Drivers/modbus_${role}" "../../examples/modbus driver templates/ATmega328P")
    target_compile_definitions(${target} PRIVATE TEST_${name})
    add_test(NAME ${target} COMMAND ${target} -v)
    set_tests_properties(${target} PROPERTIES LABELS integration)
    list(APPEND TEST_TARGETS ${target})

    foreach(pair IN LISTS PAIRS)
        string(REPLACE "_" ";" modes "${pair}")
        list(GET modes 0 tx)
        list(GET modes 1 de)
        set(port ${role}_${pair})
        add_library(${port} OBJECT ../integration/STM32_port.c)
        target_include_directories(${port} PRIVATE "${BOARD}/modbus_${role}" "../../examples/modbus driver templates/STM32")
        target_include_directories(${port} SYSTEM PRIVATE "${BOARD}/CMSIS/Include" "${BOARD}/CMSIS/Device")
        target_compile_definitions(${port} PRIVATE TX_SOURCE="modbus_tx_${tx}.c" DE_SOURCE="modbus_de_${de}.c")
        if(role STREQUAL "master")
            target_compile_options(${port} PRIVATE -finstrument-functions)
            target_compile_definitions(${port} PRIVATE TEST_TX_ENTRY)
        endif()
        if(de STREQUAL "sw")
            target_compile_definitions(${port} PRIVATE TEST_SW)
        endif()
        if(tx STREQUAL "irq")
            target_compile_definitions(${port} PRIVATE TEST_IRQ)
        endif()
        list(APPEND TEST_TARGETS ${port})
    endforeach()
endforeach()

function(add_integration_test master slave)
    set(target integration_${master}_${slave})
    add_executable(${target} ../integration/modbus_integration_test.c ../integration/modbus_integration_test_runner.c)
    if(master STREQUAL slave)
        target_compile_definitions(${target} PRIVATE TEST_FRAME_EVENTS)
        target_link_libraries(${target} PRIVATE integration_events)
    else()
        target_link_libraries(${target} PRIVATE integration_core)
    endif()
    target_link_libraries(${target} PRIVATE master_${master} slave_${slave})
    if(master MATCHES "^dma")
        target_compile_definitions(${target} PRIVATE MASTER_DMA)
    endif()
    if(slave MATCHES "^dma")
        target_compile_definitions(${target} PRIVATE SLAVE_DMA)
    endif()
    target_link_options(${target} PRIVATE -no-pie)
    add_test(NAME ${target} COMMAND ${target} -v)
    set_tests_properties(${target} PROPERTIES LABELS integration)
    set(TEST_TARGETS ${TEST_TARGETS} ${target} PARENT_SCOPE)
endfunction()

foreach(master IN LISTS PAIRS)
    foreach(slave IN LISTS PAIRS)
        add_integration_test(${master} ${slave})
    endforeach()
endforeach()

add_executable(integration_legacy ../integration/legacy_driver_test.c mock_master_driver_interface.c mock_slave_driver_interface.c)
target_link_libraries(integration_legacy PRIVATE integration_core)
add_test(NAME integration_legacy COMMAND integration_legacy -v)
set_tests_properties(integration_legacy PROPERTIES LABELS integration)
list(APPEND TEST_TARGETS integration_legacy)

foreach(target IN LISTS TEST_TARGETS)
    target_compile_options(${target} PRIVATE -fprofile-arcs -ftest-coverage)
    target_link_options(${target} PRIVATE -fprofile-arcs)
    if(MODBUS_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endforeach()

add_test(NAME modbus_unity COMMAND modbus_test -v)
add_test(NAME avr_baud COMMAND avr_baud_test)
