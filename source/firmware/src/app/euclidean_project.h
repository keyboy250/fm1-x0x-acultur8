/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AC8_EUCLIDEAN_PROJECT_H
#define AC8_EUCLIDEAN_PROJECT_H
#include <stdint.h>
#include "performance_admission.h"
typedef struct {uint8_t length,hits,changed,protected_cells,ties,exact;} ac8_euclidean_result;
int ui_euclidean_apply(unsigned pattern,unsigned block,unsigned lane,unsigned hits,unsigned rotation,ac8_euclidean_result *result);
/* Private ABI1 main-thread interface; no editor command or public CC assigned.
 * Witnesses are optimistic context guards, not boot identity/authentication. */
#define AC8_EUCLIDEAN_ABI 1u
#define AC8_EUCLIDEAN_STALE (-8)
typedef struct {uint8_t version,pattern,block,lane,steps,hits,rotation,reserved;} ac8_euclidean_request;
typedef struct {uint32_t project,revision,epoch,queue,recipe;} ac8_euclidean_witness;
typedef struct {uint8_t version;ac8_euclidean_result result;uint8_t reserved;uint32_t requested[2],effective[2];} ac8_euclidean_state;
typedef char ac8_euclidean_abi_sizes[(sizeof(ac8_euclidean_request)==8&&sizeof(ac8_euclidean_witness)==20&&sizeof(ac8_euclidean_state)==24)?1:-1];
int ui_euclidean_preview(const ac8_euclidean_request *request,ac8_euclidean_state *state,ac8_euclidean_witness *witness);
int ui_euclidean_apply_guarded(const ac8_euclidean_request *request,const ac8_euclidean_witness *expected,ac8_euclidean_state *state);
#define AC8_EUCLIDEAN_ROUTE (-9)
int ui_euclidean_apply_routed(const ac8_euclidean_request *request,const ac8_euclidean_witness *expected,ac8_euclidean_state *state,const performance_route_guard *route);

/* Compact private whole-group ABI. Recipes are sorted by lane; unused entries
 * must be zero. Witness binds every recipe byte, not a lossy recipe hash.
 * Main-context only; no public transport or automatic retry is assigned. */
typedef struct {uint8_t lane,steps,hits,rotation;} ac8_euclidean_group_lane;
typedef struct {uint8_t version,pattern,block,count;ac8_euclidean_group_lane lane[25];} ac8_euclidean_group_request;
typedef struct {uint32_t project,revision,epoch,queue;ac8_euclidean_group_request recipe;} ac8_euclidean_group_witness;
typedef struct {uint32_t version,count,changed;ac8_euclidean_state lane[25];} ac8_euclidean_group_state;
typedef char ac8_euclidean_group_sizes[(sizeof(ac8_euclidean_group_request)==104&&sizeof(ac8_euclidean_group_witness)==120&&sizeof(ac8_euclidean_group_state)==612)?1:-1];
int ui_euclidean_group_preview(const ac8_euclidean_group_request *,ac8_euclidean_group_state *,ac8_euclidean_group_witness *);
int ui_euclidean_group_apply(const ac8_euclidean_group_request *,const ac8_euclidean_group_witness *,ac8_euclidean_group_state *);
int ui_euclidean_group_routed(const ac8_euclidean_group_request *,const ac8_euclidean_group_witness *,ac8_euclidean_group_state *,const performance_route_guard *);

#endif
