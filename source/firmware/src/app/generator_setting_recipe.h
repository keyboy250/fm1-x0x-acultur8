/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "sound_recipe.h"
enum {GS_HARMONY=1,GS_AUTO=2,GS_SEED=4};
typedef struct {uint32_t version,seed,selected[2];uint8_t field,amount,block,flags;} gs_recipe;
typedef struct {uint32_t before,after;uint8_t slot,reserved[3];} gs_change;
typedef struct {uint32_t version,seed;uint16_t eligible,changed,protected_settings,skipped;} gs_report;
typedef char gs_recipe_size[(sizeof(gs_recipe)==20)?1:-1];
static int gs_proposal(unsigned field,uint32_t before,uint32_t seed,unsigned slot,unsigned flags,uint32_t *out){
 if(!out||field>8||slot>=64||flags>7)return -1;
 if(field==8){
  if(!(flags&GS_SEED))return 0;
  uint32_t next=sr_rank(seed^0xb17c439u,slot);if(!next)next=1;if(next==before)next=before^0x9e3779b9u;if(!next)next=1;*out=next;return 1;
 }
 unsigned minimum=field==3?1:0,maximum=field<3?100:field==3?3:field==4?11:field==5?5:field==6?4:16;
 if(before<minimum||before>maximum)return -1;
 if((field==4||field==5)&&!(flags&GS_HARMONY))return 0;
 if(field==7&&!before&&!(flags&GS_AUTO))return 0;
 if(field==7&&!(flags&GS_AUTO))minimum=1;
 unsigned limit=field<3?8:field==7?2:1;
 unsigned low=field==5?0:before>limit?before-limit:0,high=field==5?maximum:before+limit;
 if(low<minimum)low=minimum;if(high>maximum)high=maximum;
 unsigned alternatives=high-low;if(!alternatives)return 0;
 unsigned value=low+sr_rank(seed^0xb17c439u,slot)%alternatives;if(value>=before)value++;*out=value;return 1;
}
