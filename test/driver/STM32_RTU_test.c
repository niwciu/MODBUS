/**
 * @file STM32_RTU_test.c
 * @brief Exercise the example USART interrupt with RAM-backed CMSIS registers.
 */
#include <assert.h>
#include "STM32_registers.h"

static unsigned int completed;

static void tx_done(void)
{
#ifdef TEST_SW
    assert(MODBUS_USART_DE_RESET_PIN == de_port.BSRR);
#endif
    assert(0 == (usart.CR1 & USART_CR1_TCIE));
    completed++;
}

static void check_transmit(const modbus_RTU_driver_struct_t *driver)
{
    modbus_buf_t bytes[] = {42, 43};
    driver->subscribe_msg_tx_done_cb(tx_done);
    modbus_DE_init();
    modbus_DE_config();
    modbus_tx_init(115200);
    modbus_tx_config();
    driver->send(NULL, 2);
    driver->send(bytes, 0);
    assert(0 == usart.TDR);
#ifdef TEST_DMA
    assert(0 == channel.CNDTR);
#endif
    driver->send(bytes, 2);
#ifdef TEST_SW
    assert(0 == (usart.CR3 & USART_CR3_DEM));
    assert(MODBUS_USART_DE_SET_PIN == de_port.BSRR);
#else
    assert(0 != (usart.CR3 & USART_CR3_DEM));
    assert(0 == de_port.BSRR);
#endif
#ifdef TEST_DMA
    assert(MODBUS_USART_TX_RESOURCE == mux.CCR);
#ifdef RCC_AHB1ENR_DMAMUX1EN
    assert(0 != (clocks.AHB1ENR & RCC_AHB1ENR_DMAMUX1EN));
#endif
    assert(0 != (usart.CR3 & USART_CR3_DMAT));
    assert(2 == channel.CNDTR);
    assert(0 != (channel.CCR & DMA_CCR_EN));
    MODBUS_DMA_IRQHandler();
    assert(0 != (channel.CCR & DMA_CCR_EN));
    channel.CNDTR = 0;
    dma.ISR = MODBUS_DMA_ISR_TCIF;
    MODBUS_DMA_IRQHandler();
    assert(0 == (channel.CCR & DMA_CCR_EN));
#else
    assert(0 == (usart.CR3 & USART_CR3_DMAT));
    assert(42 == usart.TDR);
    usart.ISR = USART_ISR_TXE_TXFNF;
    MODBUS_USART_IRQHandler();
    assert(43 == usart.TDR);
    MODBUS_USART_IRQHandler();
#endif
    assert(0 == completed);
    assert(0 != (usart.CR1 & USART_CR1_TCIE));
#ifdef TEST_SW
    assert(MODBUS_USART_DE_SET_PIN == de_port.BSRR);
#endif
    usart.ISR = USART_ISR_TC;
    MODBUS_USART_IRQHandler();
    MODBUS_USART_IRQHandler();
    assert(1 == completed);
    assert(0 == (usart.CR1 & USART_CR1_TCIE));
#ifdef TEST_SW
    assert(MODBUS_USART_DE_RESET_PIN == de_port.BSRR);
#else
    assert(0 == de_port.BSRR);
#endif
#ifdef TEST_DMA
    const uint32_t errors[] = {MODBUS_DMA_ISR_TEIF, MODBUS_DMA_ISR_TEIF | MODBUS_DMA_ISR_TCIF, MODBUS_DMA_ISR_TCIF};
    for (unsigned int i = 0; i < 3; i++)
    {
        driver->send(bytes, 2);
        assert(!MODBUS_PORT(modbus_tx_failed)());
        channel.CNDTR -= (i != 0);
        usart.ISR = 0;
        dma.ISR = errors[i];
        MODBUS_DMA_IRQHandler();
        MODBUS_USART_IRQHandler();
        assert(!MODBUS_PORT(modbus_tx_failed)());
        assert(0 != (timer.CR1 & TIM_CR1_CEN));
        if (i)
        {
            usart.ISR = USART_ISR_TC;
            MODBUS_USART_IRQHandler();
        }
        timer.SR = TIM_SR_UIF;
        MODBUS_TIMER_IRQHandler();
        assert(!MODBUS_PORT(modbus_tx_failed)());
        assert(1749 == timer.ARR);
        usart.ISR = USART_ISR_RXNE_RXFNE;
        timer.SR = TIM_SR_UIF;
        MODBUS_TIMER_IRQHandler();
        assert(!MODBUS_PORT(modbus_tx_failed)());
        usart.ISR = 0;
        timer.SR = TIM_SR_UIF;
        MODBUS_TIMER_IRQHandler();
        assert(MODBUS_PORT(modbus_tx_failed)());
        assert(1 == completed);
        assert(0 == (channel.CCR & DMA_CCR_EN));
        assert(0 == (usart.CR1 & USART_CR1_TCIE));
#ifdef TEST_SW
        assert(MODBUS_USART_DE_RESET_PIN == de_port.BSRR);
#endif
    }
    driver->send(bytes, 2);
    channel.CNDTR = 0;
    dma.ISR = MODBUS_DMA_ISR_TCIF;
    MODBUS_DMA_IRQHandler();
    usart.ISR = USART_ISR_TC;
    MODBUS_USART_IRQHandler();
    assert(!MODBUS_PORT(modbus_tx_failed)());
    assert(2 == completed);
#endif
}

static unsigned int frame_errors;
static unsigned int timer_events;

static void frame_error_callback(void)
{
    frame_errors++;
}

static void timer_callback(void)
{
    timer_events++;
}

int main(void)
{
    const modbus_RTU_driver_struct_t *driver = get_RTU_driver_interface();
    modbus_buf_t data[256] = {0};
    modbus_req_resp_t msg = {.data = data, .len = 0};

    usart.PRESC = 2;
    usart.CR1 = USART_CR1_OVER8 | USART_CR1_FIFOEN;
    USART_module_config(115200, NONE);
    assert(0 == usart.PRESC);
    assert(0 == (usart.CR1 & (USART_CR1_OVER8 | USART_CR1_FIFOEN)));
    assert(USART_CR2_STOP_1 == (usart.CR2 & USART_CR2_STOP));
    USART_module_config(9600, EVEN);
    assert(0 == (usart.CR2 & USART_CR2_STOP));
    assert(0 != (usart.CR1 & USART_CR1_PCE));
    assert(0 == (usart.CR1 & USART_CR1_PS));
    assert((MODBUS_USART_CLK_FREQ + 4800U) / 9600 == usart.BRR);
    USART_module_config(9600, ODD);
    assert(0 != (usart.CR1 & USART_CR1_PS));
    USART_module_config(115200, NONE);
    assert(0 == (usart.CR1 & (USART_CR1_PS | USART_CR1_PCE | USART_CR1_M0)));
    assert(0 != (usart.CR1 & USART_CR1_UE));
    check_transmit(driver);
    const baud_t rates[] = {1200, 9600, 19200, 19201, 57600, 115200, 921600, MODBUS_USART_CLK_FREQ / 16U};
    for (unsigned int i = 0; i < sizeof(rates) / sizeof(rates[0]); i++)
    {
        baud_t baud = rates[i];
        assert(MODBUS_PORT(baud_rate_is_correct)(baud));
        USART_module_config(baud, NONE);
        uint64_t bit_ticks = usart.BRR;
        uint64_t rto = bit_ticks * usart.RTOR;
        uint64_t gap = rto + (get_ARR_value(baud) + 1U) * (MODBUS_USART_CLK_FREQ / 1000000U);
        assert(rto >= (baud <= 19200U ? 17U * bit_ticks : 750ULL * MODBUS_USART_CLK_FREQ / 1000000U));
        assert(2U * gap >= (baud <= 19200U ? 77U * bit_ticks : 3500ULL * MODBUS_USART_CLK_FREQ / 1000000U));
    }
    assert(17 == get_RTOR_value(1200));
    assert(17916 == get_ARR_value(1200));
    assert(2239 == get_ARR_value(9600));
    assert(87 == get_RTOR_value(115200));
    assert(994 == get_ARR_value(115200));

    // Simulate a pending byte before the first buffer is armed.
    usart.ISR = USART_ISR_RXNE_RXFNE;
    usart.RDR = 42;
    MODBUS_USART_IRQHandler();
    driver->subscribe_modbus_frame_error_cb(frame_error_callback);
    driver->subscribe_t_1_5_char_expired_cb(timer_callback);
    driver->subscribe_t_3_5_char_expired_cb(timer_callback);
    driver->enable_rcev(&msg);
    for (int i = 0; i < 255; i++)
    {
        MODBUS_USART_IRQHandler();
    }
    assert(0 == frame_errors);
    assert(0 == (timer.CR1 & TIM_CR1_CEN));
    usart.RDR = 99;
    MODBUS_USART_IRQHandler();
    assert(1 == frame_errors);
    assert(255 == msg.len);
    assert(42 == data[0]);
    assert(42 == data[254]);
    assert(0 == data[255]);

    usart.ISR = USART_ISR_RTOF;
    MODBUS_USART_IRQHandler();
    assert(1 == timer_events);
    assert(0 != (timer.CR1 & TIM_CR1_CEN));
    timer.SR = TIM_SR_UIF;
    MODBUS_TIMER_IRQHandler();
    assert(2 == timer_events);
    return 0;
}
