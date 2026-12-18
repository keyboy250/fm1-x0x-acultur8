/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "compact_auto_break.h"
/* Local API1; independent 24-part settings, reserved lane24 must be zero.
 * No CC or saved-project format is allocated by this interface. */
typedef struct {
 uint32_t version,epoch,clock,undo_count,redo_count;
 uint32_t enabled_mask,active_mask,playing,held,position_lo,position_hi;
 cab_config config;
} auto_break_readback;
int engine_auto_break_read(auto_break_readback *out);
int engine_auto_break_set(unsigned lane,unsigned enabled,unsigned section,unsigned duration,uint32_t epoch,uint32_t clock);
int engine_auto_break_undo(uint32_t epoch,uint32_t clock);
int engine_auto_break_redo(uint32_t epoch,uint32_t clock);
