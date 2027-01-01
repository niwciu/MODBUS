#include <assert.h>
#include "master.inc"

static unsigned poll_count;
static unsigned tick_count;
static modbus_master_req_ret_t queue_result;

e_modbus_init_t modbus_master_init(modbus_mode_t mode, baud_t baud_rate, parity_t parity)
{
    assert(RTU == mode && 115200 == baud_rate && NONE == parity);
    return MODBUS_INIT_OK;
}

void update_modbus_master_manager(void)
{
    poll_count++;
}

void update_modbus_master_timout_timer(void)
{
    tick_count++;
}

modbus_master_req_ret_t modbus_master_read_holding_reg(modbus_adr_t adr, modbus_data_qty_t qty, modbus_device_ID_t slave_ID)
{
    assert(0 == adr && 1 == qty && 1 == slave_ID);
    return queue_result;
}

int main(void)
{
    modbus_reg_t value;
    modbus_master_resp_read_error_t error;
    modbus_exception_code_t exception;
    modbus_master_error_report_t report = {.slave_ID = 1, .data_adr = 0, .resp_read_error = MODBUS_MASTER_RESP_TIMEOUT_ERR};
    modbus_read_data_t exception_report = {.slave_ID = 1, .data_adr = 0, .exception_code = MODBUS_ILLEGAL_DATA_ADDRESS_ERROR};

    assert(MODBUS_INIT_OK == start_master());
    master_app_poll();
    master_app_1ms_tick();
    assert(1 == poll_count && 1 == tick_count);

    queue_result = MODBUS_MASTER_FREE_QUEUE_EMPTY_ERROR;
    assert(queue_result == request_sample());
    assert(!master_sample_pending());
    queue_result = MODBUS_MASTER_REQUEST_SENDED_TO_QUEUE;
    assert(queue_result == request_sample());
    assert(master_sample_pending());
    modbus_master_hreg_read(2, 0, 100);
    assert(!master_take_sample(&value));
    modbus_master_hreg_read(1, 0, 2001);
    assert(!master_sample_pending());
    assert(master_take_sample(&value) && 2001 == value);
    assert(!master_take_sample(&value));

    assert(queue_result == request_sample());
    modbus_master_data_timeout_error(&report);
    assert(!master_sample_pending());
    assert(master_take_communication_error(&error) && MODBUS_MASTER_RESP_TIMEOUT_ERR == error);
    assert(!master_take_communication_error(&error));

    assert(queue_result == request_sample());
    report.resp_read_error = MODBUS_MASTER_RESP_RTU_CRC_ERR;
    modbus_master_communication_error(&report);
    assert(master_take_communication_error(&error) && MODBUS_MASTER_RESP_RTU_CRC_ERR == error);

    assert(queue_result == request_sample());
    modbus_master_hreg_exception(&exception_report);
    assert(master_take_exception(&exception) && MODBUS_ILLEGAL_DATA_ADDRESS_ERROR == exception);
    assert(!master_sample_pending());
    assert(!master_take_exception(&exception));
    return 0;
}
