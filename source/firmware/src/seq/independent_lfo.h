/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
enum {LE_HITS,LE_LENGTH,LE_ROTATION,LE_RATE,LE_PARAMETERS};
enum {LE_SQUARE,LE_SAW,LE_STEPPED,LE_SINE,LE_TRIANGLE,LE_ROUNDED};
typedef struct {uint8_t enabled,shape,period,phase,low,high,levels;} le_lfo;
typedef struct {uint8_t enabled,base[4];le_lfo lfo[4];} le_voice;
#define LE_MAX_STEPS 128u
typedef struct {uint32_t words[4];uint8_t hits,length,rotation,rate,enabled,clamped,reserved[2];} le_voice_result;
/* Four independent oscillators; caller supplies transport-owned musical ticks.
 * Period1..64 means bars;65..68 means half/quarter/eighth/sixteenth bar.
 * RATE low/high are positions in an explicitly supplied allowed-division list.
 * Disabled RATE preserves the original raw rate ID, even outside that list.
 * Pure prototype: no scheduling, project/storage writes, notes or allocation. */
int le_voice_prepare(le_voice_result *,const le_voice *,uint64_t,uint32_t,const uint8_t *,unsigned);

/* Shared normalized waveform/phase for playback and non-mutating displays. */
unsigned le_lfo_wave(unsigned shape,unsigned levels,unsigned phase);
unsigned le_lfo_phase(const le_lfo *,uint64_t ticks,uint32_t bar_ticks);
