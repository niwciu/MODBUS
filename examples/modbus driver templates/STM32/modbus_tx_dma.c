/**
 * @file modbus_tx_dma.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

static volatile bool tx_failed;

bool MODBUS_PORT(modbus_tx_failed)(void)
{
    return tx_failed;
}

void modbus_tx_init(void)
{
    tx_failed = false;
    RCC->MODBUS_DMA_CLK_REG |= MODBUS_DMA_CLK_EN;
    NVIC_SetPriority(MODBUS_DMA_IRQN, MODBUS_DMA_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_DMA_IRQN);
    MODBUS_DMAMUX_CHANNEL->CCR &= ~DMAMUX_CxCR_DMAREQ_ID;
    MODBUS_DMAMUX_CHANNEL->CCR |= MODBUS_USART_TX_RESOURCE;
}

void modbus_tx_config(void)
{
    MODBUS_USART->CR3 |= USART_CR3_DMAT;
}

void modbus_tx_start(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len)
{
    tx_failed = false;
    MODBUS_DMA_CHANNEL->CPAR = (uint32_t)(uintptr_t)&MODBUS_USART->TDR;
    MODBUS_DMA_CHANNEL->CMAR = (uint32_t)(uintptr_t)tx_msg;
    MODBUS_DMA_CHANNEL->CNDTR = msg_len;
    MODBUS_DMA_CHANNEL->CCR |= DMA_CCR_TCIE | DMA_CCR_TEIE | DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL;
    MODBUS_USART->ICR = USART_ICR_TCCF;
    MODBUS_DMA_CHANNEL->CCR |= DMA_CCR_EN;
}

void modbus_tx_empty(void)
{
    // DMA feeds TDR without TXE interrupts.
}

void MODBUS_DMA_IRQHandler(void)
{
    uint32_t dma_ISR = MODBUS_DMA->ISR & (MODBUS_DMA_ISR_TCIF | MODBUS_DMA_ISR_TEIF);
    if (0 == dma_ISR)
    {
        return;
    }
    MODBUS_DMA_CHANNEL->CCR &= ~(DMA_CCR_EN | DMA_CCR_TCIE | DMA_CCR_TEIE);
    MODBUS_DMA->IFCR = dma_ISR;
    if (dma_ISR & MODBUS_DMA_ISR_TEIF)
    {
        MODBUS_USART->CR1 &= ~USART_CR1_TCIE;
        modbus_DE_reset();
        tx_failed = true;
    }
    else
    {
        // DMA finished filling TDR. USART TC may already be pending.
        MODBUS_USART->CR1 |= USART_CR1_TCIE;
    }
}
