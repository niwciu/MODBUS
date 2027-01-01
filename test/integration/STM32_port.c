#include "unity/fixture/unity_fixture.h"
#include "../driver/STM32_registers.h"

#define timer_EVENT MODBUS_PORT(timer_EVENT)

bool MODBUS_PORT(tx_active)(void)
{
#ifdef TEST_IRQ
    return 0 != (usart.CR1 & USART_CR1_TXEIE_TXFNFIE);
#else
    return 0 != (channel.CCR & DMA_CCR_EN);
#endif
}

void timer_EVENT(void)
{
    TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
    timer.CR1 &= ~TIM_CR1_CEN;
    timer.SR = TIM_SR_UIF;
    MODBUS_TIMER_IRQHandler();
}

void MODBUS_PORT(receive_byte)(modbus_buf_t data)
{
    usart.RDR = data;
    usart.ISR = USART_ISR_RXNE_RXFNE;
    MODBUS_USART_IRQHandler();
    usart.ISR = 0;
}

void MODBUS_PORT(receive_frame)(const modbus_buf_t *data, unsigned int len)
{
    TEST_ASSERT_TRUE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
    while (len--)
    {
        usart.RDR = *data++;
        usart.ISR = USART_ISR_RXNE_RXFNE;
        MODBUS_USART_IRQHandler();
    }
    usart.ISR = USART_ISR_RTOF;
    MODBUS_USART_IRQHandler();
    usart.ISR = 0;
}

void MODBUS_PORT(interrupt_gap)(unsigned int event)
{
    const uint32_t activity[] = {USART_ISR_BUSY, USART_ISR_RXNE_RXFNE, USART_ISR_FE, USART_ISR_NE, USART_ISR_PE, USART_ISR_ORE};
    // BUSY can clear without a byte (0) or precede RXNE (6). Only data and errors raise a USART interrupt.
    bool timer_first = (event <= 6);
    unsigned int index = event % 6;
    TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
    timer.CR1 &= ~TIM_CR1_CEN;
    timer.SR = TIM_SR_UIF;
    usart.RDR = 0x55;
    usart.ISR = activity[index];
    if (timer_first)
    {
        MODBUS_TIMER_IRQHandler();
        TEST_ASSERT_TRUE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
        TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
        TEST_ASSERT_EQUAL_UINT32(4010, timer.ARR);
        if (6 == event)
        {
            usart.ISR = USART_ISR_RXNE_RXFNE;
        }
    }
    if (0 != event)
    {
        MODBUS_USART_IRQHandler();
    }
    usart.ISR = 0;
    MODBUS_TIMER_IRQHandler();
    TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
    TEST_ASSERT_EQUAL_UINT32(4010, timer.ARR);
}

static void check_DE(void)
{
#ifdef TEST_SW
    TEST_ASSERT_EQUAL_UINT32(MODBUS_USART_DE_SET_PIN, de_port.BSRR);
#else
    TEST_ASSERT_TRUE(usart.CR3 & USART_CR3_DEM);
#endif
}

void MODBUS_PORT(send_frame)(modbus_buf_t *data, unsigned int len)
{
    TEST_ASSERT_EQUAL_UINT32(0, primask_mock);
    TEST_ASSERT_TRUE(MODBUS_PORT(tx_active)());
#ifdef TEST_IRQ
    for (unsigned int i = 0; i < len; i++)
    {
        data[i] = usart.TDR;
        usart.ISR = USART_ISR_TXE_TXFNF;
        MODBUS_USART_IRQHandler();
    }
#else
    TEST_ASSERT_EQUAL_UINT32(len, channel.CNDTR);
    // Non-PIE host executable keeps the static RTU buffers in the CMSIS address range.
    const modbus_buf_t *buf = (const modbus_buf_t *)(uintptr_t)channel.CMAR;
    for (unsigned int i = 0; i < len; i++)
    {
        data[i] = buf[i];
    }
    channel.CNDTR = 0;
    dma.ISR = MODBUS_DMA_ISR_TCIF;
    MODBUS_DMA_IRQHandler();
#endif
    check_DE();
    TEST_ASSERT_TRUE(usart.CR1 & USART_CR1_TCIE);
    usart.ISR = USART_ISR_TC;
    MODBUS_USART_IRQHandler();
    usart.ISR = 0;
#ifdef TEST_SW
    TEST_ASSERT_EQUAL_UINT32(MODBUS_USART_DE_RESET_PIN, de_port.BSRR);
#endif
}

#ifndef TEST_IRQ
void MODBUS_PORT(check_gap)(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, primask_mock);
    TEST_ASSERT_EQUAL_UINT32(4010, timer.ARR);
    TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
}

void MODBUS_PORT(set_rxne)(void)
{
    usart.ISR = USART_ISR_RXNE_RXFNE;
}

void MODBUS_PORT(set_busy)(bool busy)
{
    usart.ISR = busy ? USART_ISR_BUSY : 0;
}

void MODBUS_PORT(busy_EVENT)(void)
{
    usart.ISR = USART_ISR_BUSY;
    timer_EVENT();
    usart.ISR = 0;
}

void MODBUS_PORT(dma_error_EVENT)(unsigned int sent)
{
    TEST_ASSERT_TRUE(MODBUS_PORT(tx_active)());
    channel.CNDTR -= sent;
    usart.ISR = 0;
    dma.ISR = MODBUS_DMA_ISR_TEIF | MODBUS_DMA_ISR_TCIF;
    MODBUS_DMA_IRQHandler();
    MODBUS_DMA_IRQHandler();
    check_DE();
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_TCIE);
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RE);
}

void MODBUS_PORT(drain_tx)(bool tc)
{
    TEST_ASSERT_EQUAL_UINT32(23000000U / (MODBUS_USART_CLK_FREQ / usart.BRR), timer.ARR);
    USART_disabled = false;
    usart.ISR = tc ? USART_ISR_TC : 0;
    MODBUS_USART_IRQHandler();
    timer_EVENT();
    TEST_ASSERT_EQUAL(!tc, USART_disabled);
    TEST_ASSERT_TRUE(usart.CR1 & USART_CR1_UE);
    TEST_ASSERT_EQUAL_UINT32(4010, timer.ARR);
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
#ifdef TEST_SW
    TEST_ASSERT_EQUAL_UINT32(MODBUS_USART_DE_RESET_PIN, de_port.BSRR);
#endif
    usart.ISR = USART_ISR_BUSY;
    timer_EVENT();
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
    usart.ISR = USART_ISR_RXNE_RXFNE | USART_ISR_RTOF;
    MODBUS_USART_IRQHandler();
    timer_EVENT();
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
    usart.ISR = 0;
}
#endif

#ifdef TEST_TX_ENTRY
void master_set_tx_event(void (*event)(void), bool before_enable);
static driver_subscr_cb_t frame_end;
static unsigned int frame_end_events;

static void frame_end_event(void)
{
    frame_end_events++;
    frame_end();
}

void master_late_events(void)
{
    usart.RDR = 0x55;
    usart.ISR = USART_ISR_RXNE_RXFNE;
    MODBUS_USART_IRQHandler();
    usart.ISR = USART_ISR_RTOF;
    MODBUS_USART_IRQHandler();
    usart.ISR = 0;
    timer.SR = TIM_SR_UIF;
    MODBUS_TIMER_IRQHandler();
}

unsigned int master_old_timer_EVENT(void)
{
    frame_end_events = 0;
    frame_end = t_3_5_char_break_cb;
    t_3_5_char_break_cb = frame_end_event;
    master_late_events();
    t_3_5_char_break_cb = frame_end;
    return frame_end_events;
}

static unsigned int error_index;

void master_receive_error(unsigned int index, modbus_buf_t data)
{
    static const uint32_t errors[] = {USART_ISR_FE, USART_ISR_NE, USART_ISR_PE, USART_ISR_ORE};
    usart.RDR = data;
    usart.ISR = USART_ISR_RXNE_RXFNE | errors[index];
    MODBUS_USART_IRQHandler();
    usart.ISR = 0;
}

static void stale_error(void)
{
    master_receive_error(error_index, 0x55);
}

void master_set_error_before_tx(unsigned int index)
{
    error_index = index;
    master_set_tx_event(stale_error, false);
}

static bool stale_byte;
static bool old_timer;

void master_pending_byte(void)
{
    TEST_ASSERT_TRUE(usart.CR1 & USART_CR1_RE);
    TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
    usart.RQR = 0;
    usart.RDR = 0x55;
    usart.ISR = USART_ISR_RXNE_RXFNE;
    stale_byte = true;
}

void master_pending_timer(void)
{
    TEST_ASSERT_TRUE(timer.CR1 & TIM_CR1_CEN);
    TEST_ASSERT_EQUAL_UINT32(2239, timer.ARR);
    old_timer = true;
}

void master_check_frame_timer(void)
{
    TEST_ASSERT_FALSE(old_timer);
    TEST_ASSERT_EQUAL_UINT32(2239, timer.ARR);
}

static void (*tx_event)(void);
static void *event_entry;

void master_set_tx_event(void (*event)(void), bool before_enable)
{
    tx_event = event;
    event_entry = before_enable ? (void *)master_bind_rx_buffer : (void *)usart_send;
}

void master_set_claim_event(void (*event)(void))
{
    tx_event = event;
    event_entry = (void *)modbus_tx_claim;
}

void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function, void *caller)
{
    (void)caller;
    if (stale_byte && (function == (void *)usart_send))
    {
        stale_byte = false;
        if (usart.RQR & USART_RQR_RXFRQ)
        {
            usart.ISR = 0;
        }
        if (usart.CR1 & USART_CR1_RXNEIE_RXFNEIE)
        {
            MODBUS_USART_IRQHandler();
            usart.ISR = 0;
        }
        TEST_ASSERT_EQUAL(0, rx_msg->len);
        TEST_ASSERT_FALSE(usart.CR1 & USART_CR1_RXNEIE_RXFNEIE);
    }
#ifndef TEST_IRQ
    if (old_timer && (function == (void *)tx_blocked))
    {
        TEST_ASSERT_EQUAL_UINT32(1, primask_mock);
        timer.SR = TIM_SR_UIF;
    }
    if (old_timer && (function == (void *)start_timer))
    {
        TEST_ASSERT_FALSE(timer.SR & TIM_SR_UIF);
        timer.SR = TIM_SR_UIF;
        if (!primask_mock)
        {
            MODBUS_TIMER_IRQHandler();
        }
        TEST_ASSERT_EQUAL_UINT32(1, primask_mock);
        TEST_ASSERT_FALSE(timer.CR1 & TIM_CR1_CEN);
    }
#endif
    if ((function == (void *)modbus_tx_claim) || (function == (void *)modbus_tx_start))
    {
        TEST_ASSERT_EQUAL_UINT32(1, primask_mock);
    }
    if ((NULL != tx_event) && (function == event_entry))
    {
        void (*event)(void) = tx_event;
        tx_event = NULL;
        event();
    }
}

void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function, void *caller)
{
    (void)function;
    (void)caller;
#ifndef TEST_IRQ
    if (old_timer && (function == (void *)start_timer))
    {
        TEST_ASSERT_EQUAL_UINT32(1, primask_mock);
        TEST_ASSERT_FALSE(timer.SR & TIM_SR_UIF);
        TEST_ASSERT_EQUAL(WAITING_FOR_SILENCE, tx_status);
    }
    if (old_timer && (function == (void *)master_modbus_tx_blocked))
    {
        old_timer = false;
        TEST_ASSERT_EQUAL_UINT32(0, primask_mock);
        MODBUS_TIMER_IRQHandler();
        TEST_ASSERT_EQUAL(WAITING_FOR_SILENCE, tx_status);
    }
#endif
}
#endif
