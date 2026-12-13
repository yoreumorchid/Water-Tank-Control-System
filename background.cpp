#include "shared.h"
#include "tasks.h"

// T5: background processing (priority 1, period 100 ms, deadline 100 ms).
// Supplies the CPU load that the stress test varies.

namespace {
// Test parameter: the only value changed between the normal and stress runs.
// Normal = 20 ms (Table 1). Stress = 95 ms (Part 1.4 predicts a miss above 91 ms).
constexpr uint32_t T5_WORK_MS = 20;

constexpr uint32_t T5_DEADLINE_MS = cfg::BACKGROUND_MS;  // 100 ms, equal to the period
constexpr uint32_t T5_JOBS = 20;  // 20 jobs = 2 s run; 0 = run forever

// Loop iterations that take 1 ms of CPU time. 0 = calibration mode:
// run once, copy the printed value here, then run the tests.
constexpr uint32_t ITERS_PER_MS = 2578;

// The amount of work is fixed by an iteration count, not by watching the clock.
// If T5 is preempted, the remaining iterations wait, so preemption delays the finish.
void burnIterations(uint32_t iterations) {
  for (volatile uint32_t i = 0; i < iterations; ++i) {
  }
}

void calibrate() {
  constexpr uint32_t N = 200000;
  int64_t bestUs = INT64_MAX;
  for (int run = 0; run < 5; ++run) {
    int64_t t0 = nowUs();
    burnIterations(N);
    int64_t dt = nowUs() - t0;
    if (dt < bestUs) bestUs = dt;  // the shortest run had no preemption
  }
  Serial.printf("T5 CALIBRATION: %u iterations took %lld us -> ITERS_PER_MS = %u\n",
                unsigned(N), (long long)bestUs, unsigned((uint64_t)N * 1000 / bestUs));

  // Check: 20 ms of work should take about 20000 us.
  uint32_t perMs = uint32_t((uint64_t)N * 1000 / bestUs);
  int64_t t0 = nowUs();
  burnIterations(20 * perMs);
  Serial.printf("T5 CALIBRATION CHECK: 20 ms of work took %lld us\n", (long long)(nowUs() - t0));
}
}  // namespace

void backgroundTask(void *) {
  waitForStart();

  if (ITERS_PER_MS == 0) {
    calibrate();
    vTaskSuspend(nullptr);
  }

  const TickType_t period = pdMS_TO_TICKS(cfg::BACKGROUND_MS);
  check(period > 0 && (cfg::BACKGROUND_MS * configTICK_RATE_HZ) % 1000 == 0,
        "T5 period cannot be represented in ticks");
  const uint32_t workIterations = T5_WORK_MS * ITERS_PER_MS;
  TickType_t lastWake = startTick;
  uint32_t jobId = 0;

  for (;;) {
    // The release time is the scheduled time, even if the job starts late.
    int64_t releaseUs = int64_t(jobId) * cfg::BACKGROUND_MS * 1000;
    // Same alignment as T3: tick boundaries and the us epoch may differ slightly.
    while (nowUs() < releaseUs) vTaskDelay(1);

    int64_t startedUs = nowUs();
    burnIterations(workIterations);  // background statistics workload
    int64_t finishedUs = nowUs();

    int64_t responseUs = finishedUs - releaseUs;
    bool met = responseUs <= int64_t(T5_DEADLINE_MS) * 1000;

    // Same columns as T3; T5 sends no message, so msg_id and level_ml are "-".
    // Printed after finish_us, so the print does not count in this job's response time.
    Serial.printf("JOB,T5,%u,%lld,%lld,%lld,-,-,%s\n",
                  unsigned(jobId), (long long)releaseUs, (long long)startedUs,
                  (long long)finishedUs, met ? "MET" : "MISSED");

    ++jobId;
    if (T5_JOBS != 0 && jobId >= T5_JOBS) {
     Serial.printf("T5 finished %u jobs | work=%u ms, iters/ms=%u, period=%u ms, deadline=%u ms\n",
                  unsigned(jobId), unsigned(T5_WORK_MS), unsigned(ITERS_PER_MS),
                  unsigned(cfg::BACKGROUND_MS), unsigned(T5_DEADLINE_MS));
      vTaskSuspend(nullptr);
    }
    // If the job overran, the next release is already in the past, so this returns at once.
    vTaskDelayUntil(&lastWake, period);
  }
}
