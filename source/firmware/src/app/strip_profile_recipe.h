/* Private bounded strip operations. Existing saved fields and lock IDs only. */
#pragma once
#include "sound_recipe.h"
#include "planning_trace.h"
enum {SP_GAIN=1,SP_LIMITER=2,SP_STATE=4,SP_DORMANT=8};
typedef struct {uint32_t version,seed,selected;uint8_t field,amount,flags,block;} sp_recipe;
typedef sr_change sp_change;
typedef sr_report sp_report;
typedef char sp_recipe_size[(sizeof(sp_recipe)==16)?1:-1];
static unsigned sp_min(unsigned field){return field<2?20:field==4?10:0;}
static unsigned sp_max(unsigned field){return field<2?20000:field==2?24:field==3?48:field==4?250:1;}
static int sp_policy(const sp_recipe *q){
 unsigned required=q->field<2?0:q->field==2?SP_GAIN:q->field==3?(SP_GAIN|SP_LIMITER):q->field==4?SP_LIMITER:
   (q->field==5||q->field==8)?(SP_GAIN|SP_LIMITER|SP_STATE):SP_STATE;
 return (q->flags&required)==required;
}
static unsigned sp_proposal(unsigned before,unsigned field,uint32_t seed,unsigned lane){
 if(field<2)return sr_proposal(before,field,seed,lane);
 if(field>=5)return !before;
 unsigned step=field==4?10:1,minimum=sp_min(field),maximum=sp_max(field);
 unsigned low=before>minimum+step?before-step:minimum,high=before+step<maximum?before+step:maximum;
 unsigned value=low+sr_rank(seed^0x51a7c3u,lane)%(high-low);return value>=before?value+1:value;
}
static int sp_valid_recipe(const sp_recipe *q){return q&&q->version==1&&q->selected&&!(q->selected&0xff000000u)&&q->field<9&&q->amount<=24&&q->flags<=15&&(q->block<192||q->block==255);}
/* No output publication until recipe, rows and capacity all validate. */
static int sp_plan_trace(const sp_recipe *q,const sr_cell rows[24],sp_change *out,unsigned capacity,sp_report *report,pd_trace *trace){
 if(!sp_valid_recipe(q)||!rows||!report)return -1;
 uint32_t eligible=0;unsigned count=0;sp_report checked={0,0,0,0};
 for(unsigned lane=0;lane<24;lane++){
  const sr_cell *r=&rows[lane];
  if(r->reserved||r->state>7||(r->state&SR_AVAILABLE?(r->value<sp_min(q->field)||r->value>sp_max(q->field)):r->value!=0))return -1;
  if(!(q->selected&(1u<<lane)))continue;
  if(!(r->state&SR_AVAILABLE)){pd_emit(trace,PD_STRIP,lane*9+q->field,PD_UNAVAILABLE,0,65535,q->block);checked.unavailable++;continue;}
  if(r->state&SR_LOCKED){pd_emit(trace,PD_STRIP,lane*9+q->field,PD_LOCKED,0,65535,q->block);checked.protected_sounds++;continue;}
  if(!sp_policy(q)||(!(q->flags&SP_DORMANT)&&!(r->state&SR_ENABLED))){pd_emit(trace,PD_STRIP,lane*9+q->field,PD_POLICY,0,65535,q->block);checked.skipped++;continue;}
  eligible|=1u<<lane;count++;
 }
 checked.changed=(uint16_t)(count<q->amount?count:q->amount);
 if(checked.changed>capacity||(checked.changed&&!out))return -2;
 for(unsigned lane=0;lane<24;lane++)if(eligible&(1u<<lane)){
  uint32_t rank=sr_rank(q->seed,lane);unsigned position=0;
  for(unsigned other=0;other<24;other++)if(other!=lane&&(eligible&(1u<<other))){uint32_t competitor=sr_rank(q->seed,other);if(competitor<rank||(competitor==rank&&other<lane))position++;}
  if(position<checked.changed){out[position]=(sp_change){rows[lane].value,(uint16_t)sp_proposal(rows[lane].value,q->field,q->seed,lane),(uint8_t)lane,0};pd_emit(trace,PD_STRIP,lane*9+q->field,PD_CHANGED,out[position].after,65535,q->block);}else pd_emit(trace,PD_STRIP,lane*9+q->field,PD_BUDGET,q->amount,65535,q->block);
 }
 *report=checked;return 1;
}

static int sp_plan(const sp_recipe *q,const sr_cell rows[24],sp_change *out,unsigned capacity,sp_report *report){return sp_plan_trace(q,rows,out,capacity,report,0);}
