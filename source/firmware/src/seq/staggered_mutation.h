/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "pattern.h"
enum { SM_ENABLE,SM_PERIOD,SM_RHYTHM,SM_NOTES,SM_ORDER,SM_RESET,SM_FIELDS };
/* Two11-bit synth records and a2-bit marker in the existing24 reserved bits.
 * Zero/legacy reserved bytes mean OFF. No project layout or step is changed. */
unsigned stg_get(const pattern_t *,unsigned bass,unsigned field);
int stg_set(pattern_t *,unsigned bass,unsigned field,unsigned value);
unsigned stg_max(unsigned field);
unsigned stg_stage(const pattern_t *,unsigned bass,uint32_t elapsed_ticks);
unsigned stg_amount(unsigned index);
void stg_step(const pattern_t *,unsigned bass,unsigned step,uint32_t elapsed_ticks,bstep_t *out);
