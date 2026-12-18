/* Private scheduling component. One owner; no publication/history/transport API. */
#pragma once
#include <stdint.h>
enum {EL_IDLE,EL_PENDING,EL_CLAIMED,EL_APPLIED,EL_FAILED,EL_CANCELLED,EL_STOPPED,EL_STALE,EL_SOURCE,EL_MISSED};
enum {EL_OK=1,EL_WAIT=0,EL_BUSY=-1,EL_ARGUMENT=-2,EL_ID=-3,EL_OVERFLOW=-4};
/* origin is the first accepted pulse of the current Start, not lifetime zero.
 * The adapter must supply a verified anchor in this transport/source context. */
typedef struct {uint64_t tick,origin;uint32_t generation,epoch,stop;uint8_t running,held,valid,retired;} el_clock;
typedef struct {uint64_t due,origin;uint32_t generation,epoch,stop,id,highwater;uint8_t state;} el_schedule;
typedef char el_schedule_40[(sizeof(el_schedule)==40)?1:-1];
static unsigned el_remainder(uint64_t tick,unsigned unit){
 uint32_t lo=(uint32_t)tick,hi=(uint32_t)(tick>>32);
 return ((hi%unit)*(unit==24?16u:64u)+lo%unit)%unit;
}
static int el_arm(el_schedule *s,const el_clock *c,uint32_t id,unsigned unit){
 if(!s||!c||!id||(unit!=24&&unit!=96)||c->tick<c->origin||c->valid!=1||c->running!=1||c->held||c->retired||c->generation==UINT32_MAX||c->epoch==UINT32_MAX||c->stop==UINT32_MAX)return EL_ARGUMENT;
 if(s->state==EL_PENDING||s->state==EL_CLAIMED)return EL_BUSY;
 if(id<=s->highwater)return EL_ID;
 unsigned delta=unit-el_remainder(c->tick-c->origin,unit);if(UINT64_MAX-c->tick<delta)return EL_OVERFLOW;
 s->due=c->tick+delta;s->origin=c->origin;s->generation=c->generation;s->epoch=c->epoch;s->stop=c->stop;s->id=s->highwater=id;s->state=EL_PENDING;return EL_OK;
}
/* Call immediately before the sequencer publishes this exact musical tick.
 * A main-loop poll that arrives late refuses; it never applies retrospectively.
 * Claim and bounded publication must share the real audio/owner boundary.
 */
static int el_take(el_schedule *s,const el_clock *c){
 if(!s||!c||c->running>1||c->held>1||c->valid>1||c->retired>1)return EL_ARGUMENT;if(s->state!=EL_PENDING)return EL_WAIT;
 if(c->stop!=s->stop||(!c->running&&!c->held)){s->state=EL_STOPPED;return EL_WAIT;}
 if(c->epoch!=s->epoch||c->origin!=s->origin){s->state=EL_STALE;return EL_WAIT;}
 if(c->generation!=s->generation||c->retired||!c->valid){s->state=EL_SOURCE;return EL_WAIT;}
 if(c->held)return EL_WAIT;
 if(c->tick<s->due)return EL_WAIT;
 if(c->tick>s->due){s->state=EL_MISSED;return EL_WAIT;}
 s->state=EL_CLAIMED;return EL_OK;
}
static int el_finish(el_schedule *s,uint32_t id,int published){
 if(published!=0&&published!=1)return EL_ARGUMENT;
 if(!s||s->state!=EL_CLAIMED||s->id!=id)return EL_ID;
 s->state=published?EL_APPLIED:EL_FAILED;return EL_OK;
}
static int el_cancel(el_schedule *s,uint32_t id){
 if(!s||s->id!=id)return EL_ID;if(s->state!=EL_PENDING)return EL_BUSY;s->state=EL_CANCELLED;return EL_OK;
}
