/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "pattern.h"
/* Preview foundation only. Caller supplies the selected leaf's ancestor path
 * (composition/block/pattern/lane/module/parameter), not unrelated siblings.
 * This version changes active NOTE pitches and optionally the recorded seed.
 * It never changes gates, rhythm, settings, lock state, or hidden steps.
 * No project publication or persistent lock layout is implied by this helper. */
enum { SG_VERSION=1, SG_LEVELS=6, SG_NOTES=1, SG_SEED=2, SG_SCOPE=4 };
enum { SG_OK=0, SG_INVALID=-1, SG_EMPTY=-2, SG_LOCK_CONFLICT=-3 };
typedef struct { uint32_t fields,steps[2]; } sg_lock;
typedef struct {
    uint32_t version,seed;
    uint16_t pitch_classes;
    uint8_t low,high,length,amount,depth,reserved;
    sg_lock path[SG_LEVELS];
} sg_request;
typedef struct {
    uint32_t version,seed,conflicts[2];
    uint8_t eligible,changed,locked,skipped;
} sg_report;

static uint32_t sg_rank(uint32_t seed,unsigned index,unsigned stream){
    uint32_t x=seed^((index+1u)*0x9e3779b9u)^((stream+1u)*0x85ebca6bu);
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;
}
static int sg_preview(const bpart_t *source,const sg_request *q,bpart_t *out,sg_report *report){
    if(!source||!q||!out||!report||source==out)return SG_INVALID;
    sg_report r={SG_VERSION,0,{0,0},0,0,0,0};
    if(q->version!=SG_VERSION||!q->pitch_classes||(q->pitch_classes&~0xfffu)||
       q->low>q->high||q->high>127||q->length<1||q->length>64||q->amount>64||
       q->depth<1||q->depth>SG_LEVELS||q->reserved||source->transpose>48)return SG_INVALID;
    uint32_t fields=0,steps[2]={0,0};
    for(unsigned i=0;i<SG_LEVELS;i++){
        /* Unused path entries must be zero: caller errors cannot hide locks. */
        if(q->path[i].fields&~7u)return SG_INVALID;
        if(i>=q->depth){if(q->path[i].fields||q->path[i].steps[0]||q->path[i].steps[1])return SG_INVALID;continue;}
        fields|=q->path[i].fields;steps[0]|=q->path[i].steps[0];steps[1]|=q->path[i].steps[1];
    }
    if(fields&SG_SCOPE)fields|=SG_NOTES|SG_SEED;
    r.seed=(fields&SG_SEED)?source->gen.seed:q->seed;
    uint8_t allowed[128],eligible[64],used[64]={0};unsigned count=0,n=0;
    int transpose=(int)source->transpose-24;
    for(int raw=0;raw<128;raw++){
        int sounding=raw+transpose;
        if(sounding>=q->low&&sounding<=q->high&&(q->pitch_classes&(1u<<(sounding%12))))allowed[n++]=(uint8_t)raw;
    }
    for(unsigned i=0;i<q->length;i++){
        unsigned gate=(unsigned)bstep_gate(&source->step[i]);
        if(gate>G_TIE||source->step[i].note>127)return SG_INVALID;
        if(gate!=G_NOTE){r.skipped++;continue;}
        int fixed=(fields&SG_NOTES)||((steps[i>>5]>>(i&31))&1u);
        if(fixed){
            int sounding=(int)source->step[i].note+transpose;r.locked++;
            if(sounding<q->low||sounding>q->high||!(q->pitch_classes&(1u<<(sounding%12))))r.conflicts[i>>5]|=1u<<(i&31);
        }else{
            unsigned alternatives=0;for(unsigned j=0;j<n;j++)if(allowed[j]!=source->step[i].note)alternatives++;
            if(alternatives)eligible[count++]=(uint8_t)i;else r.skipped++;
        }
    }
    r.eligible=(uint8_t)count;
    if(r.conflicts[0]||r.conflicts[1]){*report=r;return SG_LOCK_CONFLICT;}
    if(!n){*report=r;return SG_EMPTY;}
    *out=*source;
    unsigned limit=q->amount<count?q->amount:count;
    for(unsigned k=0;k<limit;k++){
        int best=-1;uint32_t rank=0;
        for(unsigned j=0;j<count;j++)if(!used[j]){
            uint32_t next=sg_rank(r.seed,eligible[j],0);
            if(best<0||next<rank){best=(int)j;rank=next;}
        }
        used[best]=1;unsigned step=eligible[best],alternatives=0;
        for(unsigned j=0;j<n;j++)if(allowed[j]!=source->step[step].note)alternatives++;
        unsigned pick=sg_rank(r.seed,step,1)%alternatives;
        for(unsigned j=0;j<n;j++)if(allowed[j]!=source->step[step].note){if(!pick){out->step[step].note=allowed[j];break;}pick--;}
        r.changed++;
    }
    /* All locked / zero variation / no alternatives is byte-exact, incl seed. */
    if(r.changed&&!(fields&SG_SEED))out->gen.seed=r.seed;
    *report=r;return SG_OK;
}
