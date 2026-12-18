#include "shared.h"
#include "tasks.h"

// T3: routine telemetry (priority 2, period 200 ms, deadline 200 ms).
// it reads tank level, performs the planned computation, and sends a routine
// report to T2. Each job records its scheduled release, start and completion.

namespace {

// Planned computation (C = 3 ms).
constexpr uint32_t T3_WORK_MS = 3;

// Reuse T5's existing calibration for the same board and simulator settings.
// This targets about 3 ms; check it again if the build or simulation settings change.
constexpr uint32_t ITERS_PER_MS = 2578;

// Use a fixed amount of CPU work rather than a delay or a wall-clock timeout.
// volatile keeps the loop from being removed by the compiler. If T3 is
// preempted, its remaining iterations still have to run when it resumes.
void burnIterations(uint32_t iterations) {
  for (volatile uint32_t i = 0; i < iterations; ++i) {
  }
}

}

void telemetryTask(void *) {
  waitForStart();
  const TickType_t period = pdMS_TO_TICKS(cfg::TELEMETRY_MS);
  check(period > 0 && (cfg::TELEMETRY_MS * configTICK_RATE_HZ) % 1000 == 0,
        "T3 period cannot be represented in ticks");
  const uint32_t workIterations = T3_WORK_MS * ITERS_PER_MS;
  TickType_t lastWake = startTick;
  uint32_t jobId = 0;

  for (;;) {
    // Keep the scheduled release even when higher-priority work delays T3
    // Releases are 0, 200, 400 ms, etc.
    int64_t releaseUs = int64_t(jobId) * cfg::TELEMETRY_MS * 1000;
    while (nowUs() < releaseUs) vTaskDelay(1);

    int64_t startedUs = nowUs();
    TankState state = readTank();
    burnIterations(workIterations);  // fixed computation, planned C = 3 ms

    // Generate the report after computation. The original event time travels
    // with the message so T4 can later calculate its end-to-end response time.
    int64_t eventUs = nowUs();
    PublishResult result = publishMessage(MessageType::Routine, state.levelMl, eventUs);

    // queuedUs is captured inside publishMessage before T2 is notified.
    // Using nowUs() here could include time spent preempted by T2 or T4.
    // A full queue will be a failed send
    int64_t finishedUs = result.ok ? result.queuedUs : -1;

    // JOB,T3,job_id,release_us,start_us,finish_us,msg_id,level_ml,status
    // OK means enqueue succeeded
    Serial.printf("JOB,T3,%u,%lld,%lld,%lld,%u,%u,%s\n",
                  unsigned(jobId), (long long)releaseUs, (long long)startedUs,
                  (long long)finishedUs, unsigned(result.messageId), unsigned(state.levelMl),
                  result.ok ? "OK" : "QUEUE_FULL");

    ++jobId;
    // Wait for the next fixed release, rather than 200 ms after finishing.
    // If a job overruns its next release, this returns without another wait.
    vTaskDelayUntil(&lastWake, period);
  }
}
