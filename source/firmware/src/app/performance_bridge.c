#ifdef X0X_SYNTH_FADE_PROTOTYPE
/* SPDX-License-Identifier: GPL-3.0-only */
#include "performance_bridge.h"
#include <string.h>
void pb_init(pb_state *p){
 memset(p,0,sizeof *p);mc_config_defaults(&p->config);mc_init(&p->controls);
 for(unsigned b=0;b<2;b++)gr_reset(&p->audio[b],1.0f);
 for(unsigned v=0;v<22;v++){gr_reset(&p->drum[v],1.0f);p->drum_block[v]=p->drum[v];}
}
static float musical_gain(const pb_state *p,unsigned lane,uint32_t tick,float fraction){

#ifdef X0X_AUTO_BREAK_PROTOTYPE
 if(p->automatic.mask&(UINT32_C(1)<<lane))return 0;
#endif
 float a=(float)mc_gain(&p->controls,&p->config,lane,tick);
 float b=(float)mc_gain(&p->controls,&p->config,lane,tick+1u);
 return (a+(b-a)*fraction)*(1.0f/MC_ONE);
}
/* Rebase all controller timestamps together. Unsigned subtraction preserves
 * elapsed time and queued delay across zero; no mute/solo intent is changed.
 * Performance envelopes survive a pattern restart, including fractional phase. */
static void restart_timeline(pb_state *p){
 uint32_t old=p->tick;
 for(unsigned i=0;i<MC_LANES;i++)p->controls.lane[i].start-=old;
 for(unsigned i=0;i<MC_GROUPS;i++){
  p->controls.group[i].start-=old;
  if(p->controls.pending_group_mask&(1u<<i))p->controls.pending_tick[i]-=old;
 }
 p->tick=0;
}
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
static int external_wait(const seq_t *s){
 return s->ext && (!s->ext_period || !(s->clock.flags&CLOCK_TICK_VALID) || s->clock.age>timing_rate_get()/2u);
}
#else
#define external_wait(s) ((s)->ext)
#endif
static int clock_unstable(const seq_t *s){
 return external_wait(s) || s->clock.pending || (s->clock.flags&CLOCK_RETIRED) || s->clock.state==CLOCK_LOST || s->clock.state==CLOCK_TRANSITION;
}
uint32_t pb_hold_causes(const pb_state *p,const seq_t *s){
 uint32_t c=0;
 if(external_wait(s))c|=PB_HOLD_EXTERNAL;
 if(s->clock.pending)c|=PB_HOLD_PENDING;
 if(s->clock.flags&CLOCK_RETIRED)c|=PB_HOLD_RETIRED;
 if(s->clock.state==CLOCK_LOST)c|=PB_HOLD_LOST;
 if(s->clock.state==CLOCK_TRANSITION)c|=PB_HOLD_TRANSITION;
 if(p->clock_seen && p->clock_generation!=s->clock.generation)c|=PB_HOLD_GENERATION;
 /* Internal clock events split render slices: a normal slice sees zero or
  * one new24PPQN pulse. Accepted START/CONTINUE explicitly rebases position.
  * Position cues do not alter this monotonic clock and preserve fades. */
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
 if(s->playing && p->clock_seen && !p->clock_held && s->fade_run_epoch==p->run_epoch){
#else
 if(p->clock_seen && !p->clock_held && !(s->playing && s->fade_run_epoch!=p->run_epoch)){
#endif
  uint64_t pulse=((uint64_t)s->clock.tick_hi<<32)|s->clock.tick_lo;
  if(pulse<p->last_pulse || pulse-p->last_pulse>1u)c|=PB_HOLD_POSITION;
 }
 return c;
}
int pb_clock_blocked(const pb_state *p,const seq_t *s){return p->clock_held || pb_hold_causes(p,s)!=0;}
#ifdef X0X_AUTO_BREAK_PROTOTYPE
void pb_automatic_stop(pb_state *p,const seq_t *s){
 if(!p->enabled)return;
 uint64_t pulse=((uint64_t)s->clock.tick_hi<<32)|s->clock.tick_lo;
 /* A held/untrusted clock may not add a final pulse to section phase. */
 if(pb_clock_blocked(p,s))p->automatic.was_playing=0;
 p->automatic_rebase|=cao_step(&p->automatic,pulse,s->fade_run_epoch,0,0);
}
#endif
void pb_prepare(pb_state *p,const seq_t *s,uint32_t frames){
 if(!p->enabled)return;
 uint64_t pulse=((uint64_t)s->clock.tick_hi<<32)|s->clock.tick_lo;
 int first_observation=!p->clock_seen;
 int fresh_run=s->playing && s->fade_run_epoch!=p->run_epoch;
 int unstable=clock_unstable(s);
 uint32_t causes=pb_hold_causes(p,s);
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
 if(p->external_reference && pulse-p->origin>1u){causes|=PB_HOLD_POSITION;unstable=1;}
#endif
 if(causes){p->clock_held=1;p->hold_reasons|=causes;}
 p->clock_generation=s->clock.generation;p->clock_seen=1;
 if(first_observation){p->last_pulse=pulse;p->period=0;}
 /* Clearing a fault alone cannot advance an old envelope. An accepted new
  * Start/Continue on a stable internal clock must explicitly release it. */
 if(p->clock_held && fresh_run && !unstable){p->clock_held=0;p->hold_reasons=0;}
 if(p->clock_held){
  for(unsigned b=0;b<2;b++)gr_reset(&p->audio[b],p->audio[b].current);
  for(unsigned v=0;v<22;v++){gr_reset(&p->drum[v],p->drum[v].current);p->drum_block[v]=p->drum[v];}
  p->was_playing=0;
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
  /* A just-accepted Start/Continue may precede the first measured interval.
   * Keep that run pending through reference acquisition only. Other faults
   * still consume the run and require a new stable transport acceptance. */
  if(fresh_run && external_wait(s) && !(causes&~(PB_HOLD_EXTERNAL|PB_HOLD_GENERATION))){
   if(!p->external_reference && (s->clock.flags&CLOCK_TICK_VALID) && !s->clock.age){p->origin=pulse;p->external_reference=1;}
  }else{
   p->run_epoch=s->fade_run_epoch;
   p->external_reference=0;
  }
#else
  p->run_epoch=s->fade_run_epoch;
#endif
  return;
 }
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 int automatic_resume=s->playing && (fresh_run || !p->was_playing);
 /* Keep a partially consumed automatic ramp across Stop. Clear its marker
  * only after it settles during uninterrupted playback. Peers are unaffected. */
 if(s->playing && !automatic_resume)for(unsigned lane=0;lane<24;lane++){
  const gr_state *gain=lane<22?&p->drum[lane]:&p->audio[lane-22];
  if(!gain->remaining)p->automatic_rebase&=~(UINT32_C(1)<<lane);
 }
#endif
 if(s->playing && (s->fade_run_epoch!=p->run_epoch || !p->was_playing)){
  p->run_epoch=s->fade_run_epoch;
  if(s->fade_from_top)restart_timeline(p);
  p->resume_tick=p->tick;
  p->resume_fraction=p->fraction;
#if defined(X0X_PERFORMANCE_EXTERNAL_CLOCK) && X0X_PERFORMANCE_EXTERNAL_CLOCK
  if(!p->external_reference)p->origin=pulse;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
  else p->automatic_rebase|=cao_step(&p->automatic,p->origin,s->fade_run_epoch,1,s->fade_from_top);
#endif
  p->external_reference=0;
#else
  p->origin=pulse;
#endif
  p->last_pulse=pulse;p->period=0;
 }

#ifdef X0X_AUTO_BREAK_PROTOTYPE
 uint32_t automatic_changed=cao_step(&p->automatic,pulse,s->fade_run_epoch,s->playing,s->fade_from_top);
 p->automatic_rebase|=automatic_changed;
 if(automatic_resume)automatic_changed|=p->automatic_rebase;
#endif
 /* Freeze the rendered endpoint, including a partially completed ramp. */
 if(!s->playing){
  for(unsigned b=0;b<2;b++)gr_reset(&p->audio[b],p->audio[b].current);
  for(unsigned v=0;v<22;v++){gr_reset(&p->drum[v],p->drum[v].current);p->drum_block[v]=p->drum[v];}
  p->was_playing=0;return;
 }
 p->was_playing=s->playing;
 uint32_t end_tick=p->tick;float end_fraction=p->fraction;
 if(s->playing){
  if(!p->period || pulse!=p->last_pulse){p->period=s->ext?s->ext_period:seq_step_q8(s,RATE_16)/6u;p->last_pulse=pulse;}
  uint32_t period=p->period?p->period:1;
  uint32_t elapsed=s->ext?(s->ext_since>period/256u?period:s->ext_since<<8):period>s->clk_to_next?period-s->clk_to_next:0;
  float phase=(float)elapsed*(4.0f/(float)period);
  if(phase>4.0f)phase=4.0f;
  uint32_t whole=(uint32_t)phase,base=(uint32_t)((pulse-p->origin)*4u);
  phase+=p->resume_fraction;whole=(uint32_t)phase;
  p->tick=p->resume_tick+base+whole;p->fraction=phase-(float)whole;
  phase=((float)elapsed+(float)frames*256.0f)*(4.0f/(float)period);
  if(phase>4.0f)phase=4.0f;
  phase+=p->resume_fraction;whole=(uint32_t)phase;end_tick=p->resume_tick+base+whole;end_fraction=phase-(float)whole;
 }
 mc_advance(&p->controls,&p->config,p->tick);
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 for(unsigned lane=0;lane<24;lane++){
  unsigned group=p->config.group[lane];const mc_envelope *manual=&p->controls.lane[lane];
  gr_state *gain=lane<22?&p->drum[lane]:&p->audio[lane-22];
  int instant=(!manual->duration && manual->from!=manual->to) || (automatic_changed&(UINT32_C(1)<<lane));
  if(group){const mc_envelope *g=&p->controls.group[group-1];instant|=!g->duration && g->from!=g->to;}
  gr_target(gain,musical_gain(p,lane,end_tick,end_fraction),(instant || p->config_rebase)?88u:frames);
  if(lane<22){
   p->drum_block[lane]=*gain;
   if(gain->remaining){
    if(frames>=gain->remaining)gr_reset(gain,gain->target);
    else{gain->remaining-=frames;gain->current=gain->target-gain->step*(float)gain->remaining;
     if(gain->current<0)gain->current=0;else if(gain->current>1)gain->current=1;}
   }
  }
 }
#else
 for(unsigned b=0;b<2;b++){
  unsigned lane=22+b,g=p->config.group[lane];
  const mc_envelope *manual=&p->controls.lane[lane];
  int instant=!manual->duration && manual->from!=manual->to;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
  instant|=(automatic_changed&(UINT32_C(1)<<lane))!=0;
#endif
  if(g){const mc_envelope *group=&p->controls.group[g-1];instant|=!group->duration && group->from!=group->to;}
  gr_target(&p->audio[b],musical_gain(p,lane,end_tick,end_fraction),(instant || p->config_rebase)?88u:frames);
 }
 for(unsigned v=0;v<22;v++){
  const mc_envelope *manual=&p->controls.lane[v];unsigned g=p->config.group[v];
  int instant=!manual->duration && manual->from!=manual->to;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
  instant|=(automatic_changed&(UINT32_C(1)<<v))!=0;
#endif
  if(g){const mc_envelope *group=&p->controls.group[g-1];instant|=!group->duration && group->from!=group->to;}
  gr_target(&p->drum[v],musical_gain(p,v,end_tick,end_fraction),(instant || p->config_rebase)?88u:frames);
  p->drum_block[v]=p->drum[v];
  /* Advance the envelope once per block, even when the voice is silent.
   * Rendering reads an immutable snapshot; it cannot consume the ramp twice. */
  if(p->drum[v].remaining){
   if(frames>=p->drum[v].remaining)gr_reset(&p->drum[v],p->drum[v].target);
   else{p->drum[v].remaining-=frames;p->drum[v].current=p->drum[v].target-p->drum[v].step*(float)p->drum[v].remaining;
    if(p->drum[v].current<0)p->drum[v].current=0;else if(p->drum[v].current>1)p->drum[v].current=1;}
  }
 }
#endif
 p->config_rebase=0;
 p->tick=end_tick;p->fraction=end_fraction;
}
void pb_apply(pb_state *p,unsigned synth,float *samples,uint32_t frames){
 if(p->enabled && synth<2){
#ifdef PB_TEST_TRACE
  for(uint32_t i=0;i<frames;i++)p->pre_energy[synth]+=(double)samples[i]*samples[i];
#endif
  gr_apply(&p->audio[synth],samples,samples,frames);
#ifdef PB_TEST_TRACE
  for(uint32_t i=0;i<frames;i++)p->post_energy[synth]+=(double)samples[i]*samples[i];
#endif
 }
}

#endif
