include(lib/modbus/modbus.cmake)
set(MODBUS_SLAVE_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_slave" CACHE PATH "Modbus slave driver")
modbus_attach(firmware ROLE SLAVE)
