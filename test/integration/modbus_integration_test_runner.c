#include "unity/fixture/unity_fixture.h"

TEST_GROUP_RUNNER(Modbus_integration_test)
{
    RUN_TEST_CASE(Modbus_integration_test, GivenInvalidBaudWhenBothPortsAreIdleThenPreviousSettingsStillWork);
    RUN_TEST_CASE(Modbus_integration_test, GivenBadCRCWhenMasterRetriesThenOnlyValidDataIsPublished);
    RUN_TEST_CASE(Modbus_integration_test, GivenInvalidAddressWhenSlaveRespondsThenMasterReportsException);
    RUN_TEST_CASE(Modbus_integration_test, GivenNextByteBeforeManagerAfterTxThenSlaveResponds);
    RUN_TEST_CASE(Modbus_integration_test, GivenManagerDelayedAfterTxThenDeadlineStillStartsAtTxComplete);
    RUN_TEST_CASE(Modbus_integration_test, GivenFrameBeforeDeadlineWhenManagerRunsLateThenMasterAcceptsData);
    RUN_TEST_CASE(Modbus_integration_test, GivenFrameAtDeadlineWhenManagerRunsLateThenMasterReportsTimeout);
    RUN_TEST_CASE(Modbus_integration_test, GivenFrameAtDeadlineWhenManagerRunsFirstThenMasterReportsTimeout);
    RUN_TEST_CASE(Modbus_integration_test, GivenFrameAfterDeadlineThenMasterReportsTimeout);
    RUN_TEST_CASE(Modbus_integration_test, GivenRecursiveManagerWhenCallbackQueuesReadThenEachResponseIsHandledOnce);
    RUN_TEST_CASE(Modbus_integration_test, GivenRecursiveSlaveManagerThenEachRequestIsHandledOnce);
    RUN_TEST_CASE(Modbus_integration_test, GivenPendingByteBeforeRequestThenOnlyTheResponseIsReceived);
    RUN_TEST_CASE(Modbus_integration_test, GivenStaleUsartErrorBeforeRetryThenValidResponseIsAccepted);
    RUN_TEST_CASE(Modbus_integration_test, GivenUsartErrorAfterTxCompleteThenResponseIsRejected);
    RUN_TEST_CASE(Modbus_integration_test, GivenOldFrameTimersBeforeRetryThenOnlyNewResponseEndsRequest);
    RUN_TEST_CASE(Modbus_integration_test, GivenLateUsartErrorAfterFrameEndThenCompletedResponseIsPreserved);
    RUN_TEST_CASE(Modbus_integration_test, GivenLateByteAfterDeadlineThenEarlierFrameEndWins);
    RUN_TEST_CASE(Modbus_integration_test, GivenOtherSlaveBeforeResponseThenNoManagerPollIsRequired);
    RUN_TEST_CASE(Modbus_integration_test, GivenOtherSlaveAtDeadlineThenTimeoutIsNotExtended);
    RUN_TEST_CASE(Modbus_integration_test, GivenActivityAtFrameEndThenMasterWaitsForSilenceAndRetries);
    RUN_TEST_CASE(Modbus_integration_test, GivenActivityAtFrameEndThenSlaveRejectsRequestAndReceivesNextFrame);
    RUN_TEST_CASE(Modbus_integration_test, GivenInterruptedForeignFrameThenMasterAcceptsAddressedResponse);
    RUN_TEST_CASE(Modbus_integration_test, GivenBusyAtFrameEndThenNewSilenceDoesNotExtendDeadline);
#ifdef TEST_FRAME_EVENTS
    RUN_TEST_CASE(Modbus_integration_test, GivenErrorPublishedDuringManagerCallThenMasterRetries);
    RUN_TEST_CASE(Modbus_integration_test, GivenFrameCompletedAfterFlagReadThenLaterTimeoutIsIgnored);
    RUN_TEST_CASE(Modbus_integration_test, GivenErrorPublishedDuringManagerCallThenSlaveDiscardsRequest);
#endif
#ifdef MASTER_DMA
    RUN_TEST_CASE(Modbus_integration_test, GivenOldFrameTimerAtRecoveryThenOnlyNewGapAllowsRetry);
    RUN_TEST_CASE(Modbus_integration_test, GivenSecondDeferralBeforeDeadlineThenOriginalTimeoutIsPreserved);
    RUN_TEST_CASE(Modbus_integration_test, GivenActivityAtSendThenRetryWaitsForSilenceAndAcceptsOnlyTheResponse);
    RUN_TEST_CASE(Modbus_integration_test, GivenBusyAtSendThenDeferredRetryTimesOutAndNextRequestSucceeds);
    RUN_TEST_CASE(Modbus_integration_test, GivenReceivedByteBeforeRetryThenWaitForFullSilence);
    RUN_TEST_CASE(Modbus_integration_test, GivenReceiverTimeoutBeforeRetryThenWaitForFullSilence);
    RUN_TEST_CASE(Modbus_integration_test, GivenGapBeforeDeadlineWhenManagerRunsLateThenMasterRetries);
    RUN_TEST_CASE(Modbus_integration_test, GivenDeadlineBeforeGapWhenManagerRunsLateThenMasterReportsTimeout);
    RUN_TEST_CASE(Modbus_integration_test, GivenBusyAgainBeforeRetryThenWaitForAnotherGapWithoutLosingRequest);
    RUN_TEST_CASE(Modbus_integration_test, GivenBusyBusAfterTransferErrorThenReportTimeoutAndWaitForSilence);
    RUN_TEST_CASE(Modbus_integration_test, GivenNoByteSentWhenRetriesAreExhaustedThenNextRequestSucceeds);
    RUN_TEST_CASE(Modbus_integration_test, GivenPartialRequestWhenDMAFailsThenRetryWaitsForSilence);
#endif
#ifdef SLAVE_DMA
    RUN_TEST_CASE(Modbus_integration_test, GivenNextByteBeforeManagerAfterTransferErrorThenSlaveResponds);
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
