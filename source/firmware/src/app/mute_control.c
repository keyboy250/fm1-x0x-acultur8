/* SPDX-License-Identifier: GPL-3.0-only */
#include "mute_control.h"
#include <string.h>
static const uint16_t duration[MC_FADE_COUNT]={0,96,192,384,768};
void mc_config_defaults(mc_config *c){if(c)memset(c,0,sizeof *c);}
int mc_config_valid(const mc_config *c){
 if(!c)return 0;
 for(unsigned i=0;i<MC_LANES;i++)if(c->group[i]>MC_GROUPS || c->lane_fade[i]>=MC_FADE_COUNT)return 0;
 for(unsigned i=0;i<MC_GROUPS;i++)if(c->group_fade[i]>=MC_FADE_COUNT || c->group_launch[i]>=MC_LAUNCH_COUNT)return 0;
 return 1;
}
void mc_init(mc_state *s){
 if(!s)return;
 memset(s,0,sizeof *s);
 for(unsigned i=0;i<MC_LANES;i++)s->lane[i].from=s->lane[i].to=MC_ONE;
 for(unsigned i=0;i<MC_GROUPS;i++)s->group[i].from=s->group[i].to=MC_ONE;
}
static uint16_t value(const mc_envelope *e,uint32_t tick){
 uint32_t elapsed=tick-e->start;
 if(elapsed>UINT32_C(0x7fffffff))return e->from;
 if(!e->duration || elapsed>=e->duration)return e->to;
 int32_t delta=(int32_t)e->to-(int32_t)e->from;
 return (uint16_t)((int32_t)e->from+delta*(int32_t)elapsed/(int32_t)e->duration);
}
static void retarget(mc_envelope *e,uint16_t to,unsigned fade,uint32_t tick){
 uint16_t from=value(e,tick);
 e->start=tick;e->from=from;e->to=to;e->duration=from==to?0:duration[fade];
}
static void lane_target(mc_state *s,const mc_config *c,unsigned lane,uint32_t tick){
 uint32_t bit=UINT32_C(1)<<lane;
 uint16_t to=(s->manual_mask&bit) || (s->solo_mask && !(s->solo_mask&bit))?0:MC_ONE;
 if(to!=s->lane[lane].to)retarget(&s->lane[lane],to,c->lane_fade[lane],tick);
}
void mc_advance(mc_state *s,const mc_config *c,uint32_t tick){
 if(!s || !mc_config_valid(c))return;
 for(unsigned g=0;g<MC_GROUPS;g++)if((s->pending_group_mask&(1u<<g)) && tick-s->pending_tick[g]<=UINT32_C(0x7fffffff)){
  retarget(&s->group[g],s->desired_group_mask&(1u<<g)?0:MC_ONE,c->group_fade[g],s->pending_tick[g]);
  s->pending_group_mask&=(uint8_t)~(1u<<g);
 }
}
int mc_manual(mc_state *s,const mc_config *c,unsigned lane,unsigned muted,uint32_t tick){
 if(!s || !mc_config_valid(c) || lane>=MC_LANES || muted>1)return MC_INVALID;
 mc_advance(s,c,tick);uint32_t bit=UINT32_C(1)<<lane;
 if(!!(s->manual_mask&bit)==muted)return MC_NO_CHANGE;
 s->manual_mask=muted?s->manual_mask|bit:s->manual_mask&~bit;
 lane_target(s,c,lane,tick);return MC_CHANGED;
}
int mc_solo(mc_state *s,const mc_config *c,unsigned lane,unsigned solo,uint32_t tick){
 if(!s || !mc_config_valid(c) || lane>=MC_LANES || solo>1)return MC_INVALID;
 mc_advance(s,c,tick);uint32_t bit=UINT32_C(1)<<lane;
 if(!!(s->solo_mask&bit)==solo)return MC_NO_CHANGE;
 s->solo_mask=solo?s->solo_mask|bit:s->solo_mask&~bit;
 for(unsigned i=0;i<MC_LANES;i++)lane_target(s,c,i,tick);
 return MC_CHANGED;
}
int mc_group(mc_state *s,const mc_config *c,unsigned group,unsigned muted,uint32_t tick,uint32_t origin){
 if(!s || !mc_config_valid(c) || group>=MC_GROUPS || muted>1 || tick-origin>UINT32_C(0x7fffffff))return MC_INVALID;
 mc_advance(s,c,tick);unsigned bit=1u<<group;
 if(!!(s->desired_group_mask&bit)==muted)return MC_NO_CHANGE;
 s->desired_group_mask=(uint8_t)(muted?s->desired_group_mask|bit:s->desired_group_mask&~bit);
 uint16_t to=muted?0:MC_ONE;
 /* Reversing a pending request back to the active target cancels it. */
 if(to==s->group[group].to){s->pending_group_mask&=(uint8_t)~bit;return MC_CHANGED;}
 unsigned quantum=c->group_launch[group]==MC_NEXT_BEAT?96:c->group_launch[group]==MC_NEXT_BAR?384:0;
 unsigned phase=quantum?(tick-origin)%quantum:0;
 uint32_t start=tick+(phase?quantum-phase:0);
 if(start==tick){s->pending_group_mask&=(uint8_t)~bit;retarget(&s->group[group],to,c->group_fade[group],tick);}
 else{s->pending_tick[group]=start;s->pending_group_mask|=(uint8_t)bit;}
 return MC_CHANGED;
}
uint16_t mc_gain(const mc_state *s,const mc_config *c,unsigned lane,uint32_t tick){
 if(!s || !mc_config_valid(c) || lane>=MC_LANES)return 0;
 uint32_t gain=value(&s->lane[lane],tick);unsigned group=c->group[lane];
 if(group)gain=(gain*value(&s->group[group-1],tick)+MC_ONE/2u)/MC_ONE;
 return (uint16_t)gain;
}
static __attribute__((noinline)) uint16_t midi_envelope_value(const mc_envelope *e,uint32_t tick){return value(e,tick);}
uint32_t mc_silent_mask(const mc_state *s,const mc_config *c,uint32_t tick){
 if(!s || !mc_config_valid(c))return 0;
 uint16_t groups[MC_GROUPS];uint32_t mask=0;
 for(unsigned g=0;g<MC_GROUPS;g++){
  mc_envelope e=s->group[g];
  if((s->pending_group_mask&(1u<<g)) && tick-s->pending_tick[g]<=UINT32_C(0x7fffffff)){
   uint16_t from=midi_envelope_value(&e,s->pending_tick[g]);
   e.start=s->pending_tick[g];e.from=from;e.to=s->desired_group_mask&(1u<<g)?0:MC_ONE;
   e.duration=from==e.to?0:duration[c->group_fade[g]];
  }
  groups[g]=midi_envelope_value(&e,tick);
 }
 for(unsigned lane=0;lane<MC_LANES;lane++){
  uint32_t gain=midi_envelope_value(&s->lane[lane],tick);unsigned group=c->group[lane];
  if(group)gain=(gain*groups[group-1]+MC_ONE/2u)/MC_ONE;
  if(!gain)mask|=UINT32_C(1)<<lane;
 }
 return mask;
}
