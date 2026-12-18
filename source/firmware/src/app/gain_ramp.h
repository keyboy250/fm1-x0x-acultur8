/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AC8_GAIN_RAMP_H
#define AC8_GAIN_RAMP_H
#include <stdint.h>
typedef struct {float current,target,step;uint32_t remaining;} gr_state;
int gr_reset(gr_state *s,float gain);
/* Same target is idempotent. New target starts at the actual current value.
 * frames counts sample intervals; after exactly frames samples state==target.
 * Caller chooses any minimum anti-click duration for live Instant commands. */
int gr_target(gr_state *s,float target,uint32_t frames);
/* in==out is supported; other partial overlap is unsupported. Unity steady
 * state copies bit-exactly. This only processes an already-rendered signal. */
void gr_apply(gr_state *s,const float *in,float *out,uint32_t frames);
#endif
