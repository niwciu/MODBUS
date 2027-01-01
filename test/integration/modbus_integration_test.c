#include "unity/fixture/unity_fixture.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_RTU.h"
#include "modbus_crc.h"
#include "frame_event.h"

TEST_GROUP(Modbus_integration_test);

extern modbus_reg_t mock_master_holding_reg[];
extern modbus_read_data_t exception_data;
extern modbus_master_error_report_t modbus_master_error_rep;
static modbus_reg_t hreg;
static modbus_buf_t req[8];
static modbus_buf_t resp[7];
static unsigned int sent_events;
static unsigned int read_events;
extern void (*mock_hreg_callback)(void);

bool master_tx_active(void);
bool slave_tx_active(void);
void master_timer_EVENT(void);
void master_interrupt_gap(unsigned int event);
void slave_interrupt_gap(unsigned int event);
void master_pending_byte(void);
void master_late_events(void);
unsigned int master_old_timer_EVENT(void);
void master_set_error_before_tx(unsigned int index);
void master_receive_error(unsigned int index, modbus_buf_t data);
void master_pending_timer(void);
void master_check_frame_timer(void);
void master_busy_EVENT(void);
void master_receive_byte(modbus_buf_t data);
void master_check_gap(void);
void master_set_rxne(void);
void master_set_claim_event(void (*event)(void));
void master_set_tx_event(void (*event)(void), bool before_enable);
void master_set_busy(bool busy);
void slave_receive_byte(modbus_buf_t data);
void slave_timer_EVENT(void);
void master_receive_frame(const modbus_buf_t *data, unsigned int len);
void slave_receive_frame(const modbus_buf_t *data, unsigned int len);
void master_send_frame(modbus_buf_t *data, unsigned int len);
void slave_send_frame(modbus_buf_t *data, unsigned int len);
void master_dma_error_EVENT(unsigned int sent);
void slave_dma_error_EVENT(unsigned int sent);
void master_drain_tx(bool tc);
void slave_drain_tx(bool tc);

static void response_sent(void)
{
    sent_events++;
}

TEST_SETUP(Modbus_integration_test)
{
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 9600, EVEN));
    TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_slave_init(RTU, 9600, NONE, 1));
    hreg = 1234;
    register_app_data_to_modbus_slave_hreg_table(0, &hreg);
    register_slave_resp_send_event_cb(response_sent);
    sent_events = 0;
    read_events = 0;
    mock_master_holding_reg[0] = 0;
    exception_data = (modbus_read_data_t){0};
    modbus_master_error_rep = (modbus_master_error_report_t){0};
}

TEST_TEAR_DOWN(Modbus_integration_test)
{
    register_app_data_to_modbus_slave_hreg_table(0, NULL);
    register_slave_req_recived_event_cb(NULL);
    register_slave_resp_send_event_cb(NULL);
#ifdef TEST_FRAME_EVENTS
    before_frame_flag_read = NULL;
    after_frame_flag_read = NULL;
#endif
    mock_hreg_callback = NULL;
}

static void send_req(void)
{
    master_send_frame(req, sizeof(req));
    update_modbus_master_manager();
    slave_receive_frame(req, sizeof(req));
    check_modbus_request();
    TEST_ASSERT_FALSE(slave_tx_active());
    slave_timer_EVENT();
    check_modbus_request();
    TEST_ASSERT_TRUE(slave_tx_active());
}

static void receive_resp(unsigned int len, bool crc_error)
{
    slave_send_frame(resp, len);
    check_modbus_request();
    if (crc_error)
    {
        resp[len - 1] ^= 1;
    }
    master_receive_frame(resp, len);
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
    master_timer_EVENT();
    update_modbus_master_manager();
}

static void start_read(void)
{
    modbus_master_read_holding_reg(0, 1, 1);
    update_modbus_master_manager();
}

TEST(Modbus_integration_test, GivenInvalidBaudWhenBothPortsAreIdleThenPreviousSettingsStillWork)
{
    const baud_t invalid[] = {0, 1, 600, 3900000, UINT32_MAX};
    for (unsigned int i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++)
    {
        TEST_ASSERT_EQUAL(MODBUS_INIT_INVALID_ARG_ERR, modbus_master_init(RTU, invalid[i], NONE));
        TEST_ASSERT_EQUAL(MODBUS_INIT_INVALID_ARG_ERR, modbus_slave_init(RTU, invalid[i], EVEN, 2));
    }
    start_read();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenBadCRCWhenMasterRetriesThenOnlyValidDataIsPublished)
{
    start_read();
    send_req();
    receive_resp(7, true);
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
    TEST_ASSERT_EQUAL(2, sent_events);
}

static void receive_damaged_response(unsigned int index)
{
    slave_send_frame(resp, 7);
    check_modbus_request();
    master_receive_error(index, resp[0]);
    master_receive_frame(&resp[1], 6);
    update_modbus_master_manager();
    master_timer_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenStaleUsartErrorBeforeRetryThenValidResponseIsAccepted)
{
    for (unsigned int i = 0; i < 4; i++)
    {
        master_set_error_before_tx(i);
        start_read();
        send_req();
        if (i < 2)
        {
            receive_resp(7, true);
        }
        else
        {
            receive_damaged_response(i);
        }
        master_set_error_before_tx(i);
        update_modbus_master_manager();
        send_req();
        receive_resp(7, false);
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

TEST(Modbus_integration_test, GivenUsartErrorAfterTxCompleteThenResponseIsRejected)
{
    for (unsigned int i = 0; i < 4; i++)
    {
        modbus_master_error_rep = (modbus_master_error_report_t){0};
        start_read();
        send_req();
        receive_damaged_response(i);
        master_set_error_before_tx(i);
        update_modbus_master_manager();
        send_req();
        receive_damaged_response(i);
        TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_FRAME_ERR, modbus_master_error_rep.resp_read_error);
    }
}

static unsigned int old_frame_end_events;

static void old_frame_events(void)
{
    old_frame_end_events = master_old_timer_EVENT();
}

TEST(Modbus_integration_test, GivenOldFrameTimersBeforeRetryThenOnlyNewResponseEndsRequest)
{
    start_read();
    send_req();
    receive_resp(7, true);
    old_frame_end_events = 1;
    master_set_tx_event(old_frame_events, false);
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, old_frame_end_events);
    send_req();
    update_modbus_master_manager();
    slave_send_frame(resp, 7);
    check_modbus_request();
    master_receive_frame(resp, 7);
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
    master_timer_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenInvalidAddressWhenSlaveRespondsThenMasterReportsException)
{
    modbus_master_read_holding_reg(0xFFFF, 1, 1);
    update_modbus_master_manager();
    send_req();
    receive_resp(5, false);
    TEST_ASSERT_EQUAL(MODBUS_ILLEGAL_DATA_ADDRESS_ERROR, exception_data.exception_code);
}

static void check_next_request(void)
{
    slave_receive_byte(req[0]);
    check_modbus_request();
    slave_receive_frame(req + 1, sizeof(req) - 1);
    check_modbus_request();
    slave_timer_EVENT();
    check_modbus_request();
    TEST_ASSERT_TRUE(slave_tx_active());
    slave_send_frame(resp, sizeof(resp));
    check_modbus_request();
}

TEST(Modbus_integration_test, GivenNextByteBeforeManagerAfterTxThenSlaveResponds)
{
    start_read();
    send_req();
    slave_send_frame(resp, sizeof(resp));
    check_next_request();
    TEST_ASSERT_EQUAL(2, sent_events);
}

TEST(Modbus_integration_test, GivenManagerDelayedAfterTxThenDeadlineStillStartsAtTxComplete)
{
    start_read();
    master_send_frame(req, sizeof(req));
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS - 1; i++)
    {
        update_modbus_master_timout_timer();
    }
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    master_set_error_before_tx(0);
    start_read();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

static void prepare_response(void)
{
    start_read();
    send_req();
    slave_send_frame(resp, sizeof(resp));
    check_modbus_request();
}

static void receive_other_slave_frame(bool poll, bool damaged)
{
    modbus_buf_t other[] = {2, 3, 2, 0, 42, 0, 0};
    uint16_t crc = calculate_CRC(other, 5);
    other[5] = (modbus_buf_t)crc;
    other[6] = (modbus_buf_t)(crc >> 8);
    if (damaged)
    {
        master_receive_error(0, other[0]);
        master_receive_frame(&other[1], sizeof(other) - 1);
    }
    else
    {
        master_receive_frame(other, sizeof(other));
    }
    if (poll)
    {
        update_modbus_master_manager();
    }
    master_timer_EVENT();
}

#ifdef TEST_FRAME_EVENTS
static void finish_response(void)
{
    before_frame_flag_read = NULL;
    master_timer_EVENT();
}

static void finish_response_before_timeout(void)
{
    after_frame_flag_read = NULL;
    master_timer_EVENT();
    update_modbus_master_timout_timer();
}

TEST(Modbus_integration_test, GivenErrorPublishedDuringManagerCallThenMasterRetries)
{
    prepare_response();
    master_receive_frame(resp, sizeof(resp));
    update_modbus_master_manager();
    master_interrupt_gap(0);
    before_frame_flag_read = finish_response;
    update_modbus_master_manager();
    TEST_ASSERT_NULL(before_frame_flag_read);
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenFrameCompletedAfterFlagReadThenLaterTimeoutIsIgnored)
{
    prepare_response();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_receive_frame(resp, sizeof(resp));
    update_modbus_master_manager();
    after_frame_flag_read = finish_response_before_timeout;
    update_modbus_master_manager();
    TEST_ASSERT_NULL(after_frame_flag_read);
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
}

static void interrupt_request(void)
{
    before_frame_flag_read = NULL;
    slave_interrupt_gap(0);
    slave_timer_EVENT();
}

TEST(Modbus_integration_test, GivenErrorPublishedDuringManagerCallThenSlaveDiscardsRequest)
{
    start_read();
    master_send_frame(req, sizeof(req));
    update_modbus_master_manager();
    slave_receive_frame(req, sizeof(req));
    check_modbus_request();
    before_frame_flag_read = interrupt_request;
    check_modbus_request();
    TEST_ASSERT_NULL(before_frame_flag_read);
    TEST_ASSERT_FALSE(slave_tx_active());
    slave_receive_frame(req, sizeof(req));
    check_modbus_request();
    slave_timer_EVENT();
    check_modbus_request();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

#endif

TEST(Modbus_integration_test, GivenActivityAtFrameEndThenMasterWaitsForSilenceAndRetries)
{
    for (unsigned int i = 0; i < 12; i++)
    {
        prepare_response();
        master_receive_frame(resp, sizeof(resp));
        update_modbus_master_manager();
        master_interrupt_gap(i);
        update_modbus_master_manager();
        TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
        TEST_ASSERT_FALSE(master_tx_active());
        master_timer_EVENT();
        update_modbus_master_manager();
        update_modbus_master_manager();
        send_req();
        receive_resp(7, false);
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

TEST(Modbus_integration_test, GivenActivityAtFrameEndThenSlaveRejectsRequestAndReceivesNextFrame)
{
    for (unsigned int i = 0; i < 12; i++)
    {
        start_read();
        master_send_frame(req, sizeof(req));
        update_modbus_master_manager();
        slave_receive_frame(req, sizeof(req));
        check_modbus_request();
        slave_interrupt_gap(i);
        check_modbus_request();
        TEST_ASSERT_FALSE(slave_tx_active());
        slave_timer_EVENT();
        check_modbus_request();
        TEST_ASSERT_FALSE(slave_tx_active());
        slave_receive_frame(req, sizeof(req));
        check_modbus_request();
        slave_timer_EVENT();
        check_modbus_request();
        receive_resp(7, false);
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

TEST(Modbus_integration_test, GivenBusyAtFrameEndThenNewSilenceDoesNotExtendDeadline)
{
    prepare_response();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_receive_frame(resp, sizeof(resp));
    update_modbus_master_manager();
    master_interrupt_gap(0);
    update_modbus_master_timout_timer();
    master_timer_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
    start_read();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenInterruptedForeignFrameThenMasterAcceptsAddressedResponse)
{
    prepare_response();
    modbus_buf_t other[] = {2, 3, 2};
    master_receive_frame(other, sizeof(other));
    master_interrupt_gap(1);
    master_receive_frame(NULL, 0);
    master_timer_EVENT();
    master_receive_frame(resp, sizeof(resp));
    master_timer_EVENT();
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenLateUsartErrorAfterFrameEndThenCompletedResponseIsPreserved)
{
    for (unsigned int i = 0; i < 4; i++)
    {
        prepare_response();
        master_receive_frame(resp, sizeof(resp));
        update_modbus_master_manager();
        master_timer_EVENT();
        master_receive_error(i, 0x55);
        update_modbus_master_manager();
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

TEST(Modbus_integration_test, GivenLateByteAfterDeadlineThenEarlierFrameEndWins)
{
    prepare_response();
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS - 4; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_receive_frame(resp, sizeof(resp));
    update_modbus_master_manager();
    update_modbus_master_timout_timer();
    update_modbus_master_timout_timer();
    master_timer_EVENT();
    update_modbus_master_timout_timer();
    update_modbus_master_timout_timer();
    master_late_events();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
}

TEST(Modbus_integration_test, GivenOtherSlaveBeforeResponseThenNoManagerPollIsRequired)
{
    for (int i = 0; i < 4; i++)
    {
        prepare_response();
        receive_other_slave_frame(i % 2 != 0, i >= 2);
        master_receive_frame(resp, sizeof(resp));
        master_timer_EVENT();
        master_late_events();
        update_modbus_master_manager();
        update_modbus_master_manager();
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

TEST(Modbus_integration_test, GivenOtherSlaveAtDeadlineThenTimeoutIsNotExtended)
{
    prepare_response();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    receive_other_slave_frame(false, false);
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
}

static void check_deadline(unsigned int ticks, bool poll)
{
    start_read();
    send_req();
    slave_send_frame(resp, sizeof(resp));
    check_modbus_request();
    for (unsigned int i = 0; i < ticks - 3; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_receive_frame(resp, sizeof(resp));
    update_modbus_master_manager();
    for (int i = 0; i < 3; i++)
    {
        update_modbus_master_timout_timer();
    }
    if (poll)
    {
        update_modbus_master_manager();
    }
    master_timer_EVENT();
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    if (ticks < MODBUS_MASTER_RESP_TIME_OUT_MS)
    {
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
    }
    else
    {
        TEST_ASSERT_EQUAL(0, mock_master_holding_reg[0]);
        TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    }
}

TEST(Modbus_integration_test, GivenFrameBeforeDeadlineWhenManagerRunsLateThenMasterAcceptsData)
{
    check_deadline(MODBUS_MASTER_RESP_TIME_OUT_MS - 1, true);
}

TEST(Modbus_integration_test, GivenFrameAtDeadlineWhenManagerRunsLateThenMasterReportsTimeout)
{
    check_deadline(MODBUS_MASTER_RESP_TIME_OUT_MS, false);
}

TEST(Modbus_integration_test, GivenFrameAtDeadlineWhenManagerRunsFirstThenMasterReportsTimeout)
{
    check_deadline(MODBUS_MASTER_RESP_TIME_OUT_MS, true);
}

TEST(Modbus_integration_test, GivenFrameAfterDeadlineThenMasterReportsTimeout)
{
    check_deadline(MODBUS_MASTER_RESP_TIME_OUT_MS + 1, false);
}

TEST(Modbus_integration_test, GivenPendingByteBeforeRequestThenOnlyTheResponseIsReceived)
{
    for (int i = 0; i < 2; i++)
    {
        master_pending_byte();
        start_read();
        send_req();
        slave_send_frame(resp, 7);
        check_modbus_request();
        master_receive_frame(resp, 7);
        update_modbus_master_manager();
        update_modbus_master_manager();
        master_timer_EVENT();
        update_modbus_master_manager();
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

static void request_received(void)
{
    read_events++;
    if (1 == read_events)
    {
        check_modbus_request();
    }
}

TEST(Modbus_integration_test, GivenRecursiveSlaveManagerThenEachRequestIsHandledOnce)
{
    register_slave_req_recived_event_cb(request_received);
    for (unsigned int i = 1; i <= 2; i++)
    {
        start_read();
        send_req();
        TEST_ASSERT_EQUAL(i, read_events);
        receive_resp(7, false);
        TEST_ASSERT_EQUAL(i, sent_events);
        TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
        mock_master_holding_reg[0] = 0;
    }
}

static void read_callback(void)
{
    read_events++;
    if (1 == read_events)
    {
        modbus_master_read_holding_reg(0, 1, 1);
        update_modbus_master_manager();
    }
}

TEST(Modbus_integration_test, GivenRecursiveManagerWhenCallbackQueuesReadThenEachResponseIsHandledOnce)
{
    mock_hreg_callback = read_callback;
    start_read();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(1, read_events);
    mock_master_holding_reg[0] = 0;
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(2, read_events);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

#ifdef MASTER_DMA
static void wait_for_retry(void)
{
    start_read();
    master_dma_error_EVENT(2);
    master_drain_tx(true);
    update_modbus_master_manager();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        if (0 == i % 5)
        {
            master_busy_EVENT();
        }
        update_modbus_master_timout_timer();
    }
}

TEST(Modbus_integration_test, GivenGapBeforeDeadlineWhenManagerRunsLateThenMasterRetries)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenDeadlineBeforeGapWhenManagerRunsLateThenMasterReportsTimeout)
{
    wait_for_retry();
    update_modbus_master_timout_timer();
    master_timer_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    TEST_ASSERT_FALSE(master_tx_active());
}

static void receive_byte(void)
{
    master_receive_byte(0x55);
}

static void receive_fragment(void)
{
    master_receive_frame(req, 2);
}

static void set_busy(void)
{
    master_set_busy(true);
}

TEST(Modbus_integration_test, GivenOldFrameTimerAtRecoveryThenOnlyNewGapAllowsRetry)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    receive_fragment();
    master_pending_timer();
    update_modbus_master_manager();
    master_check_gap();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_timer_EVENT();
    update_modbus_master_manager();
    send_req();
    slave_send_frame(resp, 7);
    check_modbus_request();
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS - 3; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_receive_frame(resp, 7);
    master_check_frame_timer();
    update_modbus_master_manager();
    update_modbus_master_timout_timer();
    update_modbus_master_timout_timer();
    master_timer_EVENT();
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

static void check_deferred_retry(void (*event)(void), bool before_enable)
{
    master_set_tx_event(event, before_enable);
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_check_gap();
    master_set_busy(false);
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_timer_EVENT();
}

TEST(Modbus_integration_test, GivenActivityAtSendThenRetryWaitsForSilenceAndAcceptsOnlyTheResponse)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    update_modbus_master_timout_timer();
    check_deferred_retry(receive_byte, false);
    check_deferred_retry(receive_fragment, false);
    check_deferred_retry(master_set_rxne, true);
    check_deferred_retry(master_set_rxne, false);
    check_deferred_retry(set_busy, false);
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
    mock_master_holding_reg[0] = 0;
    start_read();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenBusyAtSendThenDeferredRetryTimesOutAndNextRequestSucceeds)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    modbus_master_read_holding_reg(0, 1, 1);
    master_set_claim_event(set_busy);
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_check_gap();
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
    }
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    master_set_busy(false);
    master_timer_EVENT();
    TEST_ASSERT_FALSE(master_tx_active());
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenSecondDeferralBeforeDeadlineThenOriginalTimeoutIsPreserved)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    master_set_tx_event(receive_byte, false);
    update_modbus_master_manager();
    master_check_gap();
    for (int i = 1; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    master_timer_EVENT();
    master_set_claim_event(master_set_rxne);
    update_modbus_master_manager();
    master_check_gap();
    TEST_ASSERT_FALSE(master_tx_active());
    TEST_ASSERT_EQUAL(0, modbus_master_error_rep.resp_read_error);
    update_modbus_master_timout_timer();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    master_set_busy(false);
    master_timer_EVENT();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
}

static void check_rx_before_retry(bool receiver_timeout)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    update_modbus_master_timout_timer();
    for (int i = 0; i < 3; i++)
    {
        if (receiver_timeout)
        {
            master_receive_frame(req, 2);
        }
        else
        {
            master_receive_byte(0x55);
        }
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
        master_check_gap();
        master_set_rxne();
        master_timer_EVENT();
        master_set_busy(false);
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
        master_timer_EVENT();
    }
    master_set_rxne();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_check_gap();
    master_set_busy(false);
    master_timer_EVENT();
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenReceivedByteBeforeRetryThenWaitForFullSilence)
{
    check_rx_before_retry(false);
}

TEST(Modbus_integration_test, GivenReceiverTimeoutBeforeRetryThenWaitForFullSilence)
{
    check_rx_before_retry(true);
}

TEST(Modbus_integration_test, GivenBusyAgainBeforeRetryThenWaitForAnotherGapWithoutLosingRequest)
{
    wait_for_retry();
    master_timer_EVENT();
    update_modbus_master_manager();
    update_modbus_master_timout_timer();
    for (int i = 0; i < 3; i++)
    {
        master_set_busy(true);
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
        master_set_busy(false);
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
        master_timer_EVENT();
    }
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenBusyBusAfterTransferErrorThenReportTimeoutAndWaitForSilence)
{
    start_read();
    modbus_master_read_holding_reg(0, 1, 1);
    master_dma_error_EVENT(2);
    master_drain_tx(true);
    update_modbus_master_manager();
    for (int i = 0; i < 2 * MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        if (0 == i % 4)
        {
            master_busy_EVENT();
        }
        update_modbus_master_timout_timer();
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
    }
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    master_timer_EVENT();
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenNoByteSentWhenRetriesAreExhaustedThenNextRequestSucceeds)
{
    start_read();
    modbus_master_read_holding_reg(0, 1, 1);
    for (int i = 0; i <= MODBUS_MASTER_REQ_REPEAT_ON_ANY_ERROR; i++)
    {
        master_dma_error_EVENT(0);
        master_drain_tx(false);
        update_modbus_master_manager();
        update_modbus_master_manager();
        TEST_ASSERT_FALSE(master_tx_active());
        master_timer_EVENT();
        update_modbus_master_manager();
        update_modbus_master_manager();
    }
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_FRAME_ERR, modbus_master_error_rep.resp_read_error);
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}

TEST(Modbus_integration_test, GivenPartialRequestWhenDMAFailsThenRetryWaitsForSilence)
{
    start_read();
    master_dma_error_EVENT(2);
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_drain_tx(true);
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_FALSE(master_tx_active());
    master_timer_EVENT();
    update_modbus_master_manager();
    update_modbus_master_manager();
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}
#endif

#ifdef SLAVE_DMA
TEST(Modbus_integration_test, GivenNextByteBeforeManagerAfterTransferErrorThenSlaveResponds)
{
    start_read();
    send_req();
    slave_dma_error_EVENT(2);
    slave_drain_tx(true);
    slave_timer_EVENT();
    check_next_request();
    TEST_ASSERT_EQUAL(1, sent_events);
}

TEST(Modbus_integration_test, GivenFailedResponseWhenMasterTimesOutThenBothPortsCanCommunicateAgain)
{
    start_read();
    send_req();
    slave_dma_error_EVENT(0);
    check_modbus_request();
    slave_drain_tx(false);
    check_modbus_request();
    TEST_ASSERT_FALSE(slave_modbus_tx_failed());
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(MODBUS_MASTER_RESP_TIMEOUT_ERR, modbus_master_error_rep.resp_read_error);
    start_read();
    TEST_ASSERT_TRUE(master_tx_active());
    slave_timer_EVENT();
    check_modbus_request();
    TEST_ASSERT_EQUAL(0, sent_events);
    send_req();
    receive_resp(7, false);
    TEST_ASSERT_EQUAL(1, sent_events);
    TEST_ASSERT_EQUAL(hreg, mock_master_holding_reg[0]);
}
#endif
