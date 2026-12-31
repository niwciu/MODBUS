#include "unity/fixture/unity_fixture.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_config.h"
#include "modbus_driver_interface.c"

volatile uint8_t UCSR0A, UCSR0B, UCSR0C, UBRR0H, UBRR0L, UDR0;
volatile uint8_t DDRD, PORTD, TCCR1A, TCCR1B, TIMSK1;
volatile uint16_t OCR1A, TCNT1;

TEST_GROUP(AVR_echo_test);

static modbus_buf_t frame[] = {1, 6, 0, 0, 0, 42, 8, 21};
#ifndef TEST_MASTER
static modbus_reg_t hreg;
#endif
extern modbus_master_error_report_t modbus_master_error_rep;

TEST_SETUP(AVR_echo_test)
{
#ifdef TEST_MASTER
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 9600, NONE));
    modbus_master_error_rep = (modbus_master_error_report_t){0};
#else
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_slave_init(RTU, 9600, NONE, 1));
    hreg = 0;
    register_app_data_to_modbus_slave_hreg_table(0, &hreg);
#endif
}

TEST_TEAR_DOWN(AVR_echo_test)
{
#ifndef TEST_MASTER
    register_app_data_to_modbus_slave_hreg_table(0, NULL);
#endif
}

static void receive_byte(modbus_buf_t data)
{
    if ((UCSR0B & (1 << RXEN0)) && (UCSR0B & (1 << RXCIE0)))
    {
        UDR0 = data;
        USART_RX_vect();
    }
}

static void send_with_echo(void)
{
    for (unsigned int i = 0; i < sizeof(frame); i++)
    {
        TEST_ASSERT_TRUE(UCSR0B & (1 << UDRIE0));
        TEST_ASSERT_EQUAL_HEX8(frame[i], UDR0);
        receive_byte(UDR0);
        TEST_ASSERT_EQUAL(0, rx_msg->len);
        USART_UDRE_vect();
    }
    TEST_ASSERT_TRUE(UCSR0B & (1 << TXCIE0));
    receive_byte(UDR0);
    TEST_ASSERT_EQUAL(0, rx_msg->len);
    USART_TX_vect();
    TEST_ASSERT_FALSE(PORTD & (1 << PD2));
}

#ifdef TEST_MASTER
TEST(AVR_echo_test, GivenEchoWithoutSlaveThenMasterReportsTimeout)
{
    modbus_master_write_single_reg(0, 1, 42);
    update_modbus_master_manager();
    send_with_echo();
    update_modbus_master_manager();
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
}
#endif

TEST(AVR_echo_test, GivenEchoDuringTxThenFirstByteAfterTxIsReceived)
{
#ifdef TEST_MASTER
    modbus_master_write_single_reg(0, 1, 42);
    update_modbus_master_manager();
#else
    for (unsigned int i = 0; i < sizeof(frame); i++)
    {
        receive_byte(frame[i]);
    }
    TIMER1_COMPA_vect();
    check_modbus_request();
    TIMER1_COMPA_vect();
    check_modbus_request();
    TEST_ASSERT_EQUAL(42, hreg);
#endif
    send_with_echo();
    receive_byte(frame[0]);
#ifdef TEST_MASTER
    update_modbus_master_manager();
#else
    check_modbus_request();
#endif
    TEST_ASSERT_EQUAL(1, rx_msg->len);
    for (unsigned int i = 1; i < sizeof(frame); i++)
    {
        receive_byte(frame[i]);
    }
    TIMER1_COMPA_vect();
    TIMER1_COMPA_vect();
#ifdef TEST_MASTER
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_NULL(rx_msg);
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
#else
    check_modbus_request();
    check_modbus_request();
    send_with_echo();
    check_modbus_request();
    TEST_ASSERT_FALSE(UCSR0B & (1 << UDRIE0));
#endif
}

TEST_GROUP_RUNNER(AVR_echo_test)
{
#ifdef TEST_MASTER
    RUN_TEST_CASE(AVR_echo_test, GivenEchoWithoutSlaveThenMasterReportsTimeout);
#endif
    RUN_TEST_CASE(AVR_echo_test, GivenEchoDuringTxThenFirstByteAfterTxIsReceived);
}

static void run_all_tests(void)
{
    RUN_TEST_GROUP(AVR_echo_test);
}

int main(int argc, const char **argv)
{
    return UnityMain(argc, argv, run_all_tests);
}
