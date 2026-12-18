/* Offline reference policy, not production firmware or a wire/storage ABI. */
#pragma once
#include <stdint.h>
enum { STAMP_BATCH_MAX = 4 };
typedef struct {
 uint32_t last,period,generation,epoch,route,source;
 uint32_t last_interval,prior_period,half_seed;
 uint8_t acquiring,needs_short,startup_short;
} stamp_state;
typedef struct {uint32_t arrival,generation,epoch,source;} stamp_edge;
typedef struct {uint32_t logical_ticks,latest_age,latest_arrival;
#ifdef X0X_FIRST_REJECT_DETAIL
 uint32_t reject_index,reject_delta,reject_period,reject_age,reject_since;
#endif
} stamp_decision;
enum {STAMP_OK=0,STAMP_HOLD=1,STAMP_COUNT=2,STAMP_CONTEXT=3,STAMP_REFERENCE=4,STAMP_STALE=5,STAMP_AMBIGUOUS=6,STAMP_INTERVAL=7};
int clock_stamp_admit(stamp_state *,const stamp_edge *,unsigned,uint32_t now,uint32_t route,unsigned running,stamp_decision *);
