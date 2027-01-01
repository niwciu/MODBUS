#include "unity/fixture/unity_fixture.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_config.h"
#include "modbus_crc.h"
#include "modbus_driver_interface.c"

volatile uint8_t UCSR0A, UCSR0B, UCSR0C, UBRR0H, UBRR0L, UDR0;
volatile uint8_t DDRD, PORTD, TCCR1A, TCCR1B, TIMSK1, TIFR1;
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
extern modbus_reg_t mock_master_holding_reg[];
static bool stale_byte;

void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *function, void *caller)
{
    (void)caller;
    if (stale_byte && (function == (void *)master_usart_send))
    {
        stale_byte = false;
        receive_byte(0x5A);
        TEST_ASSERT_FALSE(UCSR0B & (1 << RXCIE0));
    }
}

void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *function, void *caller)
{
    (void)function;
    (void)caller;
}

static void start_write(void)
{
    modbus_master_write_single_reg(0, 1, 42);
    update_modbus_master_manager();
    send_with_echo();
    update_modbus_master_manager();
}

static void receive_response(uint8_t address, uint8_t error)
{
    modbus_buf_t response[] = {address, 6, 0, 0, 0, 42, 0, 0};
    uint16_t crc = calculate_CRC(response, 6);
    response[6] = (modbus_buf_t)crc;
    response[7] = (modbus_buf_t)(crc >> 8);
    receive_byte(response[0]);
    UCSR0A = error;
    for (unsigned int i = 1; i < sizeof(response); i++)
    {
        receive_byte(response[i]);
        UCSR0A = 0;
    }
    TIMER1_COMPA_vect();
    TIMER1_COMPA_vect();
}

static void check_write_complete(void)
{
    update_modbus_master_manager();
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_NULL(rx_msg);
    TEST_ASSERT_FALSE(UCSR0B & (1 << UDRIE0));
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
}

TEST(AVR_echo_test, GivenPendingByteBeforeTxThenMasterReadsOnlyResponse)
{
    const modbus_buf_t response[] = {1, 3, 2, 0, 42, 57, 155};
    stale_byte = true;
    modbus_master_read_holding_reg(0, 1, 1);
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(stale_byte);
    for (unsigned int i = 0; i < sizeof(frame); i++)
    {
        USART_UDRE_vect();
    }
    USART_TX_vect();
    TEST_ASSERT_EQUAL(0, rx_msg->len);
    for (unsigned int i = 0; i < sizeof(response); i++)
    {
        receive_byte(response[i]);
    }
    TEST_ASSERT_EQUAL(7, rx_msg->len);
    update_modbus_master_manager();
    TIMER1_COMPA_vect();
    TIMER1_COMPA_vect();
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[0]);
}

TEST(AVR_echo_test, GivenActivityAfterFrameEndThenMasterDoesNotRepeatWrite)
{
    const uint8_t errors[] = {0, 1 << FE0, 1 << DOR0, 1 << UPE0};
    for (unsigned int i = 0; i < sizeof(errors); i++)
    {
        start_write();
        for (unsigned int j = 0; j < sizeof(frame); j++)
        {
            receive_byte(frame[j]);
        }
        TIMER1_COMPA_vect();
        update_modbus_master_manager();
        TIMER1_COMPA_vect();
        UCSR0A = errors[i];
        receive_byte(0x55);
        UCSR0A = 0;
        TEST_ASSERT_FALSE(UCSR0B & (1 << RXCIE0));
        check_write_complete();
    }
}

TEST(AVR_echo_test, GivenForeignFrameThenMasterKeepsOriginalDeadline)
{
    start_write();
    receive_response(2, 1 << FE0);
    TEST_ASSERT_NOT_NULL(rx_msg);
    TEST_ASSERT_EQUAL(0, rx_msg->len);
    receive_response(1, 0);
    check_write_complete();
    start_write();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    receive_response(1, 0);
    update_modbus_master_timout_timer();
    check_write_complete();
    start_write();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    receive_response(2, 0);
    TEST_ASSERT_NOT_NULL(rx_msg);
    TEST_ASSERT_EQUAL(0, rx_msg->len);
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
}

TEST(AVR_echo_test, GivenErrorInResponseThenMasterRetriesOnce)
{
    start_write();
    receive_response(1, 1 << UPE0);
    update_modbus_master_manager();
    update_modbus_master_manager();
    update_modbus_master_manager();
    send_with_echo();
    update_modbus_master_manager();
    receive_response(1, 0);
    check_write_complete();
}

TEST(AVR_echo_test, GivenPendingByteAtFrameEndThenWaitForBothIntervalsBeforeRetry)
{
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 1000, NONE));
    TEST_ASSERT_TRUE((uint32_t)ticks_1_5T + ticks_2T > UINT16_MAX);
    start_write();
    for (unsigned int i = 0; i < sizeof(frame); i++)
    {
        receive_byte(frame[i]);
    }
    TIMER1_COMPA_vect();
    update_modbus_master_manager();
    UCSR0A = (1 << RXC0);
    TIMER1_COMPA_vect();
    TEST_ASSERT_TRUE(UCSR0B & (1 << RXCIE0));
    UCSR0A = 0;
    receive_byte(0x55);
    TEST_ASSERT_EQUAL(ticks_1_5T, OCR1A);
    TIMER1_COMPA_vect();
    TEST_ASSERT_EQUAL(ticks_2T, OCR1A);
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(UCSR0B & (1 << UDRIE0));
    TIMER1_COMPA_vect();
    update_modbus_master_manager();
    update_modbus_master_manager();
    send_with_echo();
    update_modbus_master_manager();
    receive_response(1, 0);
    check_write_complete();
}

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
    RUN_TEST_CASE(AVR_echo_test, GivenPendingByteBeforeTxThenMasterReadsOnlyResponse);
    RUN_TEST_CASE(AVR_echo_test, GivenActivityAfterFrameEndThenMasterDoesNotRepeatWrite);
    RUN_TEST_CASE(AVR_echo_test, GivenForeignFrameThenMasterKeepsOriginalDeadline);
    RUN_TEST_CASE(AVR_echo_test, GivenErrorInResponseThenMasterRetriesOnce);
    RUN_TEST_CASE(AVR_echo_test, GivenPendingByteAtFrameEndThenWaitForBothIntervalsBeforeRetry);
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
