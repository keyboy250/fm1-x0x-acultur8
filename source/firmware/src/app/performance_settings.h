/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mute_control.h"
#define PCS_HISTORY 4u
enum {PCS_OK=0,PCS_INVALID=-1,PCS_STALE=-2,PCS_BUSY=-3,PCS_EXHAUSTED=-4,PCS_EMPTY=-5};
typedef struct {uint32_t version,epoch,undo_count,redo_count,changed_since_reset;} performance_config_info;
int engine_performance_config_read(mc_config *out,performance_config_info *info);
/* Stopped, drained, stable internal clock and settled envelopes only. Intent
 * masks are preserved. Changed membership ramps for at least88 samples on run. */
int engine_performance_config_apply(const mc_config *config,uint32_t epoch,uint32_t clock);
int engine_performance_config_undo(uint32_t epoch,uint32_t clock);
int engine_performance_config_redo(uint32_t epoch,uint32_t clock);

int engine_performance_enable(unsigned enabled,uint32_t epoch,uint32_t clock);

#ifdef X0X_NAMED_GROUPS
#include "group_names.h"
int engine_performance_group_names_read(group_names_readback *out);
int engine_performance_group_name_set(unsigned group,const uint8_t value[GN_WIDTH],uint32_t epoch,uint32_t clock);
#endif
