/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "pattern_bank.h"
/* Main producers must serialize set/import/defaults against the audio owner.
 * Boundary/transport/pulse are audio-owner calls. No original pattern pointer. */
void le_runtime_defaults(void);
int le_runtime_get(unsigned pattern,unsigned voice,le_voice *);
int le_runtime_set(unsigned pattern,unsigned voice,const le_voice *);
int le_runtime_import(const uint8_t *,size_t);
int le_runtime_export(uint8_t *,size_t);
uint32_t le_runtime_hash(uint32_t);
void le_runtime_transport(int playing,int from_top);
void le_runtime_invalidate(unsigned pattern,unsigned voice);
void le_runtime_pulse(int playing);
int le_runtime_boundary(unsigned pattern,unsigned voice,unsigned family);
int le_runtime_preview(unsigned pattern,unsigned voice,unsigned family,le_voice_result *);
const le_voice_result *le_runtime_effective(unsigned pattern,unsigned voice);
int le_runtime_gate(unsigned pattern,unsigned voice,unsigned step,int original);

uint32_t le_runtime_revision(void);

int le_runtime_field(unsigned,unsigned,unsigned,unsigned);

int le_runtime_matches(const uint8_t *,size_t);
void le_runtime_touch(void);

/* Main callers must briefly mask the audio IRQ while copying the64-bit clock. */
uint64_t le_runtime_position(void);

const uint8_t *le_runtime_bytes(void);
