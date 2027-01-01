/**
 * @file modbus_de_sw.c
 * @brief STM32 Modbus RTU driver.
 */
#include "modbus_driver_private.h"

void modbus_DE_init(void)
{
    RCC->MODBUS_GPIO_CLK_REG |= MODBUS_USART_GPIO_DE_CLK_EN;
    MODBUS_USART_DE_PORT->MODER &= ~MODBUS_USART_DE_MODE_Msk;
    modbus_DE_reset();
    MODBUS_USART_DE_PORT->MODER |= MODBUS_USART_DE_SW_MODE;
    MODBUS_USART_DE_PORT->PUPDR &= ~MODBUS_USART_DE_PUPDR_Msk;
    MODBUS_USART_DE_PORT->PUPDR |= MODBUS_USART_DE_PUPDR;
}

void modbus_DE_config(void)
{
    MODBUS_USART->CR3 &= ~USART_CR3_DEM;
}

void modbus_DE_set(void)
{
    MODBUS_USART_DE_PORT->BSRR = MODBUS_USART_DE_SET_PIN;
}

void modbus_DE_reset(void)
{
    MODBUS_USART_DE_PORT->BSRR = MODBUS_USART_DE_RESET_PIN;
}
