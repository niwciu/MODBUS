/**
 * @file modbus_slave_driver_interface.c
 * @author niwciu (niwciu@gmail.com)
 * @brief
 * @version 1.0.0
 * @date 2025-08-31
 *
 * @copyright Copyright (c) 2025
 *
 */

#define N_USART_SEND_BITS_DELAY 17 // 11bit* 1,5char

#include "modbus_driver_interface.h"
#include "modbus_slave_driver_config.h"
#include <stddef.h>

typedef struct
{
    volatile const modbus_buf_t *cur_byte_ptr;
    volatile const modbus_buf_t *last_byte_ptr;
} tx_buf_t;
typedef enum
{
    WAITING_FOR_FRAME,
    FRAME_RECEIVED,
} driver_timer_status_t;

static driver_subscr_cb_t slave_msg_tx_complete_cb = NULL;
static driver_subscr_cb_t slave_t_1_5_char_break_cb = NULL;
static driver_subscr_cb_t slave_t_3_5_char_break_cb = NULL;
static driver_subscr_cb_t slave_frame_error_cb = NULL;

static volatile driver_timer_status_t FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;

static modbus_req_resp_t *volatile rx_msg = NULL;
// static volatile bool rx_msg_error_flag = false;
#if SLAVE_USE_DMA == OFF
static volatile tx_buf_t tx_buf;
#endif


static void slave_usart_init(baud_t baud, parity_t parity);
static void slave_usart_send(volatile const modbus_buf_t *tx_msg, volatile modbus_buf_size_t msg_len);
static void slave_enable_usart_rx_interrupt(modbus_req_resp_t *recv_buf);
static void slave_disable_usart_rx_interrupt(void);
static void slave_t_1_5_char_expired_callback_subscribe(driver_subscr_cb_t callback);
static void slave_msg_tx_done_callback_subscribe(driver_subscr_cb_t callback);
static void slave_t_3_5_char_expired_callback_subscribe(driver_subscr_cb_t callback);
static void slave_msg_frame_erroro_callback_subscribe(driver_subscr_cb_t callback);

static void USART_GPIO_init(void);
static void USART_module_config(baud_t Baud, parity_t parity);
static uint32_t get_RTOR_value(baud_t baud);
static void USART_set_and_enable_interrupts(void);
static void slave_TIMER_init(baud_t baud);
static uint32_t get_ARR_value(baud_t baud);
#if SLAVE_USE_DMA == ON
static void USART_DMA_init(void);
#endif

static const modbus_RTU_driver_struct_t slave_RTU_driver_interface = {
    .init = slave_usart_init,
    .send = slave_usart_send,
    .enable_rcev = slave_enable_usart_rx_interrupt,
    .disable_rcev = slave_disable_usart_rx_interrupt,
    .subscribe_t_1_5_char_expired_cb = slave_t_1_5_char_expired_callback_subscribe,
    .subscribe_msg_tx_done_cb = slave_msg_tx_done_callback_subscribe,
    .subscribe_t_3_5_char_expired_cb = slave_t_3_5_char_expired_callback_subscribe,
    .subscribe_modbus_frame_error_cb = slave_msg_frame_erroro_callback_subscribe,
};

const modbus_RTU_driver_struct_t *get_slave_RTU_driver_interface(void)
{
    return &slave_RTU_driver_interface;
}

static void slave_usart_init(uint32_t Baud, parity_t parity)
{
    USART_GPIO_init();
#if SLAVE_USE_DMA == ON
    USART_DMA_init();
#endif
    USART_module_config(Baud, parity);
    USART_set_and_enable_interrupts();
    slave_TIMER_init(Baud);
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
}

static void slave_usart_send(volatile const modbus_buf_t *tx_msg, volatile modbus_buf_size_t msg_len)
{
    if ((tx_msg != NULL) && (msg_len > 0))
    {
#if SLAVE_USART_DE_HW_CONTROLL == OFF
        // ustaw stan wysoki na DE
        MODBUS_SLAVE_USART_DE_PORT->BSRR |= MODBUS_SLAVE_USART_DE_SET_PIN;
#endif
#if SLAVE_USE_DMA == OFF
        tx_buf.cur_byte_ptr = tx_msg;
        tx_buf.last_byte_ptr = tx_msg + (msg_len - 1);
        MODBUS_SLAVE_USART->TDR = *tx_msg;
        MODBUS_SLAVE_USART->CR1 |= (USART_CR1_TXEIE_TXFNFIE);

#else
        // According to RM0444 page 1039
        MODBUS_SLAVE_DMA_chanel->CPAR = (uint32_t)&(MODBUS_SLAVE_USART->TDR);
        MODBUS_SLAVE_DMA_chanel->CMAR = (uint32_t)(tx_msg);
        MODBUS_SLAVE_DMA_chanel->CNDTR = msg_len;
        MODBUS_SLAVE_DMA_chanel->CCR |= DMA_CCR_TCIE | //
                                         DMA_CCR_TEIE | //
                                         DMA_CCR_DIR |  //
                                         DMA_CCR_MINC | //
                                         DMA_CCR_PL;    //
        MODBUS_SLAVE_USART->ICR |= USART_ICR_TCCF;      // Clear TC Flag
        MODBUS_SLAVE_DMA_chanel->CCR |= DMA_CCR_EN;    // Enable DMA transfer
#endif
    }
    // disable timer and clear all flags -> needed for repeat request handle
    FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;

    // Wyłącz timer i generuj aktualizację
    MODBUS_SLAVE_TIMER->CR1 &= ~TIM_CR1_CEN;
    MODBUS_SLAVE_USART->ICR |= USART_ICR_RTOCF; // enable T1,5 char timer interrupt
}

static void slave_enable_usart_rx_interrupt(modbus_req_resp_t *recv_buf)
{
    rx_msg = recv_buf;
    MODBUS_SLAVE_USART->CR1 |= USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE;
}
static void slave_disable_usart_rx_interrupt(void)
{
    MODBUS_SLAVE_USART->CR1 &= ~(USART_CR1_RXNEIE_RXFNEIE | USART_CR1_PEIE);
    rx_msg = NULL;
}

static void slave_t_1_5_char_expired_callback_subscribe(driver_subscr_cb_t callback)
{
    slave_t_1_5_char_break_cb = callback;
}

static void slave_msg_tx_done_callback_subscribe(driver_subscr_cb_t callback)
{
    slave_msg_tx_complete_cb = callback;
}

static void slave_t_3_5_char_expired_callback_subscribe(driver_subscr_cb_t callback)
{
    slave_t_3_5_char_break_cb = callback;
}

static void slave_msg_frame_erroro_callback_subscribe(driver_subscr_cb_t callback)
{
    slave_frame_error_cb = callback;
}

#if SLAVE_USE_DMA == ON
void MODBUS_SLAVE_DMA_IRQHandler(void)
{
    uint32_t dma_ISR = MODBUS_SLAVE_DMA->ISR;

    // ======= DMA TRANSMISSION FINISHED WITH NO ERROR =======
    if (dma_ISR & MODBUS_SLAVE_DMA_ISR_TCIF)
    {
        MODBUS_SLAVE_DMA_chanel->CCR &= ~(DMA_CCR_EN | DMA_CCR_TCIE | DMA_CCR_TEIE);
        MODBUS_SLAVE_DMA->IFCR |= MODBUS_SLAVE_DMA_ISR_TCIF;
        MODBUS_SLAVE_USART->ICR |= USART_ICR_TCCF;
        MODBUS_SLAVE_USART->CR1 |= USART_CR1_TCIE;
    }

    // ======= DMA TEIF ERROR DETECTED =======
    if (dma_ISR & MODBUS_SLAVE_DMA_ISR_TEIF)
    {
        MODBUS_SLAVE_DMA_chanel->CCR &= ~(DMA_CCR_EN | DMA_CCR_TCIE | DMA_CCR_TEIE);
        MODBUS_SLAVE_DMA->IFCR |= MODBUS_SLAVE_DMA_ISR_TEIF;
#if SLAVE_USART_DE_HW_CONTROLL == OFF
        MODBUS_SLAVE_USART_DE_PORT->BSRR |= MODBUS_SLAVE_USART_DE_RESET_PIN;
#endif
        if (NULL != slave_msg_tx_complete_cb)
        {
            slave_msg_tx_complete_cb();
        }
    }
}
#endif

void MODBUS_SLAVE_USART_IRQHandler(void)
{
    uint32_t modbus_slave_usart_ISR = MODBUS_SLAVE_USART->ISR;

    // ======= TIMEOUT (1.5T Modbus) =======
    if (modbus_slave_usart_ISR & USART_ISR_RTOF)
    {
        MODBUS_SLAVE_USART->ICR |= USART_ICR_RTOCF;

        MODBUS_SLAVE_TIMER->EGR |= TIM_EGR_UG;  // Generuj update (przeładuj rejestry)
        MODBUS_SLAVE_TIMER->CR1 |= TIM_CR1_CEN; // Ponownie włącz timer

        if (NULL != slave_t_1_5_char_break_cb)
        {
            slave_t_1_5_char_break_cb();
        }
        FRAME_DETECTION_FLAG = FRAME_RECEIVED;

    }

    // ======= RECIVER ERROR DETECTION =======
    if (modbus_slave_usart_ISR & (USART_ISR_FE | USART_ISR_NE | USART_ISR_PE | USART_ISR_ORE))
    {
        // Frame Error (FE)
        if (modbus_slave_usart_ISR & USART_ISR_FE)
        {
            MODBUS_SLAVE_USART->ICR = USART_ICR_FECF;
        }

        // Noise Error (NE)
        if (modbus_slave_usart_ISR & USART_ISR_NE)
        {
            MODBUS_SLAVE_USART->ICR = USART_ICR_NECF;
        }

        // Parity Error (PE)
        if (modbus_slave_usart_ISR & USART_ISR_PE)
        {
            MODBUS_SLAVE_USART->ICR = USART_ICR_PECF;
        }

        // Overrun Error (ORE)
        if (modbus_slave_usart_ISR & USART_ISR_ORE)
        {
            // Read data from RDR to avoid ORE setting right after ORE bit clear
            (void)MODBUS_SLAVE_USART->RDR;
            MODBUS_SLAVE_USART->ICR = USART_ICR_ORECF;
        }

        // Additional error service callback - optional and not implemented in MODBUS_LIB
        if (slave_frame_error_cb != NULL)
        {
            slave_frame_error_cb();
        }

        // MODBUS_SLAVE_TIMER->CR1 &= ~TIM_CR1_CEN;  // Wyłącz timer
        // MODBUS_SLAVE_TIMER->SR &= ~TIM_SR_UIF;  // Zerowanie flagi przepełnienia
        MODBUS_SLAVE_TIMER->CR1 &= ~TIM_CR1_CEN;
    }

    // ======= DATA RECIVED INTERUPT =======
    if (modbus_slave_usart_ISR & USART_ISR_RXNE_RXFNE)
    {
        MODBUS_SLAVE_TIMER->CR1 &= ~TIM_CR1_CEN;
        if ((!modbus_RTU_store_byte(rx_msg, MODBUS_SLAVE_USART->RDR) || (FRAME_RECEIVED == FRAME_DETECTION_FLAG)) && (NULL != slave_frame_error_cb))
        {
            slave_frame_error_cb();
        }
    }
#if SLAVE_USE_DMA == OFF
    if ((modbus_slave_usart_ISR & USART_ISR_TXE_TXFNF) && (MODBUS_SLAVE_USART->CR1 & USART_CR1_TXEIE_TXFNFIE))
    {
        if (tx_buf.cur_byte_ptr < tx_buf.last_byte_ptr)
        {
            tx_buf.cur_byte_ptr++;
            MODBUS_SLAVE_USART->TDR = *tx_buf.cur_byte_ptr;
        }
        else
        {
            // koniec nadawania wyłącz przerwanie TXE i włącz RX
            MODBUS_SLAVE_USART->CR1 &= ~(USART_CR1_TXEIE_TXFNFIE);
            // włącz przerwanie Transfer completed
            MODBUS_SLAVE_USART->ICR |= USART_ICR_TCCF;
            MODBUS_SLAVE_USART->CR1 |= USART_CR1_TCIE;
        }
    }

#endif
    // ======= USART TX DATA COMPLETED =======
    if ((modbus_slave_usart_ISR & USART_ISR_TC) && (MODBUS_SLAVE_USART->CR1 & USART_CR1_TCIE))
    {
        if (NULL != slave_msg_tx_complete_cb)
        {
            slave_msg_tx_complete_cb();
        }
        // wyłącz przerwanie transfer compleated i skasuj flage przerwania
        MODBUS_SLAVE_USART->CR1 &= ~(USART_CR1_TCIE);
        MODBUS_SLAVE_USART->ICR |= USART_ICR_TCCF;
#if SLAVE_USART_DE_HW_CONTROLL == OFF
        // ustaw stan niski na DE
        MODBUS_SLAVE_USART_DE_PORT->BSRR |= MODBUS_SLAVE_USART_DE_RESET_PIN;
#endif
    }
}

void MODBUS_SLAVE_TIMER_IRQHandler(void)
{
    if (MODBUS_SLAVE_TIMER->SR & TIM_SR_UIF)
    {
        if (NULL != slave_t_3_5_char_break_cb)
        {
            slave_t_3_5_char_break_cb();
        }
        FRAME_DETECTION_FLAG = WAITING_FOR_FRAME;
        MODBUS_SLAVE_TIMER->SR &= ~TIM_SR_UIF;
    }
}

static void USART_GPIO_init(void)
{
    // enable clk for modbus_gpio — G474: GPIO clocks on AHB2 (G070 used IOPENR)
    RCC->MODBUS_SLAVE_GPIO_CLK_REG |= MODBUS_SLAVE_USART_GPIO_RX_TX_CLK_EN;
    RCC->MODBUS_SLAVE_GPIO_CLK_REG |= MODBUS_SLAVE_USART_GPIO_DE_CLK_EN;
    // config gpio mode
    MODBUS_SLAVE_USART_RX_TX_PORT->MODER &= ~(MODBUS_SLAVE_USART_TX_MODE_Msk | MODBUS_SLAVE_USART_RX_MODE_Msk);
    MODBUS_SLAVE_USART_RX_TX_PORT->MODER |= (MODBUS_SLAVE_USART_TX_MODE | MODBUS_SLAVE_USART_RX_MODE);
    MODBUS_SLAVE_USART_DE_PORT->MODER &= ~(MODBUS_SLAVE_USART_DE_MODE_Msk);
    MODBUS_SLAVE_USART_DE_PORT->MODER |= (MODBUS_SLAVE_USART_DE_MODE);
    // set alternate function for GPIO
    MODBUS_SLAVE_USART_RX_TX_PORT->AFR[MODBUS_SLAVE_USART_RX_TX_AF_REG] &= ~(MODBUS_SLAVE_USART_TX_AF_Msk | MODBUS_SLAVE_USART_TX_AF_Msk);
    MODBUS_SLAVE_USART_RX_TX_PORT->AFR[MODBUS_SLAVE_USART_RX_TX_AF_REG] |= (MODBUS_SLAVE_USART_TX_AF | MODBUS_SLAVE_USART_RX_AF);
#if SLAVE_USART_DE_HW_CONTROLL == ON
    MODBUS_SLAVE_USART_DE_PORT->AFR[MODBUS_SLAVE_USART_DE_AF_REG] &= ~(MODBUS_SLAVE_USART_DE_AF_Msk);
    MODBUS_SLAVE_USART_DE_PORT->AFR[MODBUS_SLAVE_USART_DE_AF_REG] |= (MODBUS_SLAVE_USART_DE_AF);
#else
    MODBUS_SLAVE_USART_DE_PORT->PUPDR |= MODBUS_SLAVE_USART_DE_PUPDR; // only for DE manual controll
#endif
}

static void USART_module_config(uint32_t Baud, parity_t parity)
{
    // enable clk
    RCC->MODBUS_SLAVE_USART_CLK |= MODBUS_SLAVE_USART_CLK_EN;
    // set all bits in CR1 register
    MODBUS_SLAVE_USART->CR1 |= (USART_CR1_RE | USART_CR1_TE | USART_CR1_RTOIE);
    if (NONE == parity)
    {
        MODBUS_SLAVE_USART->CR1 &= ~(USART_CR1_PCE | USART_CR1_PS | USART_CR1_M0);
        MODBUS_SLAVE_USART->CR2 |= USART_CR2_STOP_1;
    }
    else if (ODD == parity)
    {
        MODBUS_SLAVE_USART->CR1 |= (USART_CR1_PCE | USART_CR1_PS | USART_CR1_M0);
    }
    else
    {
        MODBUS_SLAVE_USART->CR1 &= ~(USART_CR1_PS);
        MODBUS_SLAVE_USART->CR1 |= USART_CR1_PCE | USART_CR1_M0;
    }
    MODBUS_SLAVE_USART->CR1 |= USART_CR1_DEAT_3 |
                               USART_CR1_DEDT_3; // set DEAT and DEDT to 8* sampling time
    MODBUS_SLAVE_USART->CR2 |= USART_CR2_RTOEN;  //
#if SLAVE_USART_DE_HW_CONTROLL == ON
    MODBUS_SLAVE_USART->CR3 |= USART_CR3_OVRDIS | USART_CR3_DEM; // DEM -> hardware flow controll

#else
    MODBUS_SLAVE_USART->CR3 |= USART_CR3_OVRDIS; //
#endif

    MODBUS_SLAVE_USART->BRR = MODBUS_SLAVE_USART_CLK_FREQ / Baud; // set expected baudrate. For over8=1 CLk_FREQ must be multiply by 2
    MODBUS_SLAVE_USART->RTOR = get_RTOR_value(Baud);             // set End Of Frame delay
#if SLAVE_USE_DMA == ON
    MODBUS_SLAVE_USART->CR3 |= USART_CR3_DMAT; // Enable DMA tx
#endif
    MODBUS_SLAVE_USART->CR1 |= (USART_CR1_UE); // USART enable
}


/**
 * @brief Oblicza wartość RTOR (Receiver Timeout) dla Modbus RTU
 *
 * Dla STM32 w trybie 1.5T:
 * - Dla baud <= 19200: używamy stałej liczby bitów (17 bitów) odpowiadającej 1,5 znaku (11 bitów znak + start/stop/parity)
 * - Dla baud > 19200: standard Modbus zaleca stosowanie stałego timeoutu 0,75 ms
 *   niezależnie od liczby bitów w znaku.
 *
 * @param baud Prędkość transmisji w bodach
 * @return uint32_t RTOR w "bitach" do zapisania w rejestrze STM32
 */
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
    NVIC_SetPriority(MODBUS_SLAVE_USART_IRQN, MODBUS_SLAVE_USART_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_SLAVE_USART_IRQN);
}

static void slave_TIMER_init(baud_t baud)
{
    /* Count the remaining silence after receiver timeout. */
    MODBUS_SLAVE_TIMER_APBENR |= MODBUS_SLAVE_TIMER_CLK_EN;
    MODBUS_SLAVE_TIMER->CR1 |= TIM_CR1_OPM | TIM_CR1_URS;
    MODBUS_SLAVE_TIMER->DIER = TIM_DIER_UIE;
    MODBUS_SLAVE_TIMER->PSC = MODBUS_SLAVE_TIMER_CLK_FREQ / 1000000 - 1;
    MODBUS_SLAVE_TIMER->ARR = get_ARR_value(baud);

    NVIC_SetPriority(MODBUS_SLAVE_TIMER_IRQN, MODBUS_SLAVE_TIMER_IRQ_PRIORITY);
    NVIC_EnableIRQ(MODBUS_SLAVE_TIMER_IRQN);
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

#if SLAVE_USE_DMA == ON
static void USART_DMA_init(void)
{
    /* DMA controller clock enable — G474: DMA clock on AHB1 (G070 used AHBENR) */
    RCC->MODBUS_SLAVE_DMA_CLK_REG |= MODBUS_SLAVE_DMA_CLK_EN;
    /* DMA1_Channel_IRQn interrupt configuration */
    NVIC_SetPriority(MODBUS_SLAVE_DMA_IRQN, 0); // ToDo ustalić priorytety
    NVIC_EnableIRQ(MODBUS_SLAVE_DMA_IRQN);

    MODBUS_SLAVE_DMAMUX_Chanel->CCR &= ~(DMAMUX_CxCR_DMAREQ_ID);
    MODBUS_SLAVE_DMAMUX_Chanel->CCR |= (MODBUS_SLAVE_USART_TX_RESOURCE);
}
#endif
