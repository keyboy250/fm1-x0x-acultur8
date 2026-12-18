/* Version-one bounded sound recipe; no allocation, global state or saved seed. */
#pragma once
#include <stdint.h>
typedef struct {uint32_t version,seed,selected;uint8_t field,amount,include,reserved;} sr_recipe;
typedef struct {uint16_t value;uint8_t state,reserved;} sr_cell;
enum {SR_AVAILABLE=1,SR_LOCKED=2,SR_ENABLED=4};
typedef struct {uint16_t before,after;uint8_t lane,reserved;} sr_change;
typedef struct {uint16_t changed,protected_sounds,skipped,unavailable;} sr_report;
typedef char sr_recipe_size[(sizeof(sr_recipe)==16)?1:-1];
static uint32_t sr_rank(uint32_t seed,unsigned lane){uint32_t n=seed^((lane+1u)*0x9e3779b9u);n=(n^(n>>16))*0x85ebca6bu;return n^(n>>13);}
static unsigned sr_cutoff_choices(unsigned value,uint16_t choices[6]){
 static const uint32_t ratios[3]={69433,73562,77936};unsigned count=0;
 for(unsigned i=0;i<3;i++)for(unsigned sign=0;sign<2;sign++){
  unsigned v=sign?(value*ratios[i]+32768u)/65536u:(value*65536u+ratios[i]/2)/ratios[i];
  if(v<20)v=20;if(v>20000)v=20000;if(v==value)continue;
  unsigned duplicate=0;for(unsigned j=0;j<count;j++)if(choices[j]==v)duplicate=1;
  if(!duplicate)choices[count++]=(uint16_t)v;
 }
 return count;
}
static unsigned sr_proposal(unsigned before,unsigned field,uint32_t seed,unsigned lane){
 if(field<2){uint16_t choices[6];unsigned count=sr_cutoff_choices(before,choices);return choices[sr_rank(seed^0x45d9f3bu,lane)%count];}
 unsigned limit=field==4?4:8,low=before>limit?before-limit:0,high=before+limit<127?before+limit:127;
 unsigned candidate=low+sr_rank(seed^0xc74au,lane)%(high-low);return candidate>=before?candidate+1:candidate;
}
/* Canonical24-bit main-lane selection; drum-only fields reject synth lanes.
 * Callers own distinct stable buffers. Errors leave output/report untouched. */
static int sr_plan(const sr_recipe *q,const sr_cell rows[24],sr_change *out,unsigned capacity,sr_report *report){
 if(!q||!rows||!report||q->version!=1||!q->selected||(q->selected&0xff000000u)||q->field>5||q->amount>24||q->include>1||q->reserved||
    (q->field>=4&&((q->selected&0xc00000u)||q->amount>22)))return -1;
 uint32_t eligible=0;unsigned count=0;sr_report result={0,0,0,0};
 for(unsigned lane=0;lane<24;lane++){
  const sr_cell *r=&rows[lane];
  if(r->reserved||r->state>7||(r->state&SR_AVAILABLE?(q->field<2?(r->value<20||r->value>20000):r->value>127):r->value!=0))return -1;
  if(!(q->selected&(1u<<lane)))continue;
  if(!(r->state&SR_AVAILABLE)){result.unavailable++;continue;}
  if(r->state&SR_LOCKED){result.protected_sounds++;continue;}
  if(!q->include&&!(r->state&SR_ENABLED)){result.skipped++;continue;}
  eligible|=1u<<lane;count++;
 }
 result.changed=(uint16_t)(count<q->amount?count:q->amount);
 if(result.changed>capacity||(result.changed&&!out))return -2;
 for(unsigned lane=0;lane<24;lane++)if(eligible&(1u<<lane)){
  uint32_t rank=sr_rank(q->seed,lane);unsigned position=0;
  for(unsigned other=0;other<24;other++)if(other!=lane&&(eligible&(1u<<other))){uint32_t competitor=sr_rank(q->seed,other);if(competitor<rank||(competitor==rank&&other<lane))position++;}
  if(position<result.changed)out[position]=(sr_change){rows[lane].value,(uint16_t)sr_proposal(rows[lane].value,q->field,q->seed,lane),(uint8_t)lane,0};
 }
 *report=result;return 1;
}
