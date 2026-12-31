#include "unity/fixture/unity_fixture.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "modbus_RTU.h"

TEST_GROUP(Modbus_integration_test);

extern modbus_reg_t mock_master_holding_reg[];
extern modbus_read_data_t exception_data;
extern modbus_master_error_report_t modbus_master_error_rep;
static modbus_reg_t hreg;
static modbus_buf_t req[8];
static modbus_buf_t resp[7];
static unsigned int sent_events;

bool master_tx_active(void);
bool slave_tx_active(void);
void master_timer_EVENT(void);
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
    mock_master_holding_reg[0] = 0;
    exception_data = (modbus_read_data_t){0};
    modbus_master_error_rep = (modbus_master_error_report_t){0};
}

TEST_TEAR_DOWN(Modbus_integration_test)
{
    register_app_data_to_modbus_slave_hreg_table(0, NULL);
    register_slave_resp_send_event_cb(NULL);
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

TEST(Modbus_integration_test, GivenInvalidAddressWhenSlaveRespondsThenMasterReportsException)
{
    modbus_master_read_holding_reg(0xFFFF, 1, 1);
    update_modbus_master_manager();
    send_req();
    receive_resp(5, false);
    TEST_ASSERT_EQUAL(MODBUS_ILLEGAL_DATA_ADDRESS_ERROR, exception_data.exception_code);
}

#ifdef MASTER_DMA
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
