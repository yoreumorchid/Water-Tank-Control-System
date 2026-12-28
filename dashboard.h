#pragma once

#include <stdint.h>

void startDashboard();
void recordDashboardAlert(uint32_t messageId, int64_t responseUs);
