#include "modbus_master.h"
#include "modbus_master_data_interface.h"

static modbus_reg_t readed_hreg;
static bool sample_ready;

modbus_master_req_ret_t request_sample(void)
{
    return modbus_master_read_holding_reg(0, 1, 1);
}

void modbus_master_hreg_read(modbus_device_ID_t slave_adr, modbus_adr_t data_adr, modbus_reg_t inreg_val)
{
    if (slave_adr == 1 && data_adr == 0)
    {
        readed_hreg = inreg_val;
        sample_ready = true;
    }
}
