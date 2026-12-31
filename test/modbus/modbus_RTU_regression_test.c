#include "unity/fixture/unity_fixture.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_RTU.h"
#include "mock_master_driver_interface.h"
#include "mock_slave_driver_interface.h"

TEST_GROUP(Modbus_RTU_regression_test);

extern modbus_req_resp_t *rx_msg;
extern modbus_buf_t mock_slave_tx_buffer[];
extern bool mock_master_sync_tx;
extern bool mock_slave_sync_tx;
extern modbus_reg_t mock_master_holding_reg[];
extern modbus_master_error_report_t modbus_master_error_rep;
extern modbus_read_data_t exception_data;

static modbus_reg_t hreg;
static modbus_coil_disin_t coil;
static const modbus_buf_t read_resp[] = {1, 3, 2, 0, 42};

static void prepare_msg(modbus_req_resp_t *msg, const modbus_buf_t *data, modbus_buf_size_t len);
static void send_req(void);
static void receive_resp(const modbus_buf_t *data, modbus_buf_size_t len, bool crc_error, bool frame_error);
static void receive_req(const modbus_buf_t *data, modbus_buf_size_t len);
static void check_invalid_resp(const modbus_buf_t *data, modbus_buf_size_t len);

TEST_SETUP(Modbus_RTU_regression_test)
{
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 9600, NONE));
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_slave_init(RTU, 9600, NONE, 1));
    hreg = 1234;
    coil = false;
    register_app_data_to_modbus_slave_hreg_table(0, &hreg);
    register_app_data_to_modbus_slave_coils_table(0, &coil);
    mock_master_holding_reg[7] = 0;
    modbus_master_error_rep = (modbus_master_error_report_t){0};
    exception_data = (modbus_read_data_t){0};
    slave_USART_Tx_status = USART_IDLE;
}

TEST_TEAR_DOWN(Modbus_RTU_regression_test)
{
    mock_master_sync_tx = false;
    mock_slave_sync_tx = false;
    register_app_data_to_modbus_slave_hreg_table(0, NULL);
    register_app_data_to_modbus_slave_coils_table(0, NULL);
}

static bool master_tx_error;
static bool slave_tx_error;
static unsigned int sent_events;
extern bool master_subscribed_at_init;
extern bool slave_subscribed_at_init;

bool master_subscribe_before_init(void)
{
    return true;
}

bool slave_subscribe_before_init(void)
{
    return true;
}

bool master_modbus_tx_failed(void)
{
    return master_tx_error;
}

bool slave_modbus_tx_failed(void)
{
    return slave_tx_error;
}

static void response_sent(void)
{
    sent_events++;
}

TEST(Modbus_RTU_regression_test, GivenDefaultPortThenBaudDependsOnlyOnNonzeroRate)
{
    TEST_ASSERT_FALSE(master_baud_rate_is_correct(0));
    TEST_ASSERT_FALSE(master_bind_rx_buffer(NULL, 1));
    TEST_ASSERT_FALSE(master_modbus_tx_blocked());
    TEST_ASSERT_FALSE(master_modbus_tx_deferred());
    TEST_ASSERT_FALSE(slave_baud_rate_is_correct(0));
    TEST_ASSERT_TRUE(master_baud_rate_is_correct(230400));
    TEST_ASSERT_TRUE(slave_baud_rate_is_correct(230400));
}

TEST(Modbus_RTU_regression_test, GivenUnarmedCallbacksWhenDriversInitThenAllSubscriptionsAreReady)
{
    mock_master_msg_tx_done_cb = NULL;
    mock_master_1_5_char_break_cb = NULL;
    mock_master_3_5_char_break_cb = NULL;
    mock_master_frame_error_cb = NULL;
    mock_msg_tx_done_cb = NULL;
    mock_1_5_char_break_cb = NULL;
    mock_3_5_char_break_cb = NULL;
    mock_frame_error_cb = NULL;
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 9600, EVEN));
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_slave_init(RTU, 9600, EVEN, 1));
    TEST_ASSERT_TRUE(master_subscribed_at_init);
    TEST_ASSERT_TRUE(slave_subscribed_at_init);
}

TEST(Modbus_RTU_regression_test, GivenMasterTxFailureWhenRetriesExhaustedThenNextRequestSucceeds)
{
    modbus_master_read_holding_reg(7, 1, 1);
    master_tx_error = true;
    for (int i = 0; i <= MODBUS_MASTER_REQ_REPEAT_ON_ANY_ERROR; i++)
    {
        update_modbus_master_manager();
        update_modbus_master_manager();
    }
    master_tx_error = false;
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_FRAME_ERR, modbus_master_error_rep.resp_read_error);
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    receive_resp(read_resp, sizeof(read_resp), false, false);
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
}

TEST(Modbus_RTU_regression_test, GivenSlaveTxFailureThenOnlyNextSuccessfulResponseRaisesEvent)
{
    const modbus_buf_t req[] = {1, 3, 0, 0, 0, 1};
    sent_events = 0;
    register_slave_resp_send_event_cb(response_sent);
    slave_tx_error = true;
    receive_req(req, sizeof(req));
    slave_tx_error = false;
    TEST_ASSERT_EQUAL(0, sent_events);
    mock_slave_sync_tx = true;
    receive_req(req, sizeof(req));
    register_slave_resp_send_event_cb(NULL);
    TEST_ASSERT_EQUAL(1, sent_events);
}

TEST(Modbus_RTU_regression_test, GivenShortOrLongWriteWhenCRCIsCorrectThenSlaveDoesNotWriteOrRespond)
{
    const modbus_buf_t write_reg[] = {1, 6, 0, 0, 0, 42, 0};
    const modbus_buf_t write_coil[] = {1, 5, 0, 0, 255, 0, 0};
    const modbus_buf_t write_regs[] = {1, 16, 0, 0, 0, 1, 2, 0, 42, 0};
    const modbus_buf_t write_coils[] = {1, 15, 0, 0, 0, 1, 1, 1, 0};
    receive_req(write_reg, 4);
    TEST_ASSERT_EQUAL(1234, hreg);
    receive_req(write_reg, sizeof(write_reg));
    receive_req(write_coil, 4);
    receive_req(write_coil, sizeof(write_coil));
    receive_req(write_regs, 6);
    receive_req(write_regs, 8);
    receive_req(write_regs, sizeof(write_regs));
    receive_req(write_coils, 7);
    receive_req(write_coils, sizeof(write_coils));
    TEST_ASSERT_EQUAL(1234, hreg);
    TEST_ASSERT_FALSE(coil);
    TEST_ASSERT_EQUAL(USART_IDLE, slave_USART_Tx_status);
}

TEST(Modbus_RTU_regression_test, GivenSynchronousSlaveWhenMultipleWritesReceivedThenBothWritesSucceed)
{
    const modbus_buf_t write_regs[] = {1, 16, 0, 0, 0, 1, 2, 0, 42};
    const modbus_buf_t write_coils[] = {1, 15, 0, 0, 0, 1, 1, 1};
    mock_slave_sync_tx = true;
    receive_req(write_regs, sizeof(write_regs));
    receive_req(write_coils, sizeof(write_coils));
    TEST_ASSERT_EQUAL(42, hreg);
    TEST_ASSERT_TRUE(coil);
}

TEST(Modbus_RTU_regression_test, GivenInvalidReinitWhenTransferContinuesThenBothDriversRemainActive)
{
    const modbus_buf_t write_reg[] = {1, 6, 0, 0, 0, 42};
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    TEST_ASSERT_EQUAL(MODBUS_INIT_INVALID_ARG_ERR, modbus_master_init(RTU, 0, NONE));
    TEST_ASSERT_NOT_NULL(mock_master_rx_msg_ptr->data);
    receive_resp(read_resp, sizeof(read_resp), false, false);
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
    TEST_ASSERT_EQUAL(MODBUS_INIT_INVALID_ARG_ERR, modbus_slave_init(RTU, 9600, NONE, 248));
    receive_req(write_reg, sizeof(write_reg));
    TEST_ASSERT_EQUAL(42, hreg);
}

TEST(Modbus_RTU_regression_test, GivenInvalidReadResponseThenNoDataIsPublished)
{
    const modbus_buf_t wrong_func[] = {1, 4, 2, 0, 42};
    const modbus_buf_t wrong_cnt[] = {1, 3, 4, 0, 42};
    const modbus_buf_t short_resp[] = {1, 3, 2, 42};
    const modbus_buf_t long_resp[] = {1, 3, 2, 0, 42, 0};
    const modbus_buf_t wrong_exception[] = {1, 0x84, 2};
    const modbus_buf_t long_exception[] = {1, 0x83, 2, 0};
    check_invalid_resp(wrong_func, sizeof(wrong_func));
    check_invalid_resp(wrong_cnt, sizeof(wrong_cnt));
    check_invalid_resp(short_resp, sizeof(short_resp));
    check_invalid_resp(long_resp, sizeof(long_resp));
    check_invalid_resp(wrong_exception, sizeof(wrong_exception));
    check_invalid_resp(long_exception, sizeof(long_exception));
    TEST_ASSERT_EQUAL(0, exception_data.fun_code);
}

TEST(Modbus_RTU_regression_test, GivenCorrectExceptionWhenMasterReceivesResponseThenExceptionIsReported)
{
    const modbus_buf_t resp[] = {1, 0x83, 2};
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    receive_resp(resp, sizeof(resp), false, false);
    TEST_ASSERT_EQUAL(MODBUS_READ_HOLDING_REGISTERS_FUNC_CODE, exception_data.fun_code);
    TEST_ASSERT_EQUAL(MODBUS_ILLEGAL_DATA_ADDRESS_ERROR, exception_data.exception_code);
}

TEST(Modbus_RTU_regression_test, GivenShortWriteEchoWhenRepeatedWithCorrectEchoThenNextReadSucceeds)
{
    const modbus_buf_t resp[] = {1, 6, 0, 7, 0x12, 0x34};
    modbus_master_write_single_reg(7, 1, 0x1234);
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    receive_resp(resp, sizeof(resp) - 1, false, false);
    send_req();
    TEST_ASSERT_EQUAL(6, mock_master_tx_buf_ptr[1]);
    receive_resp(resp, sizeof(resp), false, false);
    send_req();
    receive_resp(read_resp, sizeof(read_resp), false, false);
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
}

TEST(Modbus_RTU_regression_test, GivenIncorrectWriteEchoThenMasterReportsRequestAddressAndQuantity)
{
    modbus_buf_t resp[] = {1, 6, 0, 8, 0x12, 0x34};
    modbus_master_write_single_reg(7, 1, 0x1234);
    send_req();
    receive_resp(resp, sizeof(resp), false, false);
    resp[3] = 7;
    resp[5] = 0;
    send_req();
    receive_resp(resp, sizeof(resp), false, false);
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_FRAME_ERR, modbus_master_error_rep.resp_read_error);
    TEST_ASSERT_EQUAL(7, modbus_master_error_rep.data_adr);
    TEST_ASSERT_EQUAL(1, modbus_master_error_rep.data_qty);
}

TEST(Modbus_RTU_regression_test, GivenExhaustedRetriesWhenNextResponseIsValidThenNoExtraRetryIsNeeded)
{
    for (int i = 0; i < 2; i++)
    {
        mock_master_holding_reg[7] = 0;
        modbus_master_read_holding_reg(9, 2, 1);
        modbus_master_read_holding_reg(7, 1, 1);
        for (int j = 0; j <= MODBUS_MASTER_REQ_REPEAT_ON_ANY_ERROR; j++)
        {
            send_req();
            receive_resp(read_resp, sizeof(read_resp), true, i == 1);
        }
        TEST_ASSERT_EQUAL(i ? MODBUS_MASTER_RESP_FRAME_ERR : MODBUS_MASTER_RESP_RTU_CRC_ERR, modbus_master_error_rep.resp_read_error);
        TEST_ASSERT_EQUAL(9, modbus_master_error_rep.data_adr);
        TEST_ASSERT_EQUAL(2, modbus_master_error_rep.data_qty);
        send_req();
        receive_resp(read_resp, sizeof(read_resp), false, false);
        TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
    }
}

TEST(Modbus_RTU_regression_test, GivenSynchronousMasterWhenResponseTakesMoreThan20msThenReadSucceeds)
{
    mock_master_sync_tx = true;
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    for (int i = 0; i < 35; i++)
    {
        update_modbus_master_timout_timer();
        update_modbus_master_manager();
    }
    receive_resp(read_resp, sizeof(read_resp), false, false);
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
}

TEST(Modbus_RTU_regression_test, GivenSingleWritesWhenTimeoutOccursThenReportedQuantityIsOne)
{
    modbus_master_write_single_reg(7, 1, 0x1234);
    modbus_master_write_single_coil(8, 1, true);
    for (int i = 0; i < 2; i++)
    {
        send_req();
        for (int j = 0; j < MODBUS_MASTER_RESP_TIME_OUT_MS; j++)
        {
            update_modbus_master_timout_timer();
        }
        update_modbus_master_manager();
        TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
        TEST_ASSERT_EQUAL(7 + i, modbus_master_error_rep.data_adr);
        TEST_ASSERT_EQUAL(1, modbus_master_error_rep.data_qty);
    }
}

TEST(Modbus_RTU_regression_test, GivenInvalidRequestsThenAllQueueItemsRemainAvailable)
{
    for (int i = 0; i < MODBUS_MASTER_MAX_MSG_QUEUE_ITEMS; i++)
    {
        TEST_ASSERT_EQUAL(MODBUS_MASTER_LIB_PDU_REQ_ERROR, modbus_master_read_holding_reg(0, 126, 1));
    }
    TEST_ASSERT_EQUAL(MODBUS_MASTER_LIB_PDU_REQ_ERROR, modbus_master_write_multiple_reg(0, 1, 1, NULL));
    TEST_ASSERT_EQUAL(MODBUS_MASTER_LIB_PDU_REQ_ERROR, modbus_master_write_multiple_coils(0, 1, 1, NULL));
    for (int i = 0; i < MODBUS_MASTER_MAX_MSG_QUEUE_ITEMS; i++)
    {
        TEST_ASSERT_EQUAL(MODBUS_MASTER_REQUEST_SENDED_TO_QUEUE, modbus_master_read_holding_reg(0, 125, 1));
    }
}

TEST(Modbus_RTU_regression_test, GivenFullBufferWhenExtraByteReceivedThenLengthAndDataArePreserved)
{
    modbus_buf_t data[MODBUS_RTU_BUFFER_SIZE] = {0};
    modbus_req_resp_t msg = {.data = data, .len = 0};
    TEST_ASSERT_FALSE(modbus_RTU_store_byte(NULL, 1));
    for (int i = 0; i < UINT8_MAX; i++)
    {
        TEST_ASSERT_TRUE(modbus_RTU_store_byte(&msg, i));
    }
    TEST_ASSERT_FALSE(modbus_RTU_store_byte(&msg, 1));
    TEST_ASSERT_EQUAL(UINT8_MAX, msg.len);
    TEST_ASSERT_EQUAL(0, data[0]);
    TEST_ASSERT_EQUAL(254, data[254]);
    TEST_ASSERT_EQUAL(0, data[255]);
    TEST_ASSERT_EQUAL(RET_ERROR, modbus_RTU_send(data, NULL, 1));
    TEST_ASSERT_EQUAL(RET_ERROR, modbus_RTU_recv(data, 3, 1));
}

TEST(Modbus_RTU_regression_test, GivenMaximumReadWhenSlaveRespondsThenAll255BytesAreValid)
{
    const modbus_buf_t req[] = {1, 3, 0, 0, 0, 125};
    static modbus_reg_t registers[MODBUS_MAX_READ_REG_QTY];
    for (modbus_adr_t i = 0; i < MODBUS_MAX_READ_REG_QTY; i++)
    {
        registers[i] = 0xFF00U + i;
        register_app_data_to_modbus_slave_hreg_table(i, &registers[i]);
    }
    receive_req(req, sizeof(req));
    TEST_ASSERT_EQUAL(USART_SENDING_DATA, slave_USART_Tx_status);
    TEST_ASSERT_EQUAL(RET_OK, modbus_RTU_recv(mock_slave_tx_buffer, 255, 1));
    TEST_ASSERT_EQUAL(250, mock_slave_tx_buffer[2]);
    TEST_ASSERT_EQUAL(0xFF, mock_slave_tx_buffer[251]);
    TEST_ASSERT_EQUAL(124, mock_slave_tx_buffer[252]);
    for (modbus_adr_t i = 0; i < MODBUS_MAX_READ_REG_QTY; i++)
    {
        register_app_data_to_modbus_slave_hreg_table(i, NULL);
    }
}

TEST(Modbus_RTU_regression_test, GivenMaximumWriteWhenSlaveReceives255BytesThenLastRegisterIsWritten)
{
    modbus_buf_t req[253] = {1, 16, 0, 0, 0, 123, 246};
    for (modbus_adr_t i = 0; i < MODBUS_MAX_WRITE_REG_QTY; i++)
    {
        register_app_data_to_modbus_slave_hreg_table(i, &hreg);
    }
    req[251] = 0x12;
    req[252] = 0x34;
    receive_req(req, sizeof(req));
    TEST_ASSERT_EQUAL(0x1234, hreg);
    TEST_ASSERT_EQUAL(RET_OK, modbus_RTU_recv(mock_slave_tx_buffer, 8, 1));
    for (modbus_adr_t i = 0; i < MODBUS_MAX_WRITE_REG_QTY; i++)
    {
        register_app_data_to_modbus_slave_hreg_table(i, NULL);
    }
}

TEST(Modbus_RTU_regression_test, GivenOutOfRangeAddressWhenReadingTwoRegistersThenSlaveReportsAddressError)
{
    const modbus_buf_t req[] = {1, 3, 255, 255, 0, 2};
    receive_req(req, sizeof(req));
    TEST_ASSERT_EQUAL(0x83, mock_slave_tx_buffer[1]);
    TEST_ASSERT_EQUAL(MODBUS_ILLEGAL_DATA_ADDRESS_ERROR, mock_slave_tx_buffer[2]);
}

TEST(Modbus_RTU_regression_test, GivenForeignResponseWhenValidResponseFollowsThenMasterWaitsForNewFrameEnd)
{
    const modbus_buf_t other_resp[] = {2, 3, 2, 0, 1};
    modbus_master_read_holding_reg(7, 1, 1);
    send_req();
    receive_resp(other_resp, sizeof(other_resp), false, false);
    prepare_msg(mock_master_rx_msg_ptr, read_resp, sizeof(read_resp));
    mock_USART_T_1_5_timeout_EVENT();
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[7]);
    mock_USART_T_3_5_timeout_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(42, mock_master_holding_reg[7]);
}

TEST(Modbus_RTU_regression_test, GivenByteAfterFirstGapWhenNextRequestIsValidThenSlaveRecovers)
{
    const modbus_buf_t write_reg[] = {1, 6, 0, 0, 0, 42};
    prepare_msg(rx_msg, write_reg, sizeof(write_reg));
    mock_1_5_char_break_cb();
    check_modbus_request();
    TEST_ASSERT_TRUE(modbus_RTU_store_byte(rx_msg, 0));
    mock_frame_error_cb();
    mock_1_5_char_break_cb();
    mock_3_5_char_break_cb();
    check_modbus_request();
    check_modbus_request();
    TEST_ASSERT_EQUAL(1234, hreg);
    TEST_ASSERT_EQUAL(USART_IDLE, slave_USART_Tx_status);
    receive_req(write_reg, sizeof(write_reg));
    TEST_ASSERT_EQUAL(42, hreg);
}

TEST(Modbus_RTU_regression_test, GivenUnsupportedFunctionThenSlaveReportsIllegalFunction)
{
    const modbus_buf_t req[] = {1, 0x45};
    receive_req(req, sizeof(req));
    TEST_ASSERT_EQUAL(0xC5, mock_slave_tx_buffer[1]);
    TEST_ASSERT_EQUAL(MODBUS_ILLEGAL_FUNCTION_ERROR, mock_slave_tx_buffer[2]);
}

static void prepare_msg(modbus_req_resp_t *msg, const modbus_buf_t *data, modbus_buf_size_t len)
{
    for (modbus_buf_size_t i = 0; i < len; i++)
    {
        msg->data[i] = data[i];
    }
    msg->len = len;
    TEST_ASSERT_EQUAL(RET_OK, modbus_RTU_send(msg->data, &msg->len, data[0]));
}

static void send_req(void)
{
    update_modbus_master_manager();
    if (!mock_master_sync_tx)
    {
        mock_USART_req_msg_sended_EVENT();
    }
    update_modbus_master_manager();
}

static void receive_resp(const modbus_buf_t *data, modbus_buf_size_t len, bool crc_error, bool frame_error)
{
    prepare_msg(mock_master_rx_msg_ptr, data, len);
    if (crc_error)
    {
        mock_master_rx_msg_ptr->data[len] ^= 1;
    }
    if (frame_error)
    {
        mock_USART_frame_error_EVENT();
    }
    mock_USART_T_1_5_timeout_EVENT();
    update_modbus_master_manager();
    mock_USART_T_3_5_timeout_EVENT();
    update_modbus_master_manager();
}

static void receive_req(const modbus_buf_t *data, modbus_buf_size_t len)
{
    prepare_msg(rx_msg, data, len);
    mock_1_5_char_break_cb();
    check_modbus_request();
    mock_3_5_char_break_cb();
    check_modbus_request();
    check_modbus_request();
}

static void check_invalid_resp(const modbus_buf_t *data, modbus_buf_size_t len)
{
    modbus_master_error_rep = (modbus_master_error_report_t){0};
    modbus_master_read_holding_reg(7, 1, 1);
    for (int i = 0; i <= MODBUS_MASTER_REQ_REPEAT_ON_ANY_ERROR; i++)
    {
        send_req();
        receive_resp(data, len, false, false);
    }
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[7]);
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_FRAME_ERR, modbus_master_error_rep.resp_read_error);
}
