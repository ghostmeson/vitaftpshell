/* SPDX-License-Identifier: GPL-3.0-only */

#ifndef VFTP_FAKE_PROMOTER_H
#define VFTP_FAKE_PROMOTER_H

#include "platform/promoter.h"

void fake_promoter_reset(void);
PromoterPort *fake_promoter_port(void);

/* Finish the running promotion: 0 is DONE, nonzero is FAILED. */
void fake_promoter_finish(int result);
/* Make the next start fail immediately with `result`. */
void fake_promoter_fail_start(int result);

int fake_promoter_starts(void);
const char *fake_promoter_last_dir(void);

#endif
