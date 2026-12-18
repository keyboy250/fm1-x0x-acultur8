/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "performance_admission.h"
/* Private host/native API only: no MIDI address or wire format assigned. */
#define PR_SLOTS 16u
#define PR_VERSION 1u
enum {PR_QUEUED=1,PR_CHANGED,PR_NO_CHANGE,PR_STALE,PR_HELD,PR_UNAVAILABLE,PR_INVALID,PR_FULL,PR_UNSUPPORTED};
typedef struct {uint32_t token,status,op,index,state,epoch,clock,tick;} performance_result;
typedef struct {
 uint32_t version,enabled,playing,held,current_causes,latched_causes,tick,epoch;
 uint32_t clock,run_epoch,manual_mask,solo_mask,desired_groups,pending_groups,queue_words,last_token;
} performance_readback;
/* Submit:1 queued,0 full,-1 invalid,-2 unavailable,-3 boundary/held,
 * -4 token exhaustion,-5 unsupported seek. Non-NULL token is required.
 * Every non-exhausted attempt gets a token, including immediate refusals.
 * Tokens never wrap/reuse during this process lifetime, including engine reload. */
int engine_performance_submit(unsigned op,unsigned index,unsigned state,uint32_t *token);
/* Query:0 found,1 never-issued token,2 expired/evicted,-1 invalid.
 * Sixteen latest attempts retained; eviction never cancels a queued command.
 * CHANGED acknowledges intent/quantized scheduling, not a completed fade. */
int engine_performance_result(uint32_t token,performance_result *out);
int engine_performance_readback(performance_readback *out);

/* Atomic expected-context admission. -6 means stale context with token0. */
int engine_performance_submit_guarded(unsigned op,unsigned index,unsigned state,uint32_t expected_epoch,uint32_t expected_clock,uint32_t *token);

#ifdef X0X_PERFORMANCE_MOTION_READBACK
/* ABI1 additive snapshot, 24 active parts. Applied gains are renderer endpoints,
 * not MIDI velocity or predicted target gains. Tick/fraction share the captured
 * bridge endpoint. Launch ticks are meaningful only where state.pending_groups
 * is set, including a valid scheduled tick0. Applied clock0 means unobserved.
 * Motion includes unfinished lane/group controller envelopes or renderer ramps;
 * a pending future launch is reported separately. No wall-clock/DAW claim.
 * Returns0, -1 NULL or -2 unapplied configuration; refusal leaves out unchanged.
 * Read-only caller-owned storage; no CC or physical wire assignment. */
#define PMR_VERSION 1u
#define PMR_PARTS 24u
typedef struct {
 uint32_t version,bytes;
 performance_readback state;
 uint32_t applied_clock,applied_run_epoch;
 float fraction;
 uint32_t moving_mask;
 float gain[PMR_PARTS];
 uint32_t launch_tick[4];
} performance_motion_readback;
typedef char performance_motion_size[(sizeof(performance_motion_readback)==200)?1:-1];
int engine_performance_motion_readback(performance_motion_readback *out);
#endif

#ifdef X0X_PERFORMANCE_MOTION_WIRE
/* Internal wire helper. Caller holds plat_control_enter through route/context
 * validation and reply construction. Tick progression does not retire a frozen
 * snapshot; configuration, clock generation and run identity changes do. */
int engine_performance_motion_context_locked(const performance_readback *state);
#endif
