add_subdirectory(lib/modbus)
target_sources(firmware PRIVATE Core/Src/modbus_driver_interface.c)
target_include_directories(firmware PRIVATE Core/Inc)
target_link_libraries(firmware PRIVATE modbus_lib)
