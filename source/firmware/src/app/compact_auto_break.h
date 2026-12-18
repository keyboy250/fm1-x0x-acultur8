/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AC8_COMPACT_AUTO_BREAK_H
#define AC8_COMPACT_AUTO_BREAK_H
#include <stdint.h>
#define CAB_LANES 25u
/* Experimental in-memory representation only. No save-format/CC assignment.
 * bit7 enabled, bit6 reserved zero, bits5:4 section(0..2), bits3:0 duration(0..10).
 * Disabled lanes retain their configured section/duration. */
typedef struct {uint8_t lane[CAB_LANES];} cab_config;
void cab_defaults(cab_config *c);
int cab_set(cab_config *c,unsigned lane,unsigned enabled,unsigned section,unsigned duration);
uint32_t cab_mask(const cab_config *c,uint64_t position,uint64_t origin,int playing);
#endif
