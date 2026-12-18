/* SPDX-License-Identifier: GPL-3.0-only */
#include "staggered_mutation.h"
#include "tb3po.h"
#include <string.h>
static const uint8_t shift[5]={0,1,4,7,10},mask[5]={1,7,7,7,1},maximum[6]={1,5,7,7,1,1};
static uint32_t packed(const pattern_t *p){return (uint32_t)p->rsv[0]|(uint32_t)p->rsv[1]<<8|(uint32_t)p->rsv[2]<<16;}
static unsigned config(const pattern_t *p,unsigned b){uint32_t x=packed(p);unsigned c=(x>>(b*11))&2047u;return x>>22==2u&&((c>>1)&7u)<=5?c:(2u<<1)|(4u<<4)|(4u<<7);}
unsigned stg_max(unsigned f){return f<SM_FIELDS?maximum[f]:0;}
unsigned stg_get(const pattern_t *p,unsigned b,unsigned f){return p&&b<2&&f<5?(config(p,b)>>shift[f])&mask[f]:0;}
int stg_set(pattern_t *p,unsigned b,unsigned f,unsigned v){
 if(!p||b>=2||f>=5||v>maximum[f])return 0;
 unsigned a=config(p,0),c=config(p,1),*part=b?&c:&a;
 *part=(*part&~((unsigned)mask[f]<<shift[f]))|(v<<shift[f]);
 uint32_t x=a|(c<<11)|(2u<<22);p->rsv[0]=(uint8_t)x;p->rsv[1]=(uint8_t)(x>>8);p->rsv[2]=(uint8_t)(x>>16);return 1;
}
unsigned stg_amount(unsigned i){static const uint8_t values[8]={0,5,10,15,25,40,60,100};return values[i&7];}
unsigned stg_stage(const pattern_t *p,unsigned b,uint32_t ticks){
 if(!stg_get(p,b,SM_ENABLE))return 0;
 unsigned section=ticks/(384u<<stg_get(p,b,SM_PERIOD));
 return section?1u+(((section-1u)&1u)^stg_get(p,b,SM_ORDER)):0;
}
static uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
void stg_step(const pattern_t *p,unsigned b,unsigned step,uint32_t ticks,bstep_t *out){
 if(!p||!out||b>=2||step>=64)return;
 const bpart_t *part=&p->bass[b];*out=part->step[step];unsigned stage=stg_stage(p,b,ticks);
 if(!stage||!step)return; /* keep the phrase's opening anchor */
 unsigned section=ticks/(384u<<stg_get(p,b,SM_PERIOD));
 uint32_t hash=mix(part->gen.seed^((section+1u)/2u)*0x9e3779b9u^(step+1u)*0x85ebca6bu);
 unsigned amount=stg_amount(stg_get(p,b,stage==1?SM_RHYTHM:SM_NOTES));
 if(hash%100u>=amount)return;
 if(stage==1){
  if(bstep_gate(out)==G_TIE)return;
  if(bstep_gate(out)==G_NOTE){out->flags=G_REST;return;}
  /* Added triggers borrow an existing pitch, never a silent slot's placeholder. */
  unsigned len=part->len;if(!len||len>64)return;
  for(unsigned q=1;q<=len;q++){const bstep_t *source=&part->step[(step+len-q)%len];if(bstep_gate(source)==G_NOTE){out->note=source->note;out->flags=G_NOTE;return;}}
 }else if(bstep_gate(out)==G_NOTE){
  int note=(int)out->note+((hash>>8)&1u?1:-1)*(1+(int)((hash>>9)%12u));
  uint16_t mask=tb3po_scale_mask(&part->gen);
  for(unsigned q=0;q<12;q++){if(note>=0&&note<128&&(mask&(1u<<(note%12)))){out->note=(uint8_t)note;return;}note+=(hash>>8)&1u?-1:1;}
 }
}
