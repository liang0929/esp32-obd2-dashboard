#pragma once

#include "sdkconfig.h"

#if CONFIG_DASHBOARD_CAN_LOOPBACK
void fake_ecu_task(void *arg);
#endif
