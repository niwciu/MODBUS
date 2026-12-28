#include "modbus_master.h"
#include "modbus_master_data_interface.h"

static modbus_reg_t readed_hreg;
static bool sample_ready;
static bool sample_pending;
static modbus_master_resp_read_error_t last_error;
static modbus_exception_code_t last_exception;
static bool communication_failed;
static bool exception_received;

e_modbus_init_t start_master(void)
{
    return modbus_master_init(RTU, 115200, NONE);
}

modbus_master_req_ret_t request_sample(void)
{
    modbus_master_req_ret_t ret = modbus_master_read_holding_reg(0, 1, 1);
    if (MODBUS_MASTER_REQUEST_SENDED_TO_QUEUE == ret)
    {
        sample_ready = false;
        sample_pending = true;
        communication_failed = false;
        exception_received = false;
    }
    return ret;
}

void master_app_poll(void)
{
    update_modbus_master_manager();
}

void master_app_1ms_tick(void)
{
    update_modbus_master_timout_timer();
}

bool master_sample_pending(void)
{
    return sample_pending;
}

bool master_take_sample(modbus_reg_t *sample)
{
    if (!sample_ready)
    {
        return false;
    }
    *sample = readed_hreg;
    sample_ready = false;
    return true;
}

bool master_take_communication_error(modbus_master_resp_read_error_t *error)
{
    if (!communication_failed)
    {
        return false;
    }
    *error = last_error;
    communication_failed = false;
    return true;
}

bool master_take_exception(modbus_exception_code_t *exception)
{
    if (!exception_received)
    {
        return false;
    }
    *exception = last_exception;
    exception_received = false;
    return true;
}

void modbus_master_hreg_read(modbus_device_ID_t slave_adr, modbus_adr_t data_adr, modbus_reg_t hreg_val)
{
    if (1 == slave_adr && 0 == data_adr)
    {
        readed_hreg = hreg_val;
        sample_ready = true;
        sample_pending = false;
    }
}

void modbus_master_hreg_exception(const modbus_read_data_t *resp_data)
{
    if (1 == resp_data->slave_ID && 0 == resp_data->data_adr)
    {
        last_exception = resp_data->exception_code;
        exception_received = true;
        sample_pending = false;
    }
}

void modbus_master_data_timeout_error(const modbus_master_error_report_t *error_report)
{
    modbus_master_communication_error(error_report);
}

void modbus_master_communication_error(const modbus_master_error_report_t *error_report)
{
    if (1 == error_report->slave_ID && 0 == error_report->data_adr)
    {
        last_error = error_report->resp_read_error;
        communication_failed = true;
        sample_pending = false;
    }
}
