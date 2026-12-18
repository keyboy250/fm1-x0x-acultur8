/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Bounded triad constraint core. Source0 is root. No new internal voices.
 * A locked note keeps its exact source pitch; impossible locks/caps refuse.
 * Status failures leave output untouched. A successful partial chord reports
 * omitted pitch classes separately. No harmony snapping to a different class. */
#include "note_constraints_types.h"
static void nc_defaults(note_constraint_config *c){*c=(note_constraint_config){1,0,0,127,3,NC_ORDER,0,{0,0}};}
static int nc_valid(const note_constraint_config *c){return c&&c->enabled<=1&&c->low<=c->high&&c->high<=127&&c->cap>=1&&c->cap<=3&&c->policy<=NC_SEEDED&&c->locks<=63&&!c->reserved[0]&&!c->reserved[1];}
/* For generated proposals only: inherited setting locks cannot be replaced by
 * a broader dice operation. A conflicting merged domain refuses atomically. */
static int nc_merge(const note_constraint_config *base,const note_constraint_config *proposal,note_constraint_config *out){
 if(!nc_valid(base)||!proposal||!out)return NC_INVALID;note_constraint_config c=*proposal;c.locks=base->locks;
 if(c.locks&NC_LOCK_ENABLE)c.enabled=base->enabled;if(c.locks&NC_LOCK_LOW)c.low=base->low;
 if(c.locks&NC_LOCK_HIGH)c.high=base->high;if(c.locks&NC_LOCK_CAPACITY)c.cap=base->cap;
 if(c.locks&NC_LOCK_POLICY)c.policy=base->policy;if(c.locks&NC_LOCK_SEED)c.seed=base->seed;
 if(!nc_valid(&c))return NC_INVALID;*out=c;return NC_OK;
}
static int nc_fold(int source,int low,int high,uint8_t *out){
 if(!out||source<0||source>127||low<0||high>127||low>high)return -1;
 int n=source;if(n<low)n+=((low-n+11)/12)*12;else if(n>high)n-=((n-high+11)/12)*12;
 if(n<low||n>high)return 0;*out=(uint8_t)n;return 1;
}
static uint32_t nc_rank(uint32_t seed,unsigned index){uint32_t x=seed^(0x9e3779b9u*(index+1u));x^=x<<13;x^=x>>17;x^=x<<5;return x;}
static int nc_distance(unsigned note,const uint8_t previous[3]){
 int best=256;if(previous)for(unsigned i=0;i<3;i++)if(previous[i]<128){int d=(int)note-(int)previous[i];if(d<0)d=-d;if(d<best)best=d;}return best;
}
static int nc_project(const note_constraint_config *c,const uint8_t source[3],unsigned locked,const uint8_t previous[3],note_constraint_result *out){
 if(!nc_valid(c)||!source||!out||locked>7)return NC_INVALID;
 for(unsigned i=0;i<3;i++)if(source[i]>127)return NC_INVALID;
 note_constraint_result r={{255,255,255},0,0,0,0,0};
 if(!c->enabled){for(unsigned i=0;i<3;i++)r.note[i]=source[i];r.count=3;*out=r;return NC_OK;}
 uint8_t candidate[3],selected[3]={0,0,0};
 for(unsigned i=0;i<3;i++){
  candidate[i]=255;
  if(locked&(1u<<i)){if(source[i]<c->low||source[i]>c->high)return NC_LOCK_RANGE;candidate[i]=source[i];}
  else if(nc_fold(source[i],c->low,c->high,&candidate[i])!=1)r.skipped|=(uint8_t)(1u<<i);
 }
 // Admit unique locked pitches first; duplicates represent the same held pitch.
 for(unsigned i=0;i<3;i++)if((locked&(1u<<i))&&candidate[i]<128){
  unsigned duplicate=0;for(unsigned j=0;j<r.count;j++)if(r.note[j]==candidate[i])duplicate=1;
  if(duplicate){r.duplicates|=(uint8_t)(1u<<i);selected[i]=1;continue;}
  if(r.count>=c->cap)return NC_LOCK_CAP;r.note[r.count++]=candidate[i];selected[i]=1;
 }
 // A legal root has priority; never evict a lock or silently drop this conflict.
 if(candidate[0]<128){
  unsigned present=0;for(unsigned j=0;j<r.count;j++)if(r.note[j]==candidate[0])present=1;
  if(!present){if(r.count>=c->cap)return NC_ROOT_CONFLICT;r.note[r.count++]=candidate[0];}selected[0]=1;
 }else r.root_missing=1;
 // Collapse before selection so repeated classes cannot consume the cap.
 for(unsigned i=0;i<3;i++)if(candidate[i]<128&&!selected[i]){
  unsigned duplicate=0;for(unsigned j=0;j<r.count;j++)if(r.note[j]==candidate[i])duplicate=1;
  for(unsigned j=0;j<i;j++)if(candidate[j]==candidate[i])duplicate=1;
  if(duplicate){r.duplicates|=(uint8_t)(1u<<i);selected[i]=1;}
 }
 while(r.count<c->cap){
  int best=-1;for(unsigned i=0;i<3;i++)if(candidate[i]<128&&!selected[i]){
   if(best<0){best=(int)i;continue;}
   if(c->policy==NC_CLOSEST){int a=nc_distance(candidate[i],previous),b=nc_distance(candidate[best],previous);if(a<b||(a==b&&candidate[i]<candidate[best]))best=(int)i;}
   else if(c->policy==NC_SEEDED&&nc_rank(c->seed,i)<nc_rank(c->seed,(unsigned)best))best=(int)i;
  }
  if(best<0)break;selected[best]=1;r.note[r.count++]=candidate[best];
 }
 *out=r;return NC_OK;
}

static int nc_is_default(const note_constraint_config *c){note_constraint_config d;nc_defaults(&d);for(unsigned i=0;i<sizeof d;i++)if(((const uint8_t *)c)[i]!=((const uint8_t *)&d)[i])return 0;return 1;}
