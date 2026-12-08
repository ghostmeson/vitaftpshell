/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_FAKE_POWER_H
#define VFTP_FAKE_POWER_H

#include "platform/power.h"

void fake_power_reset(void);
PowerPort *fake_power_port(void);

int fake_power_held(void);
unsigned fake_power_locks(void);
unsigned fake_power_unlocks(void);
unsigned fake_power_ticks(void);

#endif
