/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "scoped_notes.h"
/* Reconcile a legacy roll against its immutable source. Rhythm is retained
 * from the legacy proposal unless an ancestor locks the complete scope.
 * Locked pitch conflicts refuse atomically; generated alternatives are new
 * scale/chord-valid notes, not incoming-note octave-fold substitutions. */
static unsigned gg_fields(const sg_request *q){unsigned fields=0;for(unsigned i=0;i<6;i++)fields|=q->path[i].fields;return fields;}
#ifdef X0X_WIDER_RUNTIME_STACK
/* Private candidate may change on refusal; publication remains the caller responsibility. */
static __attribute__((noinline)) int gg_candidate_guard(const bpart_t *base,const sg_request *q,bpart_t *result){
    if(!base||!q||!result||base==result||q->version!=1||q->depth!=6||q->reserved||!q->pitch_classes||(q->pitch_classes&~0xfffu)||q->low>q->high||q->high>127||q->length<1||q->length>64||base->transpose>48)return SG_INVALID;
    unsigned fields=gg_fields(q);uint32_t steps[2]={0,0};for(unsigned i=0;i<6;i++){if(q->path[i].fields>7)return SG_INVALID;steps[0]|=q->path[i].steps[0];steps[1]|=q->path[i].steps[1];}
    uint8_t allowed[128];unsigned count=0;int trans=(int)base->transpose-24;
    for(int raw=0;raw<128;raw++){int final=raw+trans;if(final>=q->low&&final<=q->high&&(q->pitch_classes&(1u<<(final%12))))allowed[count++]=(uint8_t)raw;}
    if(!count)return SG_EMPTY;
    for(unsigned i=0;i<64;i++){
        if(i>=q->length){result->step[i]=base->step[i];continue;}
        unsigned locked=(fields&(SG_NOTES|SG_SCOPE))||((steps[i>>5]>>(i&31))&1u);
        if(locked){
            int final=(int)base->step[i].note+trans;
            if(bstep_gate(&base->step[i])==G_NOTE||bstep_gate(&result->step[i])==G_NOTE){if(base->step[i].note>127||final<q->low||final>q->high||!(q->pitch_classes&(1u<<(final%12))))return SG_LOCK_CONFLICT;}
            result->step[i].note=base->step[i].note;
        }else if(bstep_gate(&result->step[i])==G_NOTE){
            int final=(int)result->step[i].note+trans;
            if(result->step[i].note>127||final<q->low||final>q->high||!(q->pitch_classes&(1u<<(final%12))))result->step[i].note=allowed[sg_rank(q->seed,i,2)%count];
        }
    }
    if(fields&SG_SCOPE){*result=*base;return SG_OK;}
    if(fields&SG_SEED)result->gen.seed=base->gen.seed;
    return SG_OK;
}
static int gg_guard(const bpart_t *base,const sg_request *q,const bpart_t *proposal,bpart_t *out){
 if(!base||!q||!proposal||!out||base==out)return SG_INVALID;
 bpart_t result=*proposal;int rc=gg_candidate_guard(base,q,&result);
 if(rc==SG_OK)*out=result;return rc;
}
#else
static int gg_guard(const bpart_t *base,const sg_request *q,const bpart_t *proposal,bpart_t *out){
    if(!base||!q||!proposal||!out||base==out||q->version!=1||q->depth!=6||q->reserved||!q->pitch_classes||(q->pitch_classes&~0xfffu)||q->low>q->high||q->high>127||q->length<1||q->length>64||base->transpose>48)return SG_INVALID;
    unsigned fields=gg_fields(q);uint32_t steps[2]={0,0};for(unsigned i=0;i<6;i++){if(q->path[i].fields>7)return SG_INVALID;steps[0]|=q->path[i].steps[0];steps[1]|=q->path[i].steps[1];}
    bpart_t result=*proposal;uint8_t allowed[128];unsigned count=0;int trans=(int)base->transpose-24;
    for(int raw=0;raw<128;raw++){int final=raw+trans;if(final>=q->low&&final<=q->high&&(q->pitch_classes&(1u<<(final%12))))allowed[count++]=(uint8_t)raw;}
    if(!count)return SG_EMPTY;
    for(unsigned i=0;i<64;i++){
        if(i>=q->length){result.step[i]=base->step[i];continue;}
        unsigned locked=(fields&(SG_NOTES|SG_SCOPE))||((steps[i>>5]>>(i&31))&1u);
        if(locked){
            int final=(int)base->step[i].note+trans;
            if(bstep_gate(&base->step[i])==G_NOTE||bstep_gate(&result.step[i])==G_NOTE){if(base->step[i].note>127||final<q->low||final>q->high||!(q->pitch_classes&(1u<<(final%12))))return SG_LOCK_CONFLICT;}
            result.step[i].note=base->step[i].note;
        }else if(bstep_gate(&result.step[i])==G_NOTE){
            int final=(int)result.step[i].note+trans;
            if(result.step[i].note>127||final<q->low||final>q->high||!(q->pitch_classes&(1u<<(final%12))))result.step[i].note=allowed[sg_rank(q->seed,i,2)%count];
        }
    }
    if(fields&SG_SCOPE){*out=*base;return SG_OK;}
    if(fields&SG_SEED)result.gen.seed=base->gen.seed;
    *out=result;return SG_OK;
}
#endif
