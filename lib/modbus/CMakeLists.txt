cmake_minimum_required(VERSION 3.20)
project(modbus C)

include(modbus.cmake)
add_library(modbus_lib STATIC)
modbus_configure_library(modbus_lib)
set_target_properties(modbus_lib PROPERTIES PREFIX "")
target_include_directories(modbus_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
