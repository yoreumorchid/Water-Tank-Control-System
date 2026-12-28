#pragma once

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum class Policy { Fifo, UrgentFirst };
enum class MessageType { Routine, HighWater };

namespace cfg {
constexpr Policy POLICY = Policy::Fifo;
// true: Part 3 policy test (test sender replaces T1 and T3). false: normal system.
constexpr bool PART3_TEST = false;
// Enable the Wokwi dashboard after collecting timing logs.
constexpr bool DEMO_DISPLAY = false;
constexpr uint32_t SENSOR_MS = 50;
constexpr uint32_t TELEMETRY_MS = 200;
constexpr uint32_t BACKGROUND_MS = 100;
constexpr uint32_t LINK_MS = 10;
constexpr uint32_t URGENT_DEADLINE_MS = 200;
constexpr uint32_t HIGH_LEVEL_ML = 9000;
constexpr uint32_t CAPACITY_ML = 10000;
constexpr uint8_t PUMP_LED_PIN = 4;
constexpr size_t QUEUE_LENGTH = 16;
}

struct Message {
  uint32_t id;
  MessageType type;
  uint32_t levelMl;
  uint32_t enqueueSeq;
  int64_t eventUs;
  int64_t enqueueUs;
  int64_t arrivalUs;
};

struct PublishResult {
  bool ok;
  uint32_t messageId;
  int64_t queuedUs;
};

struct TankState {
  uint32_t levelMl;
  bool pumpOn;
};

extern QueueHandle_t urgentQueue;
extern QueueHandle_t routineQueue;
extern QueueHandle_t receiverQueue;
extern TaskHandle_t transmitterHandle;
extern TickType_t startTick;

void check(bool ok, const char *operation);
void initShared();
void startRun();
void waitForStart();
int64_t nowUs();
TankState readTank();
void setLevelMl(uint32_t levelMl);
void setPumpOn(bool on);
PublishResult publishMessage(MessageType type, uint32_t levelMl, int64_t eventUs);
