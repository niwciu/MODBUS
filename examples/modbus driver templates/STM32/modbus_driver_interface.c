/**
 * @file modbus_driver_interface.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

#define N_USART_SEND_BITS_DELAY 17

typedef enum
{
    WAITING_FOR_FRAME,
    FRAME_RECEIVED,
} driver_timer_status_t;

static driver_subscr_cb_t msg_tx_complete_cb = NULL;
static driver_subscr_cb_t t_1_5_char_break_cb = NULL;
static driver_subscr_cb_t t_3_5_char_break_cb = NULL;
static driver_subscr_cb_t frame_error_cb = NULL;

static volatile driver_timer_status_t FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;

static modbus_req_resp_t *volatile rx_msg = NULL;

static void usart_init(baud_t baud, parity_t parity);
static void usart_send(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len);
static void enable_usart_rx_interrupt(modbus_req_resp_t *recv_buf);
static void disable_usart_rx_interrupt(void);
static void t_1_5_char_expired_callback_subscribe(driver_subscr_cb_t callback);
static void msg_tx_done_callback_subscribe(driver_subscr_cb_t callback);
static void t_3_5_char_expired_callback_subscribe(driver_subscr_cb_t callback);
static void msg_frame_error_callback_subscribe(driver_subscr_cb_t callback);

static void USART_GPIO_init(void);
static void USART_module_config(baud_t Baud, parity_t parity);
static uint32_t get_RTOR_value(baud_t baud);
static void USART_set_and_enable_interrupts(void);
static void TIMER_init(baud_t baud);
static uint32_t get_ARR_value(baud_t baud);

static const modbus_RTU_driver_struct_t RTU_driver_interface = {
    .init = usart_init,
    .send = usart_send,
    .enable_rcev = enable_usart_rx_interrupt,
    .disable_rcev = disable_usart_rx_interrupt,
    .subscribe_t_1_5_char_expired_cb = t_1_5_char_expired_callback_subscribe,
    .subscribe_msg_tx_done_cb = msg_tx_done_callback_subscribe,
    .subscribe_t_3_5_char_expired_cb = t_3_5_char_expired_callback_subscribe,
    .subscribe_modbus_frame_error_cb = msg_frame_error_callback_subscribe,
};

const modbus_RTU_driver_struct_t *get_RTU_driver_interface(void)
{
    return &RTU_driver_interface;
}

static void usart_init(uint32_t Baud, parity_t parity)
{
    USART_GPIO_init();
    modbus_tx_init();
    USART_module_config(Baud, parity);
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
    TIMER_init(Baud);
    USART_set_and_enable_interrupts();
}

static void usart_send(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len)
{
    if ((NULL != tx_msg) && (0 < msg_len))
    {
        modbus_DE_set();
        modbus_tx_start(tx_msg, msg_len);
    }
    // Stop the previous frame timer before retrying a request.
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
    MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_USART->ICR |= USART_ICR_RTOCF;
}

static void enable_usart_rx_interrupt(modbus_req_resp_t *recv_buf)
{
    rx_msg = recv_buf;
    MODBUS_USART->CR1 |= USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE;
}

static void disable_usart_rx_interrupt(void)
{
    MODBUS_USART->CR1 &= ~(USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE);
    rx_msg = NULL;
}

static void t_1_5_char_expired_callback_subscribe(driver_subscr_cb_t callback)
{
    t_1_5_char_break_cb = callback;
}

static void msg_tx_done_callback_subscribe(driver_subscr_cb_t callback)
{
    msg_tx_complete_cb = callback;
}

static void t_3_5_char_expired_callback_subscribe(driver_subscr_cb_t callback)
{
    t_3_5_char_break_cb = callback;
}

static void msg_frame_error_callback_subscribe(driver_subscr_cb_t callback)
{
    frame_error_cb = callback;
}

void modbus_tx_complete(void)
{
    if (NULL != msg_tx_complete_cb)
    {
        msg_tx_complete_cb();
    }
}

void MODBUS_USART_IRQHandler(void)
{
    uint32_t modbus_usart_ISR = MODBUS_USART->ISR;

    // ======= TIMEOUT (1.5T Modbus) =======
    if (modbus_usart_ISR & USART_ISR_RTOF)
    {
        MODBUS_TIMER->EGR |= TIM_EGR_UG;
        MODBUS_TIMER->CR1 |= TIM_CR1_CEN;
        if (NULL != t_1_5_char_break_cb)
        {
            t_1_5_char_break_cb();
        }
        FRAME_DETECTION_FLAG = FRAME_RECEIVED;
        MODBUS_USART->ICR |= USART_ICR_RTOCF;
    }

    // ======= RECEIVER ERROR DETECTION =======
    if (modbus_usart_ISR & (USART_ISR_FE | USART_ISR_NE | USART_ISR_PE | USART_ISR_ORE))
    {
        if (modbus_usart_ISR & USART_ISR_FE)
        {
            MODBUS_USART->ICR = USART_ICR_FECF;
        }
        if (modbus_usart_ISR & USART_ISR_NE)
        {
            MODBUS_USART->ICR = USART_ICR_NECF;
        }
        if (modbus_usart_ISR & USART_ISR_PE)
        {
            MODBUS_USART->ICR = USART_ICR_PECF;
        }
        if (modbus_usart_ISR & USART_ISR_ORE)
        {
            (void)MODBUS_USART->RDR;
            MODBUS_USART->ICR = USART_ICR_ORECF;
        }
        if (NULL != frame_error_cb)
        {
            frame_error_cb();
        }
        MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    }

    // ======= DATA RECEIVED INTERRUPT =======
    if (modbus_usart_ISR & USART_ISR_RXNE_RXFNE)
    {
        MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
        if ((!modbus_RTU_store_byte(rx_msg, MODBUS_USART->RDR) || (FRAME_RECEIVED == FRAME_DETECTION_FLAG)) && (NULL != frame_error_cb))
        {
            frame_error_cb();
        }
    }

    if (modbus_usart_ISR & USART_ISR_TC)
    {
        if (MODBUS_USART->CR1 & USART_CR1_TCIE)
        {
            MODBUS_USART->CR1 &= ~USART_CR1_TCIE;
            MODBUS_USART->ICR = USART_ICR_TCCF;
            modbus_DE_reset();
            modbus_tx_complete();
        }
    }
    if ((modbus_usart_ISR & USART_ISR_TXE_TXFNF) && (MODBUS_USART->CR1 & USART_CR1_TXEIE_TXFNFIE))
    {
        modbus_tx_empty();
    }
}

void MODBUS_TIMER_IRQHandler(void)
{
    if (MODBUS_TIMER->SR & TIM_SR_UIF)
    {
        if (NULL != t_3_5_char_break_cb)
        {
            t_3_5_char_break_cb();
        }
        FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
        MODBUS_TIMER->SR &= ~TIM_SR_UIF;
    }
}

static void USART_GPIO_init(void)
{
    RCC->MODBUS_GPIO_CLK_REG |= MODBUS_USART_GPIO_TX_CLK_EN | MODBUS_USART_GPIO_RX_CLK_EN;
    MODBUS_USART_TX_PORT->MODER &= ~MODBUS_USART_TX_MODE_Msk;
    MODBUS_USART_TX_PORT->MODER |= MODBUS_USART_TX_MODE;
    MODBUS_USART_RX_PORT->MODER &= ~MODBUS_USART_RX_MODE_Msk;
    MODBUS_USART_RX_PORT->MODER |= MODBUS_USART_RX_MODE;
    MODBUS_USART_TX_PORT->AFR[MODBUS_USART_TX_AF_REG] &= ~MODBUS_USART_TX_AF_Msk;
    MODBUS_USART_TX_PORT->AFR[MODBUS_USART_TX_AF_REG] |= MODBUS_USART_TX_AF;
    MODBUS_USART_RX_PORT->AFR[MODBUS_USART_RX_AF_REG] &= ~MODBUS_USART_RX_AF_Msk;
    MODBUS_USART_RX_PORT->AFR[MODBUS_USART_RX_AF_REG] |= MODBUS_USART_RX_AF;
    modbus_DE_init();
}

static void USART_module_config(uint32_t Baud, parity_t parity)
{
    RCC->MODBUS_USART_CLK |= MODBUS_USART_CLK_EN;
    MODBUS_USART->CR1 &= ~USART_CR1_UE;
    MODBUS_USART->CR1 &= ~(USART_CR1_TCIE | USART_CR1_TXEIE_TXFNFIE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE);
    MODBUS_USART->CR2 &= ~USART_CR2_STOP;
    MODBUS_USART->CR1 |= (USART_CR1_RE | USART_CR1_TE | USART_CR1_RTOIE);
    if (NONE == parity)
    {
        MODBUS_USART->CR1 &= ~(USART_CR1_PCE | USART_CR1_PS | USART_CR1_M0);
        MODBUS_USART->CR2 |= USART_CR2_STOP_1;
    }
    else if (ODD == parity)
    {
        MODBUS_USART->CR1 |= (USART_CR1_PCE | USART_CR1_PS | USART_CR1_M0);
    }
    else
    {
        MODBUS_USART->CR1 &= ~(USART_CR1_PS);
        MODBUS_USART->CR1 |= USART_CR1_PCE | USART_CR1_M0;
    }
    MODBUS_USART->CR2 |= USART_CR2_RTOEN;
    MODBUS_USART->CR3 |= USART_CR3_OVRDIS;
    modbus_DE_config();
    modbus_tx_config();
    MODBUS_USART->BRR = MODBUS_USART_CLK_FREQ / Baud;
    MODBUS_USART->RTOR = get_RTOR_value(Baud);
    MODBUS_USART->CR1 |= USART_CR1_UE;
}

static uint32_t get_RTOR_value(baud_t baud)
{
    if (baud <= 19200U)
    {
        return N_USART_SEND_BITS_DELAY;
    }
    // Round 750 us up to a whole number of bit periods.
    return (baud * 3U + 3999U) / 4000U;
}

static void USART_set_and_enable_interrupts(void)
{
    NVIC_SetPriority(MODBUS_USART_IRQN, MODBUS_USART_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_USART_IRQN);
}

static void TIMER_init(baud_t baud)
{
    MODBUS_TIMER_APBENR |= MODBUS_TIMER_CLK_EN;
    MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_TIMER->SR &= ~TIM_SR_UIF;
    MODBUS_TIMER->CR1 |= TIM_CR1_OPM | TIM_CR1_URS;
    MODBUS_TIMER->DIER = TIM_DIER_UIE;
    MODBUS_TIMER->PSC = MODBUS_TIMER_CLK_FREQ / 1000000 - 1;
    MODBUS_TIMER->ARR = get_ARR_value(baud);
    NVIC_SetPriority(MODBUS_TIMER_IRQN, MODBUS_TIMER_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_TIMER_IRQN);
}

static uint32_t get_ARR_value(baud_t baud)
{
    // RTO already counted 17 bits of the 38.5 bit gap. The timer counts from zero.
    if (baud <= 19200U)
    {
        return (21500000U - 1U) / baud;
    }
    return 1750U - (1000000ULL * get_RTOR_value(baud)) / baud - 1U;
}
