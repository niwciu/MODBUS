#pragma once

#include <stdbool.h>

#include "modbus_driver_config.h"

static USART_TypeDef usart;
static TIM_TypeDef timer;

static GPIO_TypeDef gpio;
static GPIO_TypeDef de_port;
#undef MODBUS_USART_TX_PORT
#undef MODBUS_USART_RX_PORT
#define MODBUS_USART_TX_PORT (&gpio)
#define MODBUS_USART_RX_PORT (&gpio)
#ifndef TEST_IRQ
static DMA_TypeDef dma;
static DMA_Channel_TypeDef channel;
static DMAMUX_Channel_TypeDef mux;
#endif
static RCC_TypeDef clocks;

#undef MODBUS_USART
#undef MODBUS_TIMER
#undef MODBUS_USART_DE_PORT
#undef MODBUS_USART_HW_DE_PORT
#undef MODBUS_DMA
#undef MODBUS_DMA_CHANNEL
#undef MODBUS_DMAMUX_CHANNEL
#undef RCC
#undef NVIC_SetPriority
#undef NVIC_EnableIRQ
static bool USART_disabled;
static uint32_t primask_mock;
#define __get_PRIMASK() primask_mock
#define __disable_irq() (primask_mock = 1U)
#define __set_PRIMASK(mask) (primask_mock = (mask))

static USART_TypeDef *get_USART(void)
{
    if (0 == (usart.CR1 & USART_CR1_UE))
    {
        USART_disabled = true;
    }
    return &usart;
}

#define MODBUS_USART get_USART()
#define MODBUS_TIMER (&timer)
#define MODBUS_USART_DE_PORT (&de_port)
#define MODBUS_USART_HW_DE_PORT (&de_port)
#define MODBUS_DMA (&dma)
#define MODBUS_DMA_CHANNEL (&channel)
#define MODBUS_DMAMUX_CHANNEL (&mux)
#define RCC (&clocks)
#define NVIC_SetPriority(irq, priority) ((void)0)
#define NVIC_EnableIRQ(irq) ((void)0)

#include "modbus_driver_interface.c"
#include TX_SOURCE
#include DE_SOURCE
