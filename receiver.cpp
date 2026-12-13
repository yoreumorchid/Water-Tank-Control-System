#include "shared.h"
#include "tasks.h"

void receiverTask(void *) {
  waitForStart();
  // TODO: T4: receive messages and switch the pump OFF on HIGH_WATER.

  for (;;) {
    vTaskSuspend(nullptr);  // Replace this placeholder with the task implementation.
  }
}
