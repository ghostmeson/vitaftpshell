/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_PLATFORM_PSP2_POWER_H
#define VFTP_PLATFORM_PSP2_POWER_H

#include "platform/power.h"

/* The Vita power hold: the PS-button lock plus the auto-suspend tick. */
PowerPort *psp2_power_port(void);

#endif
