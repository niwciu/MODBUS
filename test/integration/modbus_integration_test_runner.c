#include "unity/fixture/unity_fixture.h"

TEST_GROUP_RUNNER(Modbus_integration_test)
{
    RUN_TEST_CASE(Modbus_integration_test, GivenInvalidBaudWhenBothPortsAreIdleThenPreviousSettingsStillWork);
    RUN_TEST_CASE(Modbus_integration_test, GivenBadCRCWhenMasterRetriesThenOnlyValidDataIsPublished);
    RUN_TEST_CASE(Modbus_integration_test, GivenInvalidAddressWhenSlaveRespondsThenMasterReportsException);
#ifdef MASTER_DMA
    RUN_TEST_CASE(Modbus_integration_test, GivenNoByteSentWhenRetriesAreExhaustedThenNextRequestSucceeds);
    RUN_TEST_CASE(Modbus_integration_test, GivenPartialRequestWhenDMAFailsThenRetryWaitsForSilence);
#endif
#ifdef SLAVE_DMA
    RUN_TEST_CASE(Modbus_integration_test, GivenFailedResponseWhenMasterTimesOutThenBothPortsCanCommunicateAgain);
#endif
}

static void run_all_tests(void)
{
    RUN_TEST_GROUP(Modbus_integration_test);
}

int main(int argc, const char **argv)
{
    return UnityMain(argc, argv, run_all_tests);
}
