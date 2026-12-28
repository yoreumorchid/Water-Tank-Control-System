#include <Adafruit_SSD1306.h>
#include <Wire.h>

#include "dashboard.h"
#include "shared.h"

namespace {
constexpr int SDA_PIN = 6;
constexpr int SCL_PIN = 7;
constexpr uint8_t OLED_ADDRESS = 0x3c;
constexpr int TANK_TOP = 4;
constexpr int TANK_BOTTOM = 59;
constexpr int TANK_HEIGHT = TANK_BOTTOM - TANK_TOP - 1;

struct AlertResult {
  uint32_t messageId;
  int64_t responseUs;
};

Adafruit_SSD1306 screen(128, 64, &Wire, -1);
portMUX_TYPE alertLock = portMUX_INITIALIZER_UNLOCKED;
AlertResult latestAlert{};

AlertResult readAlert() {
  portENTER_CRITICAL(&alertLock);
  const AlertResult alert = latestAlert;
  portEXIT_CRITICAL(&alertLock);
  return alert;
}

void drawDashboard(const TankState &tank, const AlertResult &alert) {
  screen.clearDisplay();
  screen.setTextColor(SSD1306_WHITE);
  screen.setTextSize(1);
  screen.setTextWrap(false);

  // Fill the tank from the bottom and draw a dotted mark at the 9 L threshold.
  screen.drawRoundRect(4, TANK_TOP, 39, TANK_BOTTOM - TANK_TOP + 1, 4, SSD1306_WHITE);
  const uint32_t levelMl = min(tank.levelMl, cfg::CAPACITY_ML);
  const int fillHeight = levelMl * TANK_HEIGHT / cfg::CAPACITY_ML;
  if (fillHeight > 0) screen.fillRect(7, TANK_BOTTOM - fillHeight, 33, fillHeight, SSD1306_WHITE);
  const int alarmY = TANK_BOTTOM - cfg::HIGH_LEVEL_ML * TANK_HEIGHT / cfg::CAPACITY_ML;
  for (int x = 1; x < 47; x += 3) {
    screen.drawPixel(x, alarmY, fillHeight >= TANK_BOTTOM - alarmY && x >= 7 && x < 40
                                   ? SSD1306_BLACK : SSD1306_WHITE);
  }

  screen.setCursor(48, 0);
  screen.print(cfg::PART3_TEST ? (cfg::POLICY == Policy::Fifo ? "TEST FIFO" : "TEST URGENT") : "WATER LEVEL");

  screen.setCursor(48, 12);
  screen.setTextSize(2);
  screen.print(levelMl / 1000);
  screen.print('.');
  screen.print(levelMl % 1000 / 100);
  screen.print('L');
  screen.setTextSize(1);
  screen.setCursor(48, 30);
  screen.print(tank.pumpOn ? "PUMP ON" : "PUMP OFF");

  screen.setCursor(48, 41);
  if (alert.messageId != 0) {
    screen.print("ALERT #");
    screen.print(alert.messageId);
    screen.setCursor(48, 53);
    screen.print(alert.responseUs <= int64_t(cfg::URGENT_DEADLINE_MS) * 1000 ? "OK " : "MISS ");
    screen.print(alert.responseUs / 1000.0, 1);
    screen.print("ms");
  } else {
    screen.print("LIMIT 9.0 L");
    screen.setCursor(48, 53);
    screen.print(levelMl >= cfg::HIGH_LEVEL_ML ? "HIGH WATER" : "LEVEL NORMAL");
  }
  screen.display();
}

void dashboardTask(void *) {
  waitForStart();
  TankState previous{};
  AlertResult previousAlert{};
  for (;;) {
    const TankState tank = readTank();
    const AlertResult alert = readAlert();
    if (tank.levelMl != previous.levelMl || tank.pumpOn != previous.pumpOn ||
        alert.messageId != previousAlert.messageId) {
      drawDashboard(tank, alert);
      previous = tank;
      previousAlert = alert;
    }
    vTaskDelay(pdMS_TO_TICKS(40));
  }
}
}  // namespace

void startDashboard() {
  if (!Wire.begin(SDA_PIN, SCL_PIN, 400000) ||
      !screen.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS, false, false)) {
    Serial.println("Dashboard setup failed");
    return;
  }
  drawDashboard(readTank(), {});
  check(xTaskCreate(dashboardTask, "Display", 4096, nullptr, 0, nullptr) == pdPASS,
        "create display task");
}

void recordDashboardAlert(uint32_t messageId, int64_t responseUs) {
  portENTER_CRITICAL(&alertLock);
  latestAlert = {messageId, responseUs};
  portEXIT_CRITICAL(&alertLock);
}
