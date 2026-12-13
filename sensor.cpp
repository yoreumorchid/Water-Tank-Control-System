#include "shared.h"
#include "tasks.h"

void sensorTask(void *) {
  waitForStart();
  // TODO: T1: sample every cfg::SENSOR_MS and publish HIGH_WATER.

  for (;;) {
    vTaskSuspend(nullptr);  // Replace this placeholder with the task implementation.
  }
}
