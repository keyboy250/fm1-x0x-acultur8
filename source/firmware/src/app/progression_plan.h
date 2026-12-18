/* Versioned stopped-edit planner. Caller owns recipe, snapshot and output.
 * No saved seed field, global scratch, allocation, live writes or CC mapping.
 * Include hierarchy_locks.h first. */
#pragma once
#include <stdint.h>
#include "planning_trace.h"
typedef struct {
 uint32_t version,seed,selected[6];
 uint16_t amount;
 uint8_t field,include_empty;
} pg_recipe;
typedef struct {uint16_t changed,protected_blocks,skipped,eligible;} pg_report;
typedef struct {uint8_t block,before,after;} pg_change;
typedef char pg_recipe_size[(sizeof(pg_recipe)==36)?1:-1];
static uint32_t pg_mix(uint32_t seed,unsigned block){
 uint32_t n=seed^((block+1u)*0x9e3779b9u);n=(n^(n>>16))*0x85ebca6bu;return n^(n>>13);
}
static unsigned pg_selected(const pg_recipe *r,unsigned block){return (r->selected[block>>5]>>(block&31))&1u;}
static unsigned pg_alternatives(unsigned before,unsigned field,unsigned degrees,unsigned empty,uint8_t out[7]){
 unsigned count=0;
 if(field==MH_DURATION){
  static const int offsets[4]={-2,-1,1,2};
  for(unsigned i=0;i<4;i++){int v=(int)before+offsets[i];if(v>=1&&v<=32)out[count++]=(uint8_t)v;}
 }else if(before||empty){for(unsigned i=1;i<=7;i++)if(i!=before&&(degrees&(1u<<i)))out[count++]=(uint8_t)i;}
 return count;
}
/* Inputs are copied packed degree bytes and mute bytes from the same snapshot.
 * Degree and duration occupy aliases in these bytes. All active cells and the
 * entire hierarchy are validated even for amount zero or a wholly locked edit.
 * Returns 1 success, -1 malformed, -2 insufficient output; failure writes none.
 * Canonical bitset selection avoids duplicate identities. Output is rank sorted.
 */
static int pg_plan_strided_trace(const uint8_t *metadata,const uint8_t *mutes,unsigned length,unsigned degrees,unsigned stride,
 const mh_table *locks,const pg_recipe *recipe,pg_change *out,unsigned capacity,pg_report *report,pd_trace *trace){
 if(!metadata||!mutes||!recipe||!report||!mh_valid(locks)||!stride||stride>64||length>192||degrees>255||!(degrees&1)||
    recipe->version!=1||recipe->amount>192||recipe->field>MH_DURATION||recipe->include_empty>1)return -1;
 unsigned selected=0;uint32_t eligible[6]={0,0,0,0,0,0};pg_report result={0,0,0,0};
 for(unsigned b=0;b<192;b++){
  if(pg_selected(recipe,b)){if(b>=length)return -1;selected++;}
  if(b<length&&((metadata[b]&~31u)||!(degrees&(1u<<(metadata[b]&7u)))))return -1;
 }
 if(!selected)return -1;
 for(unsigned b=0;b<length;b++)if(pg_selected(recipe,b)){
  int locked=mh_progress_path(locks,b,recipe->field);if(locked<0)return -1;
  if(locked){pd_emit(trace,PD_PROGRESSION,b*2+recipe->field,PD_LOCKED,0,65535,b);result.protected_blocks++;continue;}
  unsigned before=recipe->field==MH_DURATION?1u+(mutes[b*stride]>>5)+(metadata[b]&24u):metadata[b]&7u;
  uint8_t alternatives[7];
  if(pg_alternatives(before,recipe->field,degrees,recipe->include_empty,alternatives)){result.eligible++;eligible[b>>5]|=1u<<(b&31);}
  else {pd_emit(trace,PD_PROGRESSION,b*2+recipe->field,PD_POLICY,0,65535,b);result.skipped++;}
 }
 result.changed=result.eligible<recipe->amount?result.eligible:recipe->amount;
 if(result.changed>capacity||(result.changed&&!out))return -2;
 /* Repeated bounded scans trade stopped CPU time for no 192-item scratch. */
 for(unsigned b=0;b<length;b++)if((eligible[b>>5]>>(b&31))&1u){
  unsigned before=recipe->field==MH_DURATION?1u+(mutes[b*stride]>>5)+(metadata[b]&24u):metadata[b]&7u;
  uint8_t alternatives[7];unsigned n=pg_alternatives(before,recipe->field,degrees,recipe->include_empty,alternatives);
  if(!n)continue;
  uint32_t rank=pg_mix(recipe->seed,b);unsigned position=0;
  for(unsigned other=0;other<length;other++)if(other!=b&&((eligible[other>>5]>>(other&31))&1u)){
   uint32_t competing=pg_mix(recipe->seed,other);if(competing<rank||(competing==rank&&other<b))position++;
  }
  if(position<result.changed){out[position].block=(uint8_t)b;out[position].before=(uint8_t)before;out[position].after=alternatives[pg_mix(recipe->seed^0x51a7u,b)%n];pd_emit(trace,PD_PROGRESSION,b*2+recipe->field,PD_CHANGED,out[position].after,65535,b);}else pd_emit(trace,PD_PROGRESSION,b*2+recipe->field,PD_BUDGET,recipe->amount,65535,b);
 }
 *report=result;return 1;
}
static int pg_plan_strided(const uint8_t *metadata,const uint8_t *mutes,unsigned length,unsigned degrees,unsigned stride,const mh_table *locks,const pg_recipe *recipe,pg_change *out,unsigned capacity,pg_report *report){return pg_plan_strided_trace(metadata,mutes,length,degrees,stride,locks,recipe,out,capacity,report,0);}
/* Only use changes produced from an admitted, witnessed snapshot; integration
 * must validate again before publishing a private project candidate. */
static void pg_pack_change(uint8_t *metadata,uint8_t *mute,uint8_t *flags,unsigned field,unsigned value){
 if(field==MH_DURATION){unsigned encoded=value-1;*mute=(uint8_t)((*mute&31u)|((encoded&7u)<<5));*metadata=(uint8_t)((*metadata&7u)|(encoded&24u));if(encoded&24u)*flags|=64u;}
 else *metadata=(uint8_t)((*metadata&24u)|value);
}

static int pg_plan(const uint8_t *metadata,const uint8_t *mutes,unsigned length,unsigned degrees,const mh_table *locks,const pg_recipe *recipe,pg_change *out,unsigned capacity,pg_report *report){return pg_plan_strided(metadata,mutes,length,degrees,1,locks,recipe,out,capacity,report);}
