/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
typedef struct {void *ctx;int (*current)(void *,uint32_t source,uint32_t route);uint32_t source,route;} performance_route_guard;
/* Guard callback runs inside native command admission with the prior IRQ state
 * preserved. It must be bounded and non-mutating; exactly1 means valid.
 * Every other callback result refuses with -7 and token0. */
int engine_performance_submit_routed(unsigned op,unsigned index,unsigned state,uint32_t epoch,uint32_t clock,const performance_route_guard *guard,uint32_t *token);
