#include "shared.h"
#include "tasks.h"

// Part 3 test sender (priority 3, used only when cfg::PART3_TEST is true).
// It replaces T1 and T3 so that both policy runs receive the same messages at
// the same planned times. T2, T4 and T5 are unchanged.

namespace {

struct Step {
  uint32_t atMs;     // planned generation time
  MessageType type;
  uint32_t count;    // consecutive messages sharing this target time
};

// In both cases the alarm is due 4 ms after the first routine message.
constexpr uint32_t CASE_A_MS = 100;
constexpr uint32_t CASE_B_MS = 300;
constexpr uint32_t ROUTINE_LEVEL_ML = 8500;
static_assert(ROUTINE_LEVEL_ML < cfg::HIGH_LEVEL_ML, "Routine input must be below the alarm level");

constexpr Step STEPS[] = {
    // A: the brief's 0, 2, 4 ms example, after startup.
    {CASE_A_MS,     MessageType::Routine, 1},
    {CASE_A_MS + 2, MessageType::Routine, 1},
    {CASE_A_MS + 4, MessageType::HighWater, 1},
    // B: one routine in flight and 16 waiting when the alarm arrives.
    {CASE_B_MS,     MessageType::Routine, 17},
    {CASE_B_MS + 4, MessageType::HighWater, 1},
};

// Size the log from the schedule so a longer burst cannot be silently truncated.
constexpr uint32_t messageCount(size_t steps) {
  return steps == 0 ? 0 : STEPS[steps - 1].count + messageCount(steps - 1);
}
constexpr uint32_t TOTAL = messageCount(sizeof(STEPS) / sizeof(STEPS[0]));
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
      const uint32_t levelMl = step.type == MessageType::HighWater
                                   ? cfg::HIGH_LEVEL_ML : ROUTINE_LEVEL_ML;
      if (cfg::DEMO_DISPLAY && step.type == MessageType::HighWater) setLevelMl(levelMl);
      // Sample each event before publishMessage assigns its ID and can wake T2.
      // Keep this actual time separate from the common target, even within a burst.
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
