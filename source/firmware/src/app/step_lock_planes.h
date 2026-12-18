/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Layout candidate only, not a saved-project schema or installed capability.
 * Dense bitplanes for every addressable native NOTE/GATE/ACCENT/SLIDE cell.
 * No sparse capacity or evictions. BREAK has 32 gates, no native accent row.
 * Drum accent locks are independent intent; their shared backing cells need
 * an alias-aware transaction guard before any randomisation integration. */
enum { ML_NOTE,ML_GATE,ML_ACCENT,ML_SLIDE,ML_FIELDS,
 ML_NOTE_BYTES=512,ML_GATE_BYTES=6272,ML_ACCENT_BYTES=6144,ML_SLIDE_BYTES=512,
 ML_BYTES=13440 };
typedef struct {uint8_t data[ML_BYTES];} ml_step_planes;
typedef char ml_exact_size[(sizeof(ml_step_planes)==ML_BYTES)?1:-1];
static int ml_location(unsigned field,unsigned pattern,unsigned lane,unsigned step,unsigned *byte,unsigned *bit){
 if(!byte||!bit||field>=ML_FIELDS||pattern>=32||lane>=25||step>=64)return 0;
 unsigned start,index;
 if(field==ML_NOTE||field==ML_SLIDE){
  if(lane<22||lane>23)return 0;start=field==ML_NOTE?0:12928;
  index=(pattern*2+lane-22)*64+step;
 }else if(field==ML_GATE){
  start=512;
  if(lane==24){if(step>=32)return 0;index=32*24*64+pattern*32+step;}
  else index=(pattern*24+lane)*64+step;
 }else{
  if(lane==24)return 0;start=6784;index=(pattern*24+lane)*64+step;
 }
 *byte=start+index/8;*bit=index%8;return 1;
}
static int ml_get(const ml_step_planes *table,unsigned field,unsigned pattern,unsigned lane,unsigned step){
 unsigned byte,bit;if(!table||!ml_location(field,pattern,lane,step,&byte,&bit))return -1;
 return (table->data[byte]>>bit)&1;
}
static int ml_set(ml_step_planes *table,unsigned field,unsigned pattern,unsigned lane,unsigned step,unsigned value){
 unsigned byte,bit;if(!table||value>1||!ml_location(field,pattern,lane,step,&byte,&bit))return 0;
 table->data[byte]=(uint8_t)((table->data[byte]&~(1u<<bit))|(value<<bit));return 1;
}
/* One drum accent bit affects all eleven lanes in its kit. This step-plane
 * guard is conservative even if a sibling currently has no hit at that step.
 * A future transaction must also union ancestor/parameter locks over aliases. */
static int ml_alias_step_locked(const ml_step_planes *table,unsigned field,unsigned pattern,unsigned lane,unsigned step){
 int local=ml_get(table,field,pattern,lane,step);if(local<0)return -1;
 if(field!=ML_ACCENT||lane>=22)return local;
 unsigned first=(lane/11)*11;for(unsigned i=first;i<first+11;i++)if(ml_get(table,field,pattern,i,step))return 1;
 return 0;
}
