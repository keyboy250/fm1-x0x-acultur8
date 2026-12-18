/* SPDX-License-Identifier: GPL-3.0-only */
#include "gain_ramp.h"
#include <string.h>
static int valid(float x){return x>=0.0f && x<=1.0f;}
int gr_reset(gr_state *s,float gain){
 if(!s || !valid(gain))return -1;
 s->current=s->target=gain;s->step=0.0f;s->remaining=0;return 1;
}
int gr_target(gr_state *s,float target,uint32_t frames){
 if(!s || !valid(target))return -1;
 if(target==s->target)return 0;
 s->target=target;s->remaining=frames;
 if(!frames){s->current=target;s->step=0.0f;}
 else s->step=(target-s->current)/(float)frames;
 return 1;
}
void gr_apply(gr_state *s,const float *in,float *out,uint32_t frames){
 if(!s || !in || !out)return;
 if(!s->remaining && s->current==1.0f){if(in!=out)memcpy(out,in,frames*sizeof(float));return;}
 for(uint32_t i=0;i<frames;i++){
  out[i]=in[i]*s->current;
  if(s->remaining){
   if(!--s->remaining){s->current=s->target;s->step=0.0f;}
   else{s->current=s->target-s->step*(float)s->remaining;if(s->current<0.0f)s->current=0.0f;else if(s->current>1.0f)s->current=1.0f;}
  }
 }
}
