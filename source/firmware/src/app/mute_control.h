/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AC8_MUTE_CONTROL_H
#define AC8_MUTE_CONTROL_H
#include <stdint.h>
#define MC_LANES 25u
#define MC_GROUPS 4u
#define MC_ONE 32768u
#define MC_MASK UINT32_C(0x01ffffff)
enum { MC_INSTANT, MC_QUARTER_NOTE, MC_HALF_NOTE, MC_ONE_BAR, MC_TWO_BARS, MC_FADE_COUNT };
enum { MC_NOW, MC_NEXT_BEAT, MC_NEXT_BAR, MC_LAUNCH_COUNT };
enum { MC_INVALID=-1, MC_NO_CHANGE=0, MC_CHANGED=1 };
/* Membership:0=none,1..4=one group per sound. Configure while stopped.
 * A beat is a quarter note:96 ticks; a bar is4 beats. No storage/CC assignment. */
typedef struct {
 uint8_t group[MC_LANES], lane_fade[MC_LANES];
 uint8_t group_fade[MC_GROUPS], group_launch[MC_GROUPS];
} mc_config;
typedef struct {uint32_t start;uint16_t duration,from,to;} mc_envelope;
typedef struct {
 mc_envelope lane[MC_LANES],group[MC_GROUPS];
 uint32_t pending_tick[MC_GROUPS],manual_mask,solo_mask;
 uint8_t desired_group_mask,pending_group_mask;
} mc_state;
void mc_config_defaults(mc_config *c);
int mc_config_valid(const mc_config *c);
void mc_init(mc_state *s);
int mc_manual(mc_state *s,const mc_config *c,unsigned lane,unsigned muted,uint32_t tick);
int mc_solo(mc_state *s,const mc_config *c,unsigned lane,unsigned solo,uint32_t tick);
int mc_group(mc_state *s,const mc_config *c,unsigned group,unsigned muted,uint32_t tick,uint32_t origin);
/* Advance once at the control boundary before evaluating any lane gains.
 * Scheduled group replacement samples the old envelope at its exact launch
 * tick, even when the caller arrives late. Old fades continue before launch. */
void mc_advance(mc_state *s,const mc_config *c,uint32_t tick);
uint16_t mc_gain(const mc_state *s,const mc_config *c,unsigned lane,uint32_t tick);
/* Pure MIDI look-ahead: project scheduled group launches without consuming
 * the audio owner's pending bits or envelope. Gate only quantized zero gain;
 * pass original note velocity while any gain remains. */
uint32_t mc_silent_mask(const mc_state *s,const mc_config *c,uint32_t tick);
/* Integer musical ticks, not a complete sample-rate gain smoother. Caller must
 * interpolate the final audio gain. Counters/origins must be rebased together
 * before the32-bit timeline ambiguity horizon (2^31 ticks). No transport/note/
 * pattern, MIDI output, dirty-state, saved-project or automatic-break mutation. */
#endif
