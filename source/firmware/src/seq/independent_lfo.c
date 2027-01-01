/* SPDX-License-Identifier: GPL-3.0-only */
#include "independent_lfo.h"
#include "euclidean.h"
/* Native toolchain has no unsigned64 divide/modulo runtime. Exact bounded
 * binary reduction handles the complete64-bit caller position without it. */
static uint64_t phase_remainder(uint64_t n,uint64_t d){
 uint64_t r=0;for(unsigned i=0;i<68;i++){r=(r<<1)|(i<64?(n>>63):0);n<<=1;if(r>=d)r-=d;}return r;
}
static unsigned phase_fraction(uint64_t r,uint64_t d){
 unsigned q=0;for(unsigned i=0;i<16;i++){r<<=1;q<<=1;if(r>=d){r-=d;q|=1;}}return q;
}
/* Shared XIP curve, no per-LFO table or filter history. */
static unsigned rounded_curve(unsigned x){
 static const uint16_t y[17]={0,630,2494,5522,9597,14563,20228,26375,32767,39160,45307,50972,55938,60013,63041,64905,65535};
 if(x>=65536u)return 65536u;
 unsigned i=x>>12;return y[i]+((unsigned)(y[i+1]-y[i])*(x&4095u)>>12);
}
unsigned le_lfo_phase(const le_lfo *l,uint64_t ticks,uint32_t bar_ticks){
 if(!l||!l->period||l->period>68||!bar_ticks)return 0;
 unsigned q4=l->period<=64?16u*l->period:1u<<(68u-l->period);uint64_t period=(uint64_t)bar_ticks*q4,remainder=phase_remainder(ticks,period);unsigned phase=(phase_fraction(remainder,period)+(unsigned)l->phase*256)&65535u;return phase;
}
unsigned le_lfo_wave(unsigned shape,unsigned levels,unsigned phase){
 if(shape>LE_ROUNDED||((shape==LE_STEPPED||shape==LE_ROUNDED)&&(levels<2||levels>16)))return 0;
 unsigned q;phase&=65535u;
 if(shape==LE_SQUARE)q=phase<32768?0:65536;
 else if(shape==LE_SAW)q=phase;
 else if(shape==LE_STEPPED)q=((phase*levels)>>16)*65536/(levels-1);
 else if(shape==LE_TRIANGLE)q=phase<32768u?phase*2u:(65536u-phase)*2u;
 else {
  unsigned local=phase&32767u,width=shape==LE_SINE?32768u:(unsigned)(levels-2u)*32768u/14u;
  q=width&&local>=32768u-width?rounded_curve((local-(32768u-width))*65536u/width):0;
  if(phase>=32768u)q=65536u-q;
 }
 return q;
}
static int value(const le_lfo *l,uint64_t ticks,uint32_t bar_ticks,unsigned base,unsigned lo,unsigned hi,unsigned *out){
 if(l->enabled>1)return 0;
 if(!l->enabled){*out=base;return 1;}
 if(l->shape>LE_ROUNDED||!l->period||l->period>68||l->low<lo||l->low>hi||l->high<lo||l->high>hi||((l->shape==LE_STEPPED||l->shape==LE_ROUNDED)&&(l->levels<2||l->levels>16)))return 0;
 unsigned q=le_lfo_wave(l->shape,l->levels,le_lfo_phase(l,ticks,bar_ticks));
 int delta=(int)l->high-l->low;*out=(unsigned)((int)l->low+(delta>=0?(delta*(int)q+32768)/65536:-((-delta*(int)q+32768)/65536)));return 1;
}
int le_voice_prepare(le_voice_result *out,const le_voice *c,uint64_t ticks,uint32_t bar_ticks,const uint8_t *rates,unsigned count){
 le_voice_result next={0};unsigned v[4];
 if(!out||!c||!bar_ticks||c->enabled>1||c->base[0]>LE_MAX_STEPS||!c->base[1]||c->base[1]>LE_MAX_STEPS||c->base[2]>=LE_MAX_STEPS||c->base[3]>28)return 0;
 if(c->lfo[LE_RATE].enabled){uint32_t seen=0;if(!rates||!count||count>29)return 0;for(unsigned i=0;i<count;i++){if(rates[i]>28||(seen&(1u<<rates[i])))return 0;seen|=1u<<rates[i];}}
 for(unsigned i=0;i<4;i++)if(!value(&c->lfo[i],ticks,bar_ticks,c->base[i],i==LE_LENGTH?1:0,i==LE_HITS||i==LE_LENGTH?LE_MAX_STEPS:i==LE_ROTATION?LE_MAX_STEPS-1:count?count-1:0,&v[i]))return 0;
 if(c->lfo[LE_RATE].enabled)v[LE_RATE]=rates[v[LE_RATE]];
 next.hits=(uint8_t)(v[0]>v[1]?v[1]:v[0]);next.length=(uint8_t)v[1];next.rotation=(uint8_t)(v[2]%v[1]);next.rate=(uint8_t)v[3];next.enabled=c->enabled;next.clamped=(next.hits!=v[0]?1:0)|(next.rotation!=v[2]?2:0);
 if(next.enabled&&!ac8_euclidean_mask_long(next.words,next.length,next.hits,next.rotation))return 0;
 *out=next;return 1;
}
