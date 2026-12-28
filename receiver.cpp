#include "dashboard.h"
#include "shared.h"
#include "tasks.h"

// T4: receiver and pump control (event-driven, priority 5).
// Applies delivered messages, switches the pump OFF on HighWater,
// records job timing (Part 2), and measures end-to-end response & urgent misses (Part 3).

namespace {

// Planned execution work from Table 1 (C = 1 ms).
constexpr uint32_t T4_WORK_MS = 1;

// Same calibration value measured on this board (2578 iterations/ms).
constexpr uint32_t ITERS_PER_MS = 2578;

// End-to-end deadline for HighWater events defined in Part 1.1 (200 ms = 200,000 us).
constexpr int64_t URGENT_DEADLINE_US = 200LL * 1000;

void burnIterations(uint32_t iterations) {
  for (volatile uint32_t i = 0; i < iterations; ++i) {
  }
}

const char *typeName(MessageType type) {
  return type == MessageType::HighWater ? "HighWater" : "Routine";
}

}  // namespace

void receiverTask(void *) {
  waitForStart();

  const uint32_t workIterations = T4_WORK_MS * ITERS_PER_MS;
  uint32_t jobId = 0;
  uint32_t urgentTotal = 0;
  uint32_t urgentMisses = 0;

  for (;;) {
    Message message;
    // Block on receiverQueue until T2 forwards a message.
    if (xQueueReceive(receiverQueue, &message, portMAX_DELAY) != pdPASS) {
      continue;
    }

    // Release time for T4 job = arrival time in receiverQueue set by T2.
    const int64_t releaseUs = message.arrivalUs;
    const int64_t startedUs = nowUs();

    // Simulate 1 ms processing workload (identical under FIFO and UrgentFirst policies).
    burnIterations(workIterations);

    // Apply required control action: switch pump OFF immediately upon HighWater.
    if (message.type == MessageType::HighWater) {
      setPumpOn(false);
    }

    // Completion timestamp (tpumpOFF for HighWater, receiver completion for Routine).
    const int64_t finishedUs = nowUs();

    // Part 3: End-to-end response time = receiver completion - sender event generation.
    const int64_t e2eUs = finishedUs - message.eventUs;

    const char *deadlineStatus = "N/A";
    if (message.type == MessageType::HighWater) {
      ++urgentTotal;
      if (e2eUs > URGENT_DEADLINE_US) {
        ++urgentMisses;
        deadlineStatus = "MISSED";
      } else {
        deadlineStatus = "MET";
      }
      if (cfg::DEMO_DISPLAY) recordDashboardAlert(message.id, e2eUs);
    }

    // Part 2 log: matches T1/T2/T3/T5 column structure
    // JOB,T4,job_id,release_us,started_us,finished_us,msg_id,level_ml,status
    Serial.printf("JOB,T4,%u,%lld,%lld,%lld,%u,%u,%s\n",
                  unsigned(jobId), (long long)releaseUs, (long long)startedUs,
                  (long long)finishedUs, unsigned(message.id), unsigned(message.levelMl),
                  deadlineStatus);

    // Part 3 log: pairs with T2's TX line for end-to-end delivery & policy comparison
    // RX,job_id,msg_id,type,event_us,finish_us,e2e_us,deadline_status,urgent_misses,urgent_total
    Serial.printf("RX,%u,%u,%s,%lld,%lld,%lld,%s,%u,%u\n",
                  unsigned(jobId), unsigned(message.id), typeName(message.type),
                  (long long)message.eventUs, (long long)finishedUs, (long long)e2eUs,
                  deadlineStatus, unsigned(urgentMisses), unsigned(urgentTotal));

    ++jobId;
  }
}
