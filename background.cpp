#include "shared.h"
#include "tasks.h"

void backgroundTask(void *) {
  waitForStart();
  // TODO: T5: background computation and configurable stress workload.

  for (;;) {
    vTaskSuspend(nullptr);  // Replace this placeholder with the task implementation.
  }
}
