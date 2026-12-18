/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define INPUT_EVENT_CAP 64u
#define INPUT_EVENT_WHITE 0x5ad5ad5u
enum { INPUT_EVENT_OVERFLOW=1u,INPUT_EVENT_CONTEXT=2u };
typedef struct {uint32_t ms,generation;uint8_t key,down;uint16_t reserved;} input_event_t;
typedef struct {
 input_event_t event[INPUT_EVENT_CAP];
 uint32_t w,r,end,owner[4],invalid,batch_valid,batch_lost;
} input_event_queue_t;
static int input_event_owner_same(const volatile uint32_t *a,const uint32_t *b){uint32_t diff=0;for(unsigned i=0;i<4;i++)diff|=a[i]^b[i];return !diff;}
/* Main only, producer excluded. Reset consumes old slots without moving producer w. */
static void input_events_retire(volatile input_event_queue_t *q){q->r=q->end=q->w;q->invalid=q->batch_valid=q->batch_lost=0;}
static void input_events_reset(volatile input_event_queue_t *q){q->w=q->r=q->end=q->invalid=q->batch_valid=q->batch_lost=0;}
/* Producer never moves r. A future invalidation does not revoke an already leased batch. */
static void input_events_invalidate(volatile input_event_queue_t *q,unsigned reason){
 q->invalid|=reason;
}
static int input_events_push(volatile input_event_queue_t *q,unsigned key,int down,uint32_t ms,uint32_t generation,const uint32_t owner[4],int eligible){
 if(key>=27u||!generation)return 0;
 if(!(INPUT_EVENT_WHITE&(1u<<key))||!eligible){input_events_invalidate(q,INPUT_EVENT_CONTEXT);return 0;}
 if(q->invalid)return 0;
 if(q->w!=q->r&&!input_event_owner_same(q->owner,owner)){input_events_invalidate(q,INPUT_EVENT_CONTEXT);return 0;}
 if(q->w-q->r==INPUT_EVENT_CAP){input_events_invalidate(q,INPUT_EVENT_OVERFLOW);return 0;}
 if(q->w==q->r)for(unsigned i=0;i<4;i++)q->owner[i]=owner[i];
 volatile input_event_t *e=&q->event[q->w&(INPUT_EVENT_CAP-1u)];e->ms=ms;e->generation=generation;e->key=(uint8_t)key;e->down=(uint8_t)!!down;e->reserved=0;
 __asm__ volatile("" ::: "memory");q->w++;return 1;
}
/* Owner stays immutable while r < end <= w: producer can replace it only
 * when w == r, after every leased packet has been copied out. No duplicate
 * batch-owner array is required. Held keys/boundary use one saved IRQ gate. */
static void input_events_snapshot(volatile input_event_queue_t *q,const uint32_t owner[4],int eligible){
 unsigned bad=q->invalid;
 if(q->r!=q->w&&(!eligible||!input_event_owner_same(q->owner,owner)))bad|=INPUT_EVENT_CONTEXT;
 q->end=q->w;q->batch_lost=bad;
 if(bad){q->r=q->end;q->invalid=q->batch_valid=0;return;}
 q->batch_valid=!!eligible;
}
static int input_events_take(volatile input_event_queue_t *q,input_event_t *out,const uint32_t owner[4],int eligible){
 if(!q->batch_valid||q->r==q->end)return 0;
 if(!eligible||!input_event_owner_same(q->owner,owner)){input_events_retire(q);return 0;}
 *out=q->event[q->r&(INPUT_EVENT_CAP-1u)];q->r++;return 1;
}
