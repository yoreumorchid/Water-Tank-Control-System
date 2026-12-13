#include "shared.h"
#include "esp_timer.h"
#include "freertos/event_groups.h"

QueueHandle_t urgentQueue = nullptr;
QueueHandle_t routineQueue = nullptr;
QueueHandle_t receiverQueue = nullptr;
TaskHandle_t transmitterHandle = nullptr;
TickType_t startTick = 0;

namespace {
EventGroupHandle_t startGate;
int64_t epochUs = 0;
uint32_t nextId = 1;
uint32_t nextSequence = 1;
TankState tank = {8500, true};
portMUX_TYPE stateLock = portMUX_INITIALIZER_UNLOCKED;
}

void check(bool ok, const char *operation) {
  if (!ok) {
    Serial.printf("ERROR: %s\n", operation);
    abort();
  }
}

void initShared() {
  pinMode(cfg::PUMP_LED_PIN, OUTPUT);
  digitalWrite(cfg::PUMP_LED_PIN, tank.pumpOn ? HIGH : LOW);
  startGate = xEventGroupCreate();
  urgentQueue = xQueueCreate(cfg::QUEUE_LENGTH, sizeof(Message));
  routineQueue = xQueueCreate(cfg::QUEUE_LENGTH, sizeof(Message));
  receiverQueue = xQueueCreate(cfg::QUEUE_LENGTH, sizeof(Message));
  check(startGate && urgentQueue && routineQueue && receiverQueue, "create shared objects");
}

void startRun() {
  startTick = xTaskGetTickCount();
  epochUs = esp_timer_get_time();
  xEventGroupSetBits(startGate, 1);
}

void waitForStart() {
  xEventGroupWaitBits(startGate, 1, pdFALSE, pdTRUE, portMAX_DELAY);
}

int64_t nowUs() {
  return esp_timer_get_time() - epochUs;
}

TankState readTank() {
  portENTER_CRITICAL(&stateLock);
  TankState snapshot = tank;
  portEXIT_CRITICAL(&stateLock);
  return snapshot;
}

void setLevelMl(uint32_t levelMl) {
  portENTER_CRITICAL(&stateLock);
  tank.levelMl = levelMl;
  portEXIT_CRITICAL(&stateLock);
}

void setPumpOn(bool on) {
  portENTER_CRITICAL(&stateLock);
  digitalWrite(cfg::PUMP_LED_PIN, on ? HIGH : LOW);
  tank.pumpOn = on;
  portEXIT_CRITICAL(&stateLock);
}

PublishResult publishMessage(MessageType type, uint32_t levelMl, int64_t eventUs) {
  Message message = {};
  message.type = type;
  message.levelMl = levelMl;
  message.eventUs = eventUs;
  QueueHandle_t queue = type == MessageType::HighWater ? urgentQueue : routineQueue;

  // Keep the shared sequence and queue insertion in the same order.
  // These calls must not wait while the scheduler is suspended.
  vTaskSuspendAll();
  message.id = nextId++;
  message.enqueueSeq = nextSequence++;
  message.enqueueUs = nowUs();
  bool ok = xQueueSend(queue, &message, 0) == pdPASS;
  int64_t queuedUs = nowUs();
  xTaskResumeAll();

  if (ok) xTaskNotifyGive(transmitterHandle);
  return {ok, message.id, queuedUs};
}
