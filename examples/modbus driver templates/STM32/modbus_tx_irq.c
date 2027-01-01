/**
 * @file modbus_tx_irq.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

typedef struct
{
    volatile const modbus_buf_t *cur_byte_ptr;
    volatile const modbus_buf_t *last_byte_ptr;
} tx_buf_t;

static volatile tx_buf_t tx_buf;

bool modbus_tx_claim(void)
{
    return true;
}

bool modbus_tx_recovery(void)
{
    return false;
}

void modbus_tx_init(baud_t baud)
{
    (void)baud;
}

void modbus_tx_config(void)
{
    MODBUS_USART->CR3 &= ~USART_CR3_DMAT;
}

void modbus_tx_start(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len)
{
    tx_buf.cur_byte_ptr = tx_msg;
    tx_buf.last_byte_ptr = tx_msg + (msg_len - 1);
    MODBUS_USART->TDR = *tx_msg;
    MODBUS_USART->CR1 |= USART_CR1_TXEIE_TXFNFIE;
}

void modbus_tx_empty(void)
{
    if (tx_buf.cur_byte_ptr < tx_buf.last_byte_ptr)
    {
        tx_buf.cur_byte_ptr++;
        MODBUS_USART->TDR = *tx_buf.cur_byte_ptr;
    }
    else
    {
        MODBUS_USART->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;
        MODBUS_USART->CR1 |= USART_CR1_TCIE;
    }
}
