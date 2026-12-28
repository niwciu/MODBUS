#include "modbus_driver_interface.h"

/* Hardware-specific functions to implement in the board module. */
extern void board_init(baud_t baud, parity_t parity);
extern void board_rx_start(void);
extern void board_rx_stop(void);
extern void board_tx_start(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len);
extern void board_de_rx(void);

static modbus_req_resp_t *rx_msg;
static bool frame_invalid;
static driver_subscr_cb_t t_1_5_expired_cb;
static driver_subscr_cb_t msg_tx_done_cb;
static driver_subscr_cb_t t_3_5_expired_cb;
static driver_subscr_cb_t frame_error_cb;

static void init(baud_t baud, parity_t parity)
{
    board_init(baud, parity);
}

static void send(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len)
{
    board_tx_start(tx_msg, msg_len);
}

static void enable_rcev(modbus_req_resp_t *recv_buf)
{
    rx_msg = recv_buf;
    frame_invalid = false;
    board_rx_start();
}

static void disable_rcev(void)
{
    board_rx_stop();
    rx_msg = NULL;
}

static void subscribe_t_1_5_cb(driver_subscr_cb_t cb)
{
    t_1_5_expired_cb = cb;
}
static void subscribe_tx_done_cb(driver_subscr_cb_t cb)
{
    msg_tx_done_cb = cb;
}
static void subscribe_t_3_5_cb(driver_subscr_cb_t cb)
{
    t_3_5_expired_cb = cb;
}
static void subscribe_frame_error_cb(driver_subscr_cb_t cb)
{
    frame_error_cb = cb;
}

/* Called by the board RX ISR. Timer restart/1.5T detection is board-specific. */
void driver_rx_byte(modbus_buf_t data)
{
    if (!frame_invalid && !modbus_RTU_store_byte(rx_msg, data))
    {
        frame_invalid = true;
        if (NULL != frame_error_cb)
        {
            frame_error_cb();
        }
    }
}

void driver_t_1_5_expired(void)
{
    if (NULL != t_1_5_expired_cb)
    {
        t_1_5_expired_cb();
    }
}

void driver_t_3_5_expired(void)
{
    frame_invalid = false;
    if (NULL != t_3_5_expired_cb)
    {
        t_3_5_expired_cb();
    }
}

/* Called after USART TC, never just after DMA transfer complete. */
void driver_tx_done(void)
{
    board_de_rx();
    if (NULL != msg_tx_done_cb)
    {
        msg_tx_done_cb();
    }
}

static const modbus_RTU_driver_struct_t slave_RTU_driver_interface =
{
    init,
    send,
    enable_rcev,
    disable_rcev,
    subscribe_t_1_5_cb,
    subscribe_tx_done_cb,
    subscribe_t_3_5_cb,
    subscribe_frame_error_cb
};

const modbus_RTU_driver_struct_t *get_slave_RTU_driver_interface(void)
{
    return &slave_RTU_driver_interface;
}
