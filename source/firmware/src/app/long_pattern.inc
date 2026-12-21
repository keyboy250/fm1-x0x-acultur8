/* SPDX-License-Identifier: GPL-3.0-only */
/* 64-step prefix stays in pattern_t. A stopped edit allocates any needed tail. */
#include "../seq/long_pattern.h"

long_bank_t long_bank X0X_POOL;

static unsigned long_slot_in(const long_bank_t *bank,unsigned pattern)
{
    for(unsigned i=0;i<LONG_TAIL_SLOTS;i++)
        if(bank->owner[i]==pattern+1u)return i;
    return LONG_TAIL_SLOTS;
}

const long_tail_t *long_tail(unsigned pattern)
{
    unsigned i=long_slot_in(&long_bank,pattern);
    return i<LONG_TAIL_SLOTS?&long_bank.tail[i]:0;
}

static long_tail_t *long_acquire(unsigned pattern)
{
    unsigned i=long_slot_in(&long_bank,pattern);
    if(i<LONG_TAIL_SLOTS)return &long_bank.tail[i];
    for(i=0;i<LONG_TAIL_SLOTS;i++)if(!long_bank.owner[i]){
        long_bank.owner[i]=(uint8_t)(pattern+1u);
        return &long_bank.tail[i];
    }
    return 0;
}

/* Reclaim an empty page so a cleared pattern cannot exhaust the tail bank. */
static void long_reclaim(unsigned pattern)
{
    unsigned i=long_slot_in(&long_bank,pattern);
    if(i==LONG_TAIL_SLOTS)return;
    const uint8_t *b=(const uint8_t *)&long_bank.tail[i];
    for(unsigned j=0;j<sizeof(long_tail_t);j++)if(b[j])return;
    long_bank.owner[i]=0;
}

int long_drum_toggle(unsigned pattern,unsigned kit,unsigned voice,unsigned step)
{
    if(pattern>=NPAT || kit>=NKIT || voice>NDRUM || step<NSTEPS || step>=LONG_STEPS)return 0;
    long_tail_t *tail=long_acquire(pattern);
    if(!tail)return 0;
    sm_flip(tail->drum[kit][voice],(int)step-NSTEPS);
    long_reclaim(pattern);
    return 1;
}

int long_bass_put(unsigned pattern,unsigned part,unsigned step,bstep_t value)
{
    if(pattern>=NPAT || part>=NBASS || step<NSTEPS || step>=LONG_STEPS ||
       value.note>127 || value.flags>15 || bstep_gate(&value)>G_TIE)return 0;
    if(bstep_gate(&value)==G_REST)value=(bstep_t){0,G_REST};
    if(!value.flags && !long_tail(pattern))return 1;
    long_tail_t *tail=long_acquire(pattern);
    if(!tail)return 0;
    tail->bass[part][step-NSTEPS]=value;
    long_reclaim(pattern);
    return 1;
}

static int long_bank_valid(const long_bank_t *bank)
{
    uint32_t seen=0;
    for(unsigned p=0;p<NPAT;p++)for(unsigned t=0;t<NKIT+NBASS;t++){
        unsigned length=bank->length[p][t];
        if(length && (length<=NSTEPS || length>LONG_STEPS))return 0;
    }
    for(unsigned s=0;s<LONG_TAIL_SLOTS;s++){
        unsigned p=bank->owner[s];
        if(p>NPAT || (p && (seen&(1u<<(p-1u)))))return 0;
        if(p)seen|=1u<<(p-1u);
        else {
            const uint8_t *b=(const uint8_t *)&bank->tail[s];
            for(unsigned i=0;i<sizeof(long_tail_t);i++)if(b[i])return 0;
        }
        for(unsigned t=0;t<NBASS;t++)for(unsigned i=0;i<NSTEPS;i++){
            bstep_t step=bank->tail[s].bass[t][i];
            if(step.note>127 || step.flags>15 || bstep_gate(&step)>G_TIE)return 0;
        }
    }
    return 1;
}

int long_pattern_extended(unsigned pattern)
{
    if(long_tail(pattern))return 1;
    for(unsigned part=0;part<NKIT+NBASS;part++)
        if(long_bank.length[pattern][part])return 1;
    return 0;
}

static void long_transfer(long_tail_t *dst,const long_tail_t *src,unsigned part)
{
    if(!dst)return;
    void *target=part<NKIT?(void *)dst->drum[part]:(void *)dst->bass[part-NKIT];
    size_t bytes=part<NKIT?sizeof(dst->drum[0]):sizeof(dst->bass[0]);
    if(src){
        const void *source=part<NKIT?(const void *)src->drum[part]:(const void *)src->bass[part-NKIT];
        memcpy(target,source,bytes);
    }else memset(target,0,bytes);
}

static int long_home_paste(unsigned dst,const volatile uint8_t *active)
{
    long_tail_t *target=(long_tail_t *)long_tail(dst);
    for(unsigned part=0;!target && part<NKIT+NBASS;part++){
        if(active[part]==dst || !long_tail(active[part]))continue;
        target=long_acquire(dst);
        if(!target)return 0;
    }
    for(unsigned part=0;part<NKIT+NBASS;part++){
        unsigned from=active[part];
        if(from==dst)continue;
        long_transfer(target,long_tail(from),part);
        long_bank.length[dst][part]=long_bank.length[from][part];
    }
    long_reclaim(dst);
    return 1;
}

static void long_clear_part(unsigned pattern,unsigned part)
{
    if(part>=NKIT+NBASS)return;
    long_transfer((long_tail_t *)long_tail(pattern),0,part);
    long_reclaim(pattern);
}
