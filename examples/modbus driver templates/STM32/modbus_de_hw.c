/**
 * @file modbus_de_hw.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

void modbus_DE_init(void)
{
    RCC->MODBUS_GPIO_CLK_REG |= MODBUS_USART_GPIO_HW_DE_CLK_EN;
    MODBUS_USART_HW_DE_PORT->MODER &= ~MODBUS_USART_HW_DE_MODE_Msk;
    MODBUS_USART_HW_DE_PORT->MODER |= MODBUS_USART_HW_DE_MODE;
    MODBUS_USART_HW_DE_PORT->AFR[MODBUS_USART_DE_AF_REG] &= ~MODBUS_USART_DE_AF_Msk;
    MODBUS_USART_HW_DE_PORT->AFR[MODBUS_USART_DE_AF_REG] |= MODBUS_USART_DE_AF;
}

void modbus_DE_config(void)
{
    MODBUS_USART->CR1 |= USART_CR1_DEAT_3 | USART_CR1_DEDT_3;
    MODBUS_USART->CR3 |= USART_CR3_DEM;
}

// USART controls DE until the last stop bit.
void modbus_DE_set(void)
{
}

void modbus_DE_reset(void)
{
}
