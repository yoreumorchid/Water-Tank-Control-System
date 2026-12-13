#include "shared.h"
#include "tasks.h"

void transmitterTask(void *) {
  waitForStart();
  // TODO: T2: FIFO selection, transmission delay and forwarding
  // TODO: add urgent-first selection

  for (;;) {
    vTaskSuspend(nullptr);  // Replace this placeholder with the task implementation.
  }
}
