#include "shared.h"
#include "tasks.h"

namespace {
constexpr uint32_t RISE_ML = 2000 * cfg::SENSOR_MS / 1000;  // 2 L/s
constexpr uint32_t T1_WORK_MS = 2;
constexpr uint32_t ITERS_PER_MS = 2578;  // Same calibration as T5.

void burnIterations(uint32_t iterations) {
  for (volatile uint32_t i = 0; i < iterations; ++i) {
  }
}
}  // namespace

void sensorTask(void *) {
  waitForStart();
  const TickType_t period = pdMS_TO_TICKS(cfg::SENSOR_MS);
  check(period > 0 && (cfg::SENSOR_MS * configTICK_RATE_HZ) % 1000 == 0,
        "T1 period cannot be represented in ticks");
  const int64_t periodUs = int64_t(cfg::SENSOR_MS) * 1000;
  TickType_t lastWake = startTick;
  uint32_t jobId = 0;

  for (;;) {
    const int64_t releaseUs = int64_t(jobId) * periodUs;
    while (nowUs() < releaseUs) vTaskDelay(1);

    const int64_t startedUs = nowUs();
    burnIterations(T1_WORK_MS * ITERS_PER_MS);
    const TankState state = readTank();
    uint32_t levelMl = state.levelMl;
    // Job 0 samples the initial level. Each later job represents one period.
    if (jobId > 0 && state.pumpOn && levelMl < cfg::CAPACITY_ML) {
      levelMl += RISE_ML;
      if (levelMl > cfg::CAPACITY_ML) levelMl = cfg::CAPACITY_ML;
      setLevelMl(levelMl);
    }

    const int64_t sampleUs = nowUs();
    int64_t finishedUs = sampleUs;
    const char *status = nullptr;
    char messageId[11] = "-";
    // Publish only on the rising edge. T2 can preempt T1 after enqueue.
    if (state.levelMl < cfg::HIGH_LEVEL_ML && levelMl >= cfg::HIGH_LEVEL_ML) {
      const PublishResult result = publishMessage(MessageType::HighWater, levelMl, sampleUs);
      finishedUs = result.ok ? result.queuedUs : -1;
      snprintf(messageId, sizeof(messageId), "%u", unsigned(result.messageId));
    }

    if (finishedUs < 0) status = "QUEUE_FULL";
    else status = finishedUs - releaseUs <= periodUs ? "MET" : "MISSED";

    Serial.printf("JOB,T1,%u,%lld,%lld,%lld,%s,%u,%s\n",
                  unsigned(jobId), (long long)releaseUs, (long long)startedUs,
                  (long long)finishedUs, messageId, unsigned(levelMl), status);
    ++jobId;
    vTaskDelayUntil(&lastWake, period);
  }
}
