/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <string.h>
#include "../dsp/phase303b.h"
/* Runtime ABI1: no CC or saved-project assignment is implied. */
#include "modulation_types.h"
#include "pitch_project.inc"
typedef struct {
 uint32_t phase[2],increment[2],attack_left,control_left;
 uint32_t last_step,last_epoch,run_epoch;uint16_t bpm_x10;uint8_t last_playing,pattern_cursor;
 float envelope,target,attack,decay,ic1,ic2,wet,fa1,fa2,fa3;uint32_t filter_phase;
 int32_t source[3],delta[MOD_DESTS];
} mod_runtime;
static void mod_defaults(mod_config *c){
 memset(c,0,sizeof *c);c->abi=1;c->lfo[0].mhz=500;c->lfo[0].sync=6;c->lfo[1].mhz=230;c->lfo[1].wave=1;
 c->route[0].destination=MOD_CUTOFF;c->route[1].source=1;c->route[1].destination=MOD_LEVEL;c->route[2].source=2;c->route[2].destination=MOD_CUTOFF;
 c->pattern.length=16;c->pattern.cutoff=650;c->pattern.resonance=38;c->pattern.attack_ms=3;c->pattern.decay_ms=220;c->pattern.depth=3;
}
static int mod_valid(const mod_config *c){
 if(!c||c->abi!=1||c->enabled>1||!pitch_project_valid(c))return 0;
 for(unsigned i=0;i<2;i++)if(c->lfo[i].mhz<20||c->lfo[i].mhz>20000||c->lfo[i].wave>2||c->lfo[i].sync>8||c->lfo[i].retrigger>1)return 0;
 for(unsigned i=0;i<3;i++)if(c->route[i].source>2||c->route[i].destination>=MOD_DESTS||c->route[i].depth<-127||c->route[i].depth>127)return 0;
 const mod_pattern *p=&c->pattern;
 if(p->enabled>1||p->mode>1||(p->length!=16&&p->length!=32)||p->resonance>127||p->cutoff<30||p->cutoff>10000||p->attack_ms<1||p->attack_ms>2000||p->decay_ms<5||p->decay_ms>8000||p->depth>6)return 0;
 for(unsigned i=0;i<32;i++)if(p->step[i]>127)return 0;
 return 1;
}
static void mod_reset(mod_runtime *s,const mod_config *c){
 memset(s,0,sizeof *s);s->last_step=0xffffffffu;s->attack=1.0f-fm_expf(-1.0f/(44.1f*c->pattern.attack_ms));s->decay=fm_expf(-1.0f/(44.1f*c->pattern.decay_ms));
}
static int32_t mod_wave(unsigned wave,uint32_t phase){
 if(wave==0)return phase_sine_i(phase);
 if(wave==2)return phase<0x80000000u?32767:-32767;
 uint32_t x=phase>>16;return x<32768u?-32767+(int32_t)(2*x):98303-(int32_t)(2*x);
}
/* Exact Q32 fraction, bounded32 iterations. Both divisors <2^26 and numerator
 * <divisor, so doubling the remainder cannot overflow32bits. No compiler
 * 64-bit division helper is required by the target SDK. */
static uint32_t mod_fraction32(uint32_t numerator,uint32_t divisor){
 uint32_t q=0;for(unsigned bit=0;bit<32;bit++){numerator<<=1;q<<=1;if(numerator>=divisor){numerator-=divisor;q|=1u;}}return q;
}
static void mod_tempo(mod_runtime *s,const mod_config *c,unsigned bpm_x10){
 if(bpm_x10<200)bpm_x10=200;if(bpm_x10>3000)bpm_x10=3000;
 if(s->bpm_x10==bpm_x10)return;s->bpm_x10=(uint16_t)bpm_x10;
 for(unsigned i=0;i<2;i++){
  const mod_lfo *l=&c->lfo[i];
  s->increment[i]=l->sync?mod_fraction32(bpm_x10*8u,26460000u)>>(l->sync-1):mod_fraction32(l->mhz,44100000u);
 }
}
static void mod_note(mod_runtime *s,const mod_config *c,int slide){
 if(!slide)for(unsigned i=0;i<2;i++)if(c->lfo[i].retrigger)s->phase[i]=0;
 s->control_left=0;
}
static void mod_transport(mod_runtime *s,const mod_config *c,uint32_t epoch,int from_top){
 if(s->run_epoch==epoch)return;s->run_epoch=epoch;
 if(from_top){for(unsigned i=0;i<2;i++)if(c->lfo[i].sync)s->phase[i]=0;s->control_left=0;s->last_playing=0;s->last_step=0xffffffffu;s->pattern_cursor=0;s->envelope=s->target=s->ic1=s->ic2=s->wet=0.0f;s->attack_left=s->filter_phase=0;}
}
static void mod_step(mod_runtime *s,const mod_config *c,unsigned step,uint32_t epoch,int playing){
 if(!playing){s->last_playing=0;return;}
 if(!s->last_playing||s->last_step!=step||s->last_epoch!=epoch){
  if(s->last_playing)s->pattern_cursor=(uint8_t)((s->pattern_cursor+1u)%c->pattern.length);
  unsigned strength=c->pattern.step[s->pattern_cursor];
  if(strength){s->target=(float)strength/127.0f;s->attack_left=(uint32_t)c->pattern.attack_ms*441u/10u;s->control_left=0;}
  s->last_step=step;s->last_epoch=epoch;
 }
 s->last_playing=1;
}
static void mod_control(mod_runtime *s,const mod_config *c){
 s->source[0]=mod_wave(c->lfo[0].wave,s->phase[0]);s->source[1]=mod_wave(c->lfo[1].wave,s->phase[1]);s->source[2]=(int32_t)(s->envelope*32767.0f);
 memset(s->delta,0,sizeof s->delta);
 for(unsigned i=0;i<3;i++)s->delta[c->route[i].destination]+=s->source[c->route[i].source]*(int32_t)c->route[i].depth;
 s->control_left=32;
}
static void mod_advance(mod_runtime *s,const mod_config *c,unsigned n,int playing){
 for(unsigned i=0;i<2;i++)if(!c->lfo[i].sync||playing)s->phase[i]+=s->increment[i]*n;
}
static int mod_offset(int32_t amount,int range){
 /* Three sources *32768*127*127 fits signed32. Symmetric nearest rounding. */
 int32_t v=amount*range;return v>=0?(v+2080704)/4161409:-((-v+2080704)/4161409);
}
static int mod_effective(const mod_config *c){return c->enabled&&(c->pattern.enabled||c->route[0].depth||c->route[1].depth||c->route[2].depth);}
static void mod_filter(mod_runtime *s,const mod_config *c,float *buf,unsigned n){
 float k=2.0f-1.9f*(float)c->pattern.resonance/127.0f;
 for(unsigned i=0;i<n;i++){
  if(s->attack_left){s->envelope+=(s->target-s->envelope)*s->attack;--s->attack_left;}else s->envelope*=s->decay;
  float x=buf[i],y=x;
  if(c->pattern.enabled||s->wet>0.00001f){
   if(!s->filter_phase){float f=(float)c->pattern.cutoff*fm_exp2f(s->envelope*c->pattern.depth);if(f>10000.0f)f=10000.0f;float g=fm_tanf(FM_PI*f/44100.0f);s->fa1=1.0f/(1.0f+g*(g+k));s->fa2=g*s->fa1;s->fa3=g*s->fa2;}
   float v3=x-s->ic2,v1=s->fa1*s->ic1+s->fa2*v3,v2=s->ic2+s->fa2*s->ic1+s->fa3*v3;s->ic1=2*v1-s->ic1;s->ic2=2*v2-s->ic2;
   s->wet+=((float)c->pattern.enabled-s->wet)/220.0f;y=x+((c->pattern.mode?v1:v2)-x)*s->wet;
  }else{s->ic1=s->ic2=0.0f;}
  if(s->delta[MOD_LEVEL]){float gain=1.0f+(float)s->delta[MOD_LEVEL]/4161409.0f;if(gain<0)gain=0;if(gain>2)gain=2;y*=gain;}
  buf[i]=y;
  s->filter_phase=(s->filter_phase+1u)&31u;
 }
}
