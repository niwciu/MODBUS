/**
 * @file STM32_RTU_test.c
 * @brief Exercise the example USART interrupt with RAM-backed CMSIS registers.
 */
#include <assert.h>
#include "modbus_driver_config.h"

static USART_TypeDef usart;
static TIM_TypeDef timer;

#ifdef MASTER_USE_DMA
#undef MODBUS_MASTER_USART
#undef MODBUS_MASTER_TIMER
#define MODBUS_MASTER_USART (&usart)
#define MODBUS_MASTER_TIMER (&timer)
#define USART_IRQ MODBUS_MASTER_USART_IRQHandler
#define TIMER_IRQ MODBUS_MASTER_TIMER_IRQHandler
#define get_driver get_master_RTU_driver_interface
#else
#undef MODBUS_SLAVE_USART
#undef MODBUS_SLAVE_TIMER
#define MODBUS_SLAVE_USART (&usart)
#define MODBUS_SLAVE_TIMER (&timer)
#define USART_IRQ MODBUS_SLAVE_USART_IRQHandler
#define TIMER_IRQ MODBUS_SLAVE_TIMER_IRQHandler
#define get_driver get_slave_RTU_driver_interface
#endif

#include "modbus_driver_interface.c"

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
    const modbus_RTU_driver_struct_t *driver = get_driver();
    modbus_buf_t data[256] = {0};
    modbus_req_resp_t msg = {.data = data, .len = 0};

    assert(17 == get_RTOR_value(1200));
    assert(17916 == get_ARR_value(1200));
    assert(2239 == get_ARR_value(9600));
    assert(87 == get_RTOR_value(115200));
    assert(994 == get_ARR_value(115200));

    // Simulate a pending byte before the first buffer is armed.
    usart.ISR = USART_ISR_RXNE_RXFNE;
    usart.RDR = 42;
    USART_IRQ();
    driver->subscribe_modbus_frame_error_cb(frame_error_callback);
    driver->subscribe_t_1_5_char_expired_cb(timer_callback);
    driver->subscribe_t_3_5_char_expired_cb(timer_callback);
    driver->enable_rcev(&msg);
    for (int i = 0; i < 255; i++)
    {
        USART_IRQ();
    }
    assert(0 == frame_errors);
    assert(0 == (timer.CR1 & TIM_CR1_CEN));
    usart.RDR = 99;
    USART_IRQ();
    assert(1 == frame_errors);
    assert(255 == msg.len);
    assert(42 == data[0]);
    assert(42 == data[254]);
    assert(0 == data[255]);

    usart.ISR = USART_ISR_RTOF;
    USART_IRQ();
    assert(1 == timer_events);
    assert(0 != (timer.CR1 & TIM_CR1_CEN));
    timer.SR = TIM_SR_UIF;
    TIMER_IRQ();
    assert(2 == timer_events);
    return 0;
}
