/**
 * @file modbus_avr_baud.h
 * @brief Select the USART0 divisor and check the longest Timer1 interval.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint16_t ubrr;
    bool double_speed;
} avr_baud_config_t;

static inline bool get_avr_baud_config(uint32_t clock, uint32_t timer_freq, uint32_t baud, avr_baud_config_t *config)
{
    if ((0 == baud) || (baud > clock / 8U) || ((baud <= 19200U) && (22UL * timer_freq / baud > UINT16_MAX)))
    {
        return false;
    }

    // U2X offers twice the resolution. Prefer 16 samples when the divisor is even.
    uint32_t divisor = (clock / 8U + baud / 2U) / baud;
    bool double_speed = (divisor <= 4096U) && (0 != (divisor & 1U));
    if (!double_speed)
    {
        divisor = (clock / 16U + baud / 2U) / baud;
    }
    if ((0 == divisor) || (divisor > 4096U))
    {
        return false;
    }

    uint32_t expected_clock = baud * divisor * (double_speed ? 8UL : 16UL);
    uint32_t error = (clock > expected_clock) ? clock - expected_clock : expected_clock - clock;
    if (error > expected_clock / 40U) // Maximum divider error 2.5%.
    {
        return false;
    }
    config->double_speed = double_speed;
    config->ubrr = (uint16_t)(divisor - 1U);
    return true;
}
