#include "unity/fixture/unity_fixture.h"
#include "modbus_config.h"
#include "modbus_master.h"
#include "modbus_slave.h"
#include "mock_master_driver_interface.h"
#include "mock_slave_driver_interface.h"

TEST_GROUP(Legacy_driver_test);

extern bool master_clear_callbacks_at_init;
extern bool slave_clear_callbacks_at_init;

TEST_SETUP(Legacy_driver_test)
{
    master_clear_callbacks_at_init = true;
    slave_clear_callbacks_at_init = true;
}

TEST_TEAR_DOWN(Legacy_driver_test)
{
    master_clear_callbacks_at_init = false;
    slave_clear_callbacks_at_init = false;
}

TEST(Legacy_driver_test, GivenInitClearsCallbacksWhenMasterTimesOutThenNextRequestIsSent)
{
    for (int i = 0; i < 2; i++)
    {
        TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_master_init(RTU, 9600, NONE));
        TEST_ASSERT_EQUAL(MODBUS_INIT_OK, modbus_slave_init(RTU, 9600, NONE, 1));
        TEST_ASSERT_TRUE(NULL != mock_master_msg_tx_done_cb);
        TEST_ASSERT_TRUE(NULL != mock_master_1_5_char_break_cb);
        TEST_ASSERT_TRUE(NULL != mock_master_3_5_char_break_cb);
        TEST_ASSERT_TRUE(NULL != mock_master_frame_error_cb);
        TEST_ASSERT_TRUE(NULL != mock_msg_tx_done_cb);
        TEST_ASSERT_TRUE(NULL != mock_1_5_char_break_cb);
        TEST_ASSERT_TRUE(NULL != mock_3_5_char_break_cb);
        TEST_ASSERT_TRUE(NULL != mock_frame_error_cb);
    }
    modbus_master_read_holding_reg(0, 1, 1);
    modbus_master_read_holding_reg(0, 1, 2);
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(1, mock_master_tx_buf_ptr[0]);
    mock_USART_req_msg_sended_EVENT();
    update_modbus_master_manager();
    for (int i = 0; i < MODBUS_MASTER_RESP_TIME_OUT_MS; i++)
    {
        update_modbus_master_timout_timer();
    }
    update_modbus_master_manager();
    update_modbus_master_manager();
    TEST_ASSERT_EQUAL(2, mock_master_tx_buf_ptr[0]);
}

TEST_GROUP_RUNNER(Legacy_driver_test)
{
    RUN_TEST_CASE(Legacy_driver_test, GivenInitClearsCallbacksWhenMasterTimesOutThenNextRequestIsSent);
}

static void run_all_tests(void)
{
    RUN_TEST_GROUP(Legacy_driver_test);
}

int main(int argc, const char **argv)
{
    return UnityMain(argc, argv, run_all_tests);
}
