/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "pattern.h"

enum { LONG_STEPS=128, LONG_TAIL_SLOTS=8 };
typedef struct {
    /* Voice NDRUM is the kit accent row. */
    uint32_t drum[NKIT][NDRUM+1][NSW];
    bstep_t bass[NBASS][NSTEPS];
} long_tail_t;
typedef struct {
    long_tail_t tail[LONG_TAIL_SLOTS];
    uint8_t length[NPAT][NKIT+NBASS];
    uint8_t owner[LONG_TAIL_SLOTS];  /* 1-based pattern ID; zero means free */
} long_bank_t;
typedef char long_bank_layout_check[sizeof(long_bank_t)==3720?1:-1];
extern long_bank_t long_bank;
const long_tail_t *long_tail(unsigned pattern);
long_tail_t *long_acquire(unsigned pattern);
void long_reclaim(unsigned pattern);
int long_drum_toggle(unsigned pattern,unsigned kit,unsigned voice,unsigned step);
int long_bass_put(unsigned pattern,unsigned part,unsigned step,bstep_t value);

static inline unsigned long_length(unsigned pattern,unsigned part,unsigned fallback)
{
    unsigned n=long_bank.length[pattern][part];
    return n?n:fallback;
}

static inline bstep_t long_bass_at(const bpart_t *head,unsigned pattern,unsigned part,unsigned step)
{
    if(step<NSTEPS)return head->step[step];
    const long_tail_t *tail=long_tail(pattern);
    return tail && step<LONG_STEPS?tail->bass[part][step-NSTEPS]:(bstep_t){0,G_REST};
}

static inline int long_drum_at(const dpart_t *head,unsigned pattern,unsigned kit,unsigned voice,unsigned step)
{
    if(step<NSTEPS)return sm_get(voice==NDRUM?head->accent:head->hit[voice],(int)step);
    const long_tail_t *tail=long_tail(pattern);
    return tail && step<LONG_STEPS?sm_get(tail->drum[kit][voice],(int)step-NSTEPS):0;
}

int long_pattern_extended(unsigned pattern);
