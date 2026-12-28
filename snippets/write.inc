#include "modbus_master.h"

modbus_master_req_ret_t request_two_registers(void)
{
    modbus_reg_t values[] = {2002, 2003};
    return modbus_master_write_multiple_reg(0, 2, 1, values);
}

modbus_master_req_ret_t request_two_coils(void)
{
    modbus_coil_disin_t values[] = {true, false};
    return modbus_master_write_multiple_coils(21, 2, 1, values);
}
