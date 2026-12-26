#include "shared.h"
#include "tasks.h"

// Part 3 test sender (priority 3, used only when cfg::PART3_TEST is true).
// It replaces T1 and T3 so that both policy runs receive the same messages at
// the same planned times. T2, T4 and T5 are unchanged.

namespace {

struct Step {
  uint32_t atMs;     // planned generation time
  MessageType type;
  uint32_t count;    // messages generated at this time
};

// Case A: example workload from the project brief (routine 0, 2 ms; urgent 4 ms).
// Case B: 17 routine messages waiting before the urgent one. The link takes the
//         first at once and the other 16 fill the routine queue.
constexpr Step STEPS[] = {
    {100, MessageType::Routine, 1},
    {102, MessageType::Routine, 1},
    {104, MessageType::HighWater, 1},
    {300, MessageType::Routine, 17},
    {304, MessageType::HighWater, 1},
};
constexpr uint32_t TOTAL = 21;
constexpr uint32_t REPORT_MS = 2500;  // after all messages and T5 jobs have finished

struct Sent {
  uint32_t id;
  uint32_t plannedMs;
  MessageType type;
  int64_t eventUs;
  bool ok;
};
Sent sent[TOTAL];

void waitUntilMs(uint32_t targetMs) {
  const int64_t targetUs = int64_t(targetMs) * 1000;
  for (;;) {
    const int64_t remainingUs = targetUs - nowUs();
    if (remainingUs <= 0) return;
    const TickType_t ticks = pdMS_TO_TICKS(remainingUs / 1000);
    vTaskDelay(ticks > 0 ? ticks : 1);
  }
}

}  // namespace

void part3SenderTask(void *) {
  waitForStart();
  uint32_t n = 0;

  for (const Step &step : STEPS) {
    waitUntilMs(step.atMs);
    for (uint32_t i = 0; i < step.count && n < TOTAL; ++i) {
      const uint32_t levelMl = step.type == MessageType::HighWater ? 9000 : 8500;
      const int64_t eventUs = nowUs();
      const PublishResult result = publishMessage(step.type, levelMl, eventUs);
      sent[n++] = {result.messageId, step.atMs, step.type, eventUs, result.ok};
    }
  }

  // Print at the end so that logging does not disturb the test.
  waitUntilMs(REPORT_MS);
  // GEN,msg_id,type,planned_ms,event_us,status
  for (uint32_t i = 0; i < n; ++i) {
    Serial.printf("GEN,%u,%s,%u,%lld,%s\n", unsigned(sent[i].id),
                  sent[i].type == MessageType::HighWater ? "HighWater" : "Routine",
                  unsigned(sent[i].plannedMs), (long long)sent[i].eventUs,
                  sent[i].ok ? "OK" : "QUEUE_FULL");
  }
  Serial.printf("PART3_DONE,policy=%s,link_ms=%u,urgent_deadline_ms=%u,messages=%u\n",
                cfg::POLICY == Policy::Fifo ? "FIFO" : "URGENT_FIRST",
                unsigned(cfg::LINK_MS), unsigned(cfg::URGENT_DEADLINE_MS), unsigned(n));
  vTaskDelete(nullptr);
}
