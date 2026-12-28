cmake_minimum_required(VERSION 3.20)
project(modbus C)

include(modbus.cmake)
add_library(modbus_lib STATIC)
modbus_attach(modbus_lib CORE_ONLY)
set_target_properties(modbus_lib PROPERTIES PREFIX "")
target_include_directories(modbus_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
