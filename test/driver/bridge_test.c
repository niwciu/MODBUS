/**
 * @file bridge_test.c
 * @brief Run the bridge loop with a simulated downstream slave and upstream master.
 */
#include <assert.h>
#include <stdlib.h>
#include "main_app_bridge.h"
#include "main.h"
#include "mock_master_driver_interface.h"
#include "mock_slave_driver_interface.h"
#include "modbus_RTU.h"

extern modbus_req_resp_t *rx_msg;
extern modbus_buf_t mock_slave_tx_buffer[];
void __real_update_modbus_master_manager(void);

static void receive_msg(modbus_req_resp_t *msg, const modbus_buf_t *data, modbus_buf_size_t len)
{
    for (modbus_buf_size_t i = 0; i < len; i++)
    {
        msg->data[i] = data[i];
    }
    msg->len = len;
    assert(RET_OK == modbus_RTU_send(msg->data, &msg->len, 1));
}

void __wrap_update_modbus_master_manager(void)
{
    static unsigned int tick;
    const modbus_buf_t coils[] = {1, 1, 2, 1, 0};
    const modbus_buf_t registers[23] = {1, 3, 20, 0x12, 0x34};
    const modbus_buf_t req[] = {1, 3, 0, 0, 0, 1};

    main_app_bridge_1ms_tick();
    __real_update_modbus_master_manager();
    if (USART_SENDING_DATA == master_USART_Tx_status)
    {
        assert(1 == mock_master_tx_buf_ptr[0]);
        master_USART_Tx_status = USART_IDLE;
        mock_USART_req_msg_sended_EVENT();
        if (MODBUS_READ_COILS_FUNC_CODE == mock_master_tx_buf_ptr[1])
        {
            receive_msg(mock_master_rx_msg_ptr, coils, sizeof(coils));
        }
        else
        {
            assert(MODBUS_READ_HOLDING_REGISTERS_FUNC_CODE == mock_master_tx_buf_ptr[1]);
            receive_msg(mock_master_rx_msg_ptr, registers, sizeof(registers));
        }
        mock_USART_T_1_5_timeout_EVENT();
        mock_USART_T_3_5_timeout_EVENT();
    }
    if (++tick == BRIDGE_UPDATE_INTERVAL_MS + 20)
    {
        receive_msg(rx_msg, req, sizeof(req));
        mock_1_5_char_break_cb();
        mock_3_5_char_break_cb();
    }
    if (USART_SENDING_DATA == slave_USART_Tx_status)
    {
        assert(RET_OK == modbus_RTU_recv(mock_slave_tx_buffer, 7, 1));
        assert(3 == mock_slave_tx_buffer[1]);
        assert(2 == mock_slave_tx_buffer[2]);
        assert(0x12 == mock_slave_tx_buffer[3]);
        assert(0x34 == mock_slave_tx_buffer[4]);
        exit(EXIT_SUCCESS);
    }
    assert(tick < BRIDGE_UPDATE_INTERVAL_MS + 30);
}

int main(void)
{
    main_app_bridge(115200, 115200);
    return EXIT_FAILURE;
}
