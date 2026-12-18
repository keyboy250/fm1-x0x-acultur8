/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Private read-only command55/op3. Existing op2 and all admission enums stay unchanged. */
#define FIRST_REJECT_PROTOCOL ((1u<<16)|1u)
#define FIRST_REJECT_WORDS 9u
enum {
 FR_NONE,FR_TIMESTAMP,FR_ROUTE,FR_COUNT,FR_OVERBATCH,FR_DISCONNECTED,
 FR_REFERENCE_COUNT,FR_REFERENCE_AGE,FR_BOOTSTRAP_COUNT,
 FR_BOOTSTRAP_INTERVAL,FR_BOOTSTRAP_AGE,FR_KERNEL,FR_ZERO_FRAMES,
 FR_CLAIM_CONTEXT,FR_CLAIM_COUNT
};
enum {FR_VALID=1u,FR_HAS_EDGE=2u,FR_CONNECTED=4u,FR_ROUTE_MATCH=8u,
      FR_GENERATION_MATCH=16u,FR_EPOCH_MATCH=32u,FR_SOURCE_MATCH=64u};
/* stage/status/index, recorded/pending counts, delta, period, age, since-last,
 * observed route, expected route, validity/context flags. Native24MHz ticks. */
extern uint32_t seq_first_reject_detail[FIRST_REJECT_WORDS];
