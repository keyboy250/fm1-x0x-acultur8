/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mute_control.h"
#include "gain_ramp.h"
#ifdef X0X_AUTO_BREAK_PROTOTYPE
#include "auto_break_owner.h"
#endif
#include "../seq/sequencer.h"
typedef struct {

#ifdef X0X_AUTO_BREAK_PROTOTYPE
 cao_state automatic;
 uint32_t automatic_rebase;
#endif
 mc_config config;mc_state controls;gr_state audio[2];gr_state drum[22],drum_block[22];
 uint32_t hold_reasons;
 uint64_t origin,last_pulse;
 uint32_t period,tick,run_epoch,resume_tick,clock_generation;float fraction,resume_fraction;
 uint8_t enabled,was_playing,clock_seen,clock_held,config_rebase;
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
 uint8_t external_reference;
#endif
#ifdef PB_TEST_TRACE
 double pre_energy[2],post_energy[2];
#endif
} pb_state;
/* Experimental audio-owner API. Mutate only while stopped/drained or directly
 * on the audio owner between render calls. No main/ISR mailbox is implied. */
void pb_init(pb_state *p);
void pb_prepare(pb_state *p,const seq_t *seq,uint32_t frames);
void pb_apply(pb_state *p,unsigned synth,float *samples,uint32_t frames);

/* External-clock motion is opt-in under X0X_PERFORMANCE_EXTERNAL_CLOCK.
 * A measured interval and accepted clock tick are required; faults latch until
 * a new stable Start/Continue. Reference acquisition preserves that new run. */
int pb_clock_blocked(const pb_state *p,const seq_t *s);

enum {PB_HOLD_EXTERNAL=1,PB_HOLD_PENDING=2,PB_HOLD_RETIRED=4,PB_HOLD_LOST=8,PB_HOLD_TRANSITION=16,PB_HOLD_GENERATION=32,PB_HOLD_POSITION=64};
uint32_t pb_hold_causes(const pb_state *p,const seq_t *s);

#ifdef X0X_AUTO_BREAK_PROTOTYPE
/* Accepted audio-owned Stop witness, including coalesced Stop/Continue. */
void pb_automatic_stop(pb_state *p,const seq_t *seq);
#endif
