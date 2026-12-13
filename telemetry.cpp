#include "shared.h"
#include "tasks.h"

void telemetryTask(void *) {
  waitForStart();
  const TickType_t period = pdMS_TO_TICKS(cfg::TELEMETRY_MS);
  check(period > 0 && (cfg::TELEMETRY_MS * configTICK_RATE_HZ) % 1000 == 0,
        "T3 period cannot be represented in ticks");
  TickType_t lastWake = startTick;
  uint32_t jobId = 0;

  for (;;) {
    int64_t releaseUs = int64_t(jobId) * cfg::TELEMETRY_MS * 1000;
    // Tick boundaries and the shared microsecond epoch may not line up exactly.
    while (nowUs() < releaseUs) vTaskDelay(1);

    int64_t startedUs = nowUs();
    TankState state = readTank();
    // The planned 3 ms CPU workload will be calibrated separately.
    int64_t eventUs = nowUs();
    PublishResult result = publishMessage(MessageType::Routine, state.levelMl, eventUs);
    int64_t finishedUs = result.ok ? result.queuedUs : -1;

    Serial.printf("JOB,T3,%u,%lld,%lld,%lld,%u,%u,%s\n",
                  unsigned(jobId), (long long)releaseUs, (long long)startedUs,
                  (long long)finishedUs, unsigned(result.messageId), unsigned(state.levelMl),
                  result.ok ? "OK" : "QUEUE_FULL");

    ++jobId;
    vTaskDelayUntil(&lastWake, period);
  }
}
