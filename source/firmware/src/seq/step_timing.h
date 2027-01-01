/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
enum { STEP_TIMING_LIMIT=10, STEP_TIMING_CAPACITY=64 };
typedef struct { uint32_t entry[STEP_TIMING_CAPACITY]; } step_timing_bank_t;
extern step_timing_bank_t step_timing_bank;
int step_timing_get(unsigned pattern,unsigned lane,unsigned step);
int step_timing_set(unsigned pattern,unsigned lane,unsigned step,int offset);
int step_timing_valid(const step_timing_bank_t *bank);
static inline int step_timing_key_valid(unsigned p,unsigned lane,unsigned step)
{ return p<32 && lane<24 && step<128; }
