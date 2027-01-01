#pragma once

#include <stdint.h>

extern volatile uint8_t UCSR0A, UCSR0B, UCSR0C, UBRR0H, UBRR0L, UDR0;
extern volatile uint8_t DDRD, PORTD, TCCR1A, TCCR1B, TIMSK1, TIFR1;
extern volatile uint16_t OCR1A, TCNT1;

enum
{
    RXC0 = 7,
    OCF1A = 1,
    U2X0 = 1,
    UPE0 = 2,
    DOR0 = 3,
    FE0 = 4,
    TXEN0 = 3,
    RXEN0 = 4,
    UDRIE0 = 5,
    TXCIE0 = 6,
    RXCIE0 = 7,
    UCSZ00 = 1,
    UCSZ01 = 2,
    USBS0 = 3,
    UPM00 = 4,
    UPM01 = 5,
    PD2 = 2,
    CS10 = 0,
    CS11 = 1,
    CS12 = 2,
    WGM12 = 3,
    OCIE1A = 1
};
