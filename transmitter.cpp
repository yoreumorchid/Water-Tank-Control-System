#include "shared.h"
#include "tasks.h"

// T2: message transmitter (aperiodic, priority 4).
// Selects one waiting message, holds it for the fixed transmission delay
// (cfg::LINK_MS), then forwards it to T4. Each transmission finishes before the next message is selected.

namespace {

// Planned selection work from Table 1 (C = 1 ms).
constexpr uint32_t T2_WORK_MS = 1;

// Same calibration value as T5 (background.cpp), measured on this board.
// TODO: move burnIterations and ITERS_PER_MS into shared.h so every task uses one copy.
constexpr uint32_t ITERS_PER_MS = 2578;

void burnIterations(uint32_t iterations) {
  for (volatile uint32_t i = 0; i < iterations; ++i) {
  }
}

const char *typeName(MessageType type) {
  return type == MessageType::HighWater ? "HighWater" : "Routine";
}

// Peek at both sender queues and take the next message for the active policy.
// Only T2 reads these queues, so a peeked head is still the head when received.
bool selectNext(Message &out) {
  Message urgent;
  Message routine;
  bool hasUrgent = xQueuePeek(urgentQueue, &urgent, 0) == pdPASS;
  bool hasRoutine = xQueuePeek(routineQueue, &routine, 0) == pdPASS;
  if (!hasUrgent && !hasRoutine) return false;

  // FIFO: the lower shared enqueueSeq arrived first, whatever its type.
  bool takeUrgent = hasUrgent && (!hasRoutine || urgent.enqueueSeq < routine.enqueueSeq);

  if (cfg::POLICY == Policy::UrgentFirst) {
    // Any waiting urgent message goes first. Each queue keeps arrival order within its class.
    takeUrgent = hasUrgent;
  }

  return xQueueReceive(takeUrgent ? urgentQueue : routineQueue, &out, 0) == pdPASS;
}

}  // namespace

void transmitterTask(void *) {
  waitForStart();
  const int64_t linkUs = int64_t(cfg::LINK_MS) * 1000;
  const uint32_t workIterations = T2_WORK_MS * ITERS_PER_MS;
  uint32_t jobId = 0;

  for (;;) {
    // Check both queues before sleeping, so a message queued earlier is never missed.
    if (uxQueueMessagesWaiting(urgentQueue) == 0 && uxQueueMessagesWaiting(routineQueue) == 0) {
      ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
      continue;
    }

    int64_t startedUs = nowUs();
    Message message;
    if (!selectNext(message)) continue;
    burnIterations(workIterations);  // selection work, planned C = 1 ms

    // Simulated transmission. T2 is blocked here, so lower-priority tasks can use the CPU.
    // vTaskDelay can end up to one tick early, so top up until the full delay has passed.
    int64_t txStartUs = nowUs();
    vTaskDelay(pdMS_TO_TICKS(cfg::LINK_MS));
    while (nowUs() - txStartUs < linkUs) vTaskDelay(1);

    message.arrivalUs = nowUs();
    bool ok = xQueueSend(receiverQueue, &message, 0) == pdPASS;
    int64_t finishedUs = ok ? nowUs() : -1;

    // Printed after finish_us, so printing does not count in this job's response time.
    // JOB uses the same columns as T3 and T5. release_us = the message's event time, i.e. the event that triggered this job.
    Serial.printf("JOB,T2,%u,%lld,%lld,%lld,%u,%u,%s\n",
                  unsigned(jobId), (long long)message.eventUs, (long long)startedUs,
                  (long long)finishedUs, unsigned(message.id), unsigned(message.levelMl),
                  ok ? "OK" : "RECEIVER_FULL");
    // TX lines appear in delivery order: the FIFO evidence for Part 3.
    // TX,job_id,msg_id,type,enqueue_seq,event_us,tx_start_us,arrival_us
    Serial.printf("TX,%u,%u,%s,%u,%lld,%lld,%lld\n",
                  unsigned(jobId), unsigned(message.id), typeName(message.type),
                  unsigned(message.enqueueSeq), (long long)message.eventUs,
                  (long long)txStartUs, (long long)message.arrivalUs);

    ++jobId;
  }
}