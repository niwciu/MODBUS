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

static uint32_t rx_frame_arr;
static uint32_t rx_gap_arr;
static volatile bool rx_activity;
static volatile bool waiting_for_tx_complete;
static volatile bool receiving_response;
static volatile bool response_error;
static volatile modbus_device_ID_t expected_slave_ID;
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

bool MODBUS_PORT(subscribe_before_init)(void)
{
    return true;
}

static uint32_t get_USART_divisor(baud_t baud)
{
    return (MODBUS_USART_CLK_FREQ + baud / 2U) / baud;
}

bool MODBUS_PORT(baud_rate_is_correct)(baud_t baud)
{
    if ((0 == baud) || (baud > MODBUS_USART_CLK_FREQ / 16U) || (MODBUS_TIMER_CLK_FREQ < 1000000U) || (0 != MODBUS_TIMER_CLK_FREQ % 1000000U))
    {
        return false;
    }
    uint32_t divisor = get_USART_divisor(baud);
    if ((divisor > UINT16_MAX) || (38500000U / baud >= UINT16_MAX))
    {
        return false;
    }
    uint32_t expected_clock = divisor * baud;
    uint32_t error = (expected_clock > MODBUS_USART_CLK_FREQ) ? expected_clock - MODBUS_USART_CLK_FREQ : MODBUS_USART_CLK_FREQ - expected_clock;
    return (error <= expected_clock / 40U) && (get_ARR_value(baud) <= UINT16_MAX);
}

static void usart_init(uint32_t Baud, parity_t parity)
{
    waiting_for_tx_complete = false;
    receiving_response = false;
    rx_msg = NULL;
    USART_GPIO_init();
    USART_module_config(Baud, parity);
    modbus_tx_init(Baud);
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
    TIMER_init(Baud);
    MODBUS_USART->RQR = USART_RQR_RXFRQ;
    MODBUS_USART->ICR = USART_ICR_RTOCF | USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
    USART_set_and_enable_interrupts();
}

static void usart_send(volatile const modbus_buf_t *tx_msg, modbus_buf_size_t msg_len)
{
    if ((NULL == tx_msg) || (0 == msg_len))
    {
        return;
    }

    // Keep RX interrupts out of the final bus check and receiver shutdown.
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    uint32_t tx_config = MODBUS_USART->CR1 & ~(USART_CR1_RE | USART_CR1_RTOIE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE);
    if (!modbus_tx_claim())
    {
        __set_PRIMASK(primask);
        return;
    }
    MODBUS_USART->CR1 = tx_config;
    if (waiting_for_tx_complete && (NULL != rx_msg))
    {
        rx_msg->len = 0;
        MODBUS_USART->RQR = USART_RQR_RXFRQ;
        MODBUS_USART->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
    }
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
    MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_TIMER->SR &= ~TIM_SR_UIF;
    MODBUS_TIMER->ARR = rx_frame_arr;
    MODBUS_USART->ICR = USART_ICR_RTOCF;
    modbus_DE_set();
    modbus_tx_start(tx_msg, msg_len);
    __set_PRIMASK(primask);
}

bool MODBUS_PORT(bind_rx_buffer)(modbus_req_resp_t *recv_buf, modbus_device_ID_t slave_ID)
{
    // During recovery RX activity still blocks TX, but it is not a response.
    waiting_for_tx_complete = true;
    receiving_response = true;
    response_error = false;
    expected_slave_ID = slave_ID;
    rx_msg = recv_buf;
    return true;
}

static void enable_usart_rx_interrupt(modbus_req_resp_t *recv_buf)
{
    rx_msg = recv_buf;
    MODBUS_USART->CR1 |= USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE | USART_CR1_RTOIE;
}

static void disable_usart_rx_interrupt(void)
{
    MODBUS_USART->CR1 &= ~(USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE | USART_CR1_RTOIE);
    waiting_for_tx_complete = false;
    receiving_response = false;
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

bool modbus_rx_active(void)
{
    return rx_activity || (MODBUS_USART->ISR & (USART_ISR_BUSY | USART_ISR_RXNE_RXFNE));
}

void modbus_restore_rx(void)
{
    MODBUS_USART->ICR = USART_ICR_RTOCF | USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_PECF;
    rx_activity = false;
    MODBUS_USART->CR1 |= USART_CR1_RE;
    if (NULL != rx_msg)
    {
        enable_usart_rx_interrupt(rx_msg);
    }
}

void modbus_tx_complete(void)
{
    waiting_for_tx_complete = false;
    MODBUS_USART->RQR = USART_RQR_RXFRQ;
    modbus_restore_rx();
    if (NULL != msg_tx_complete_cb)
    {
        msg_tx_complete_cb();
    }
}

static bool rx_frame_active(void)
{
    return (NULL != rx_msg) && !waiting_for_tx_complete;
}

static bool response_address_matches(void)
{
    return (0 != rx_msg->len) && (expected_slave_ID == rx_msg->data[0]);
}

static void report_frame_error(void)
{
    if (receiving_response)
    {
        response_error = true;
    }
    else if (NULL != frame_error_cb)
    {
        frame_error_cb();
    }
}

static void restart_rx_timer(uint32_t arr)
{
    MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_TIMER->ARR = arr;
    MODBUS_TIMER->EGR = TIM_EGR_UG;
    MODBUS_TIMER->SR &= ~TIM_SR_UIF;
    MODBUS_TIMER->CR1 |= TIM_CR1_CEN;
}

void MODBUS_USART_IRQHandler(void)
{
    uint32_t modbus_usart_ISR = MODBUS_USART->ISR;
    if (0 == (MODBUS_USART->CR1 & USART_CR1_RXNEIE_RXFNEIE))
    {
        modbus_usart_ISR &= USART_ISR_TC | USART_ISR_TXE_TXFNF;
    }

    // Reading RDR clears RXNE before the manager can check the bus.
    bool data_or_error = modbus_usart_ISR & (USART_ISR_RXNE_RXFNE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE | USART_ISR_ORE);
    if (data_or_error)
    {
        rx_activity = true;
    }

    // ======= TIMEOUT (1.5T Modbus) =======
    if ((NULL != rx_msg) && (modbus_usart_ISR & USART_ISR_RTOF))
    {
        restart_rx_timer(rx_frame_arr);
        if (rx_frame_active() && (!receiving_response || response_address_matches()) && (NULL != t_1_5_char_break_cb))
        {
            t_1_5_char_break_cb();
        }
        FRAME_DETECTION_FLAG = FRAME_RECEIVED;
        MODBUS_USART->ICR |= USART_ICR_RTOCF;
    }

    // ======= RECEIVER ERROR DETECTION =======
    if ((NULL != rx_msg) && (modbus_usart_ISR & (USART_ISR_FE | USART_ISR_NE | USART_ISR_PE | USART_ISR_ORE)))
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
            if (0 == (modbus_usart_ISR & USART_ISR_RXNE_RXFNE))
            {
                (void)MODBUS_USART->RDR;
            }
            MODBUS_USART->ICR = USART_ICR_ORECF;
        }
        if (rx_frame_active())
        {
            report_frame_error();
        }
        MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
    }

    // ======= DATA RECEIVED INTERRUPT =======
    if ((NULL != rx_msg) && (modbus_usart_ISR & USART_ISR_RXNE_RXFNE))
    {
        MODBUS_TIMER->CR1 &= ~TIM_CR1_CEN;
        if (!rx_frame_active())
        {
            (void)MODBUS_USART->RDR;
        }
        else if (!modbus_RTU_store_byte(rx_msg, MODBUS_USART->RDR) || (FRAME_RECEIVED == FRAME_DETECTION_FLAG))
        {
            report_frame_error();
        }
    }

    // Discard a pending timer update from the interrupted gap.
    if (data_or_error && (FRAME_RECEIVED == FRAME_DETECTION_FLAG) && rx_frame_active())
    {
        restart_rx_timer(rx_gap_arr);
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

static void finish_frame(void)
{
    if (receiving_response)
    {
        if (!response_address_matches())
        {
            rx_msg->len = 0;
            response_error = false;
            return;
        }
        // Freeze the addressed frame until the manager consumes it.
        disable_usart_rx_interrupt();
        if (response_error && (NULL != frame_error_cb))
        {
            frame_error_cb();
        }
    }
    if (NULL != t_3_5_char_break_cb)
    {
        t_3_5_char_break_cb();
    }
}

void MODBUS_TIMER_IRQHandler(void)
{
    if (MODBUS_TIMER->SR & TIM_SR_UIF)
    {
        MODBUS_TIMER->SR &= ~TIM_SR_UIF;
        if (modbus_tx_recovery())
        {
            return;
        }
        if (rx_frame_active())
        {
            // The USART interrupt may still be pending when the timer expires.
            if (MODBUS_USART->ISR & (USART_ISR_BUSY | USART_ISR_RXNE_RXFNE | USART_ISR_FE | USART_ISR_NE | USART_ISR_PE | USART_ISR_ORE))
            {
                report_frame_error();
                restart_rx_timer(rx_gap_arr);
                return;
            }
            MODBUS_TIMER->ARR = rx_frame_arr;
            finish_frame();
        }
        FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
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
    MODBUS_USART->CR1 &= ~(USART_CR1_OVER8 | USART_CR1_FIFOEN);
    MODBUS_USART->CR1 &= ~(USART_CR1_TCIE | USART_CR1_TXEIE_TXFNFIE | USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE | USART_CR1_RTOIE);
    MODBUS_USART->CR2 &= ~USART_CR2_STOP;
    MODBUS_USART->CR1 |= (USART_CR1_RE | USART_CR1_TE);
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
    MODBUS_USART->PRESC = 0;
    MODBUS_USART->BRR = get_USART_divisor(Baud);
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
    uint32_t divisor = get_USART_divisor(baud);
    return (MODBUS_USART_CLK_FREQ * 3ULL + 4000U * divisor - 1U) / (4000U * divisor);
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
    uint32_t actual_baud = MODBUS_USART_CLK_FREQ / get_USART_divisor(baud);
    uint32_t slower_baud = (baud < actual_baud) ? baud : actual_baud;
    rx_gap_arr = (baud <= 19200U) ? 38500000U / slower_baud : 1749U;
    rx_frame_arr = get_ARR_value(baud);
    MODBUS_TIMER->ARR = rx_frame_arr;
    NVIC_SetPriority(MODBUS_TIMER_IRQN, MODBUS_TIMER_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_TIMER_IRQN);
}

static uint32_t get_ARR_value(baud_t baud)
{
    // RTO already counted 17 bits of the 38.5 bit gap. The timer counts from zero.
    if (baud <= 19200U)
    {
        uint32_t actual_baud = MODBUS_USART_CLK_FREQ / get_USART_divisor(baud);
        return (21500000U - 1U) / ((baud < actual_baud) ? baud : actual_baud);
    }
    uint32_t timeout_us = (1000000ULL * get_RTOR_value(baud) * get_USART_divisor(baud)) / MODBUS_USART_CLK_FREQ;
    return 1750U - timeout_us - 1U;
}
