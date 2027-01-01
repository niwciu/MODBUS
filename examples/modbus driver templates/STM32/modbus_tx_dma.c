/**
 * @file modbus_tx_dma.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

typedef enum
{
    TX_READY,
    TX_ACTIVE,
    WAITING_FOR_TX_IDLE,
    WAITING_FOR_SILENCE,
    TX_FAILED,
    TX_RETRY,
} dma_tx_status_t;

static volatile dma_tx_status_t tx_status;
static bool tx_deferred;
static uint32_t frame_timer;
static uint32_t gap_timer;

static void start_timer(uint32_t ticks)
{
    MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_TIMER->ARR = ticks - 1U;
    MODBUS_TIMER->EGR = TIM_EGR_UG;
    MODBUS_TIMER->SR &= ~TIM_SR_UIF;
    MODBUS_TIMER->CR1 |= TIM_CR1_CEN;
}

bool modbus_tx_recovery(void)
{
    if (WAITING_FOR_TX_IDLE == tx_status)
    {
        // TDR and the shift register had time to drain. A first-byte error may never set TC.
        if (0 == (MODBUS_USART->ISR & USART_ISR_TC))
        {
            MODBUS_USART->CR1 &= ~USART_CR1_UE;
            MODBUS_USART->CR1 |= USART_CR1_UE;
        }
        modbus_DE_reset();
        MODBUS_USART->RQR = USART_RQR_RXFRQ;
        MODBUS_USART->CR1 |= USART_CR1_RE;
        tx_status = WAITING_FOR_SILENCE;
        start_timer(gap_timer);
        return true;
    }
    if (WAITING_FOR_SILENCE == tx_status)
    {
        if (MODBUS_USART->ISR & (USART_ISR_RXNE_RXFNE | USART_ISR_BUSY))
        {
            MODBUS_USART->RQR = USART_RQR_RXFRQ;
            start_timer(gap_timer);
            return true;
        }
        MODBUS_TIMER->ARR = frame_timer;
        modbus_restore_rx();
        tx_status = TX_FAILED;
        return true;
    }
    return false;
}

static bool tx_blocked(void)
{
    if (WAITING_FOR_SILENCE == tx_status)
    {
        return true;
    }
    // Only the master polls the bus before retrying. The slave must accept the next request.
    if (TX_FAILED == tx_status)
    {
        tx_status = TX_RETRY;
    }
    if ((TX_RETRY == tx_status) && modbus_rx_active())
    {
        // Retire the frame timer before its interrupt can be interpreted as a recovery gap.
        MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
        MODBUS_TIMER->SR &= ~TIM_SR_UIF;
        MODBUS_USART->CR1 &= ~(USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE | USART_CR1_RTOIE);
        MODBUS_USART->RQR = USART_RQR_RXFRQ;
        tx_status = WAITING_FOR_SILENCE;
        start_timer(gap_timer);
        return true;
    }
    return false;
}

bool MODBUS_PORT(modbus_tx_blocked)(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    bool blocked = tx_blocked();
    __set_PRIMASK(primask);
    return blocked;
}

bool MODBUS_PORT(modbus_tx_failed)(void)
{
    return (TX_FAILED == tx_status) || (TX_RETRY == tx_status);
}

bool modbus_tx_claim(void)
{
    tx_deferred = (TX_RETRY == tx_status) && MODBUS_PORT(modbus_tx_blocked)();
    return !tx_deferred;
}

bool MODBUS_PORT(modbus_tx_deferred)(void)
{
    return tx_deferred;
}

void modbus_tx_init(baud_t baud)
{
    tx_status = TX_READY;
    tx_deferred = false;
    uint32_t actual_baud = MODBUS_USART_CLK_FREQ / MODBUS_USART->BRR;
    uint32_t slower_baud = (baud < actual_baud) ? baud : actual_baud;
    gap_timer = (baud <= 19200U) ? 38500000U / slower_baud + 1U : 1750U;
    RCC->MODBUS_DMA_CLK_REG |= MODBUS_DMA_CLK_EN;
    MODBUS_DMA_CHANNEL->CCR = 0;
    MODBUS_DMA->IFCR = MODBUS_DMA_ISR_TCIF | MODBUS_DMA_ISR_TEIF;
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
    MODBUS_DMA->IFCR = MODBUS_DMA_ISR_TCIF | MODBUS_DMA_ISR_TEIF;
    tx_status = TX_ACTIVE;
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
    if (TX_ACTIVE != tx_status)
    {
        return;
    }
    if ((dma_ISR & MODBUS_DMA_ISR_TEIF) || (0 != MODBUS_DMA_CHANNEL->CNDTR))
    {
        MODBUS_USART->CR1 &= ~USART_CR1_TCIE;
        frame_timer = MODBUS_TIMER->ARR;
        uint32_t baud = MODBUS_USART_CLK_FREQ / MODBUS_USART->BRR;
        tx_status = WAITING_FOR_TX_IDLE;
        start_timer(23000000U / baud + 1U);
    }
    else
    {
        tx_status = TX_READY;
        // DMA finished filling TDR. USART TC may already be pending.
        MODBUS_USART->CR1 |= USART_CR1_TCIE;
    }
}
