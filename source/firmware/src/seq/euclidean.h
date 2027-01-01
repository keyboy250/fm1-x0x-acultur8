/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef AC8_EUCLIDEAN_H
#define AC8_EUCLIDEAN_H
#include <stdint.h>
/* Exact right-rotated mechanical word, at most sixty-four steps. No persistent
 * state or allocation. Refusal preserves output. This does not apply a project. */
int ac8_euclidean_mask(uint32_t out[2],unsigned steps,unsigned hits,unsigned rotation);
int ac8_euclidean_mask_long(uint32_t out[4],unsigned steps,unsigned hits,unsigned rotation);
#endif
