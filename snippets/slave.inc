#include "modbus_slave.h"

static modbus_reg_t hreg_data = 2001;

e_modbus_init_t start_slave(void)
{
    e_modbus_init_t status = modbus_slave_init(RTU, 115200, NONE, 1);
    if (status == MODBUS_INIT_OK)
        register_app_data_to_modbus_slave_hreg_table(0, &hreg_data);
    return status;
}
