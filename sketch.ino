#include <Arduino.h>
#include "dashboard.h"
#include "shared.h"
#include "tasks.h"

#if !defined(CONFIG_IDF_TARGET_ESP32C3)
#error "Please select the ESP32-C3 Arduino template."
#endif

void setup() {
  // Part 3 logs a burst of messages. A larger buffer stops T2 and T4 from waiting for the serial port.
  if (cfg::PART3_TEST) Serial.setTxBufferSize(8192);
  Serial.begin(115200);
  delay(200);

  Serial.println("Water Tank Control System by Group 09");
  Serial.printf("FreeRTOS tick rate: %u Hz\n", unsigned(configTICK_RATE_HZ));

  // Release all five tasks only after setup has finished
  vTaskPrioritySet(nullptr, configMAX_PRIORITIES - 1);
  initShared();
  check(xTaskCreate(receiverTask, "T4", 3072, nullptr, 5, nullptr) == pdPASS, "create T4");
  check(xTaskCreate(transmitterTask, "T2", 3072, nullptr, 4, &transmitterHandle) == pdPASS, "create T2");
  if (cfg::PART3_TEST) {
    // Fixed message workload for the FIFO / urgent-first comparison.
    check(xTaskCreate(part3SenderTask, "P3", 3072, nullptr, 3, nullptr) == pdPASS, "create P3");
  } else {
    check(xTaskCreate(sensorTask, "T1", 3072, nullptr, 3, nullptr) == pdPASS, "create T1");
    check(xTaskCreate(telemetryTask, "T3", 3072, nullptr, 2, nullptr) == pdPASS, "create T3");
  }
  check(xTaskCreate(backgroundTask, "T5", 3072, nullptr, 1, nullptr) == pdPASS, "create T5");
  if (cfg::DEMO_DISPLAY) startDashboard();
  startRun();
  vTaskDelete(nullptr);
}

void loop() {
  // setup deletes the Arduino task, so this is not used.
}
