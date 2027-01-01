#include <assert.h>
#include <avr/io.h>
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_RTU.h"
#include "modbus_avr_baud.h"

volatile uint8_t UCSR0A, UCSR0B, UCSR0C, UBRR0H, UBRR0L, UDR0;
volatile uint8_t DDRD, PORTD, TCCR1A, TCCR1B, TIMSK1, TIFR1;
volatile uint16_t OCR1A, TCNT1;

int main(void)
{
    avr_baud_config_t config;
    assert(get_avr_baud_config(16000000, 2000000, 9600, &config));
    assert(!config.double_speed && (103 == config.ubrr));
    assert(get_avr_baud_config(16000000, 2000000, 115200, &config));
    assert(config.double_speed && (16 == config.ubrr));
    assert(get_avr_baud_config(16000000, 2000000, 1200, &config));
    assert(!get_avr_baud_config(16000000, 2000000, 2000000, &config));
    assert(MODBUS_INIT_INVALID_ARG_ERR == modbus_master_init(RTU, 2000000, NONE));
    assert(MODBUS_INIT_INVALID_ARG_ERR == modbus_slave_init(RTU, 2000000, NONE, 1));
    assert(!get_avr_baud_config(16000000, 2000000, 0, &config));
    assert(!get_avr_baud_config(16000000, 2000000, UINT32_MAX, &config));
    assert(!get_avr_baud_config(16000000, 2000000, 600, &config));
    assert(!get_avr_baud_config(16000000, 2000000, 230400, &config));
    assert(!get_avr_baud_config(16000000, 100000, 100, &config));

    assert(MODBUS_INIT_OK == modbus_master_init(RTU, 115200, NONE));
    assert(!master_modbus_tx_failed());
    assert((1 << U2X0) == UCSR0A);
    assert((0 == UBRR0H) && (16 == UBRR0L));
    assert(MODBUS_INIT_INVALID_ARG_ERR == modbus_master_init(RTU, 230400, NONE));
    assert(16 == UBRR0L);

    assert(MODBUS_INIT_OK == modbus_slave_init(RTU, 9600, EVEN, 1));
    assert(!slave_modbus_tx_failed());
    assert((0 == UCSR0A) && (103 == UBRR0L));
    assert(MODBUS_INIT_INVALID_ARG_ERR == modbus_slave_init(RTU, 600, NONE, 1));
    assert(103 == UBRR0L);
    assert(MODBUS_INIT_OK == modbus_slave_init(RTU, 115200, NONE, 1));
    assert(((1 << U2X0) == UCSR0A) && (16 == UBRR0L));
    return 0;
}
