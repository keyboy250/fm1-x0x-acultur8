/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "hierarchy_locks.h"
#include "../seq/scoped_notes.h"
#ifdef X0X_EXTENDED_HIERARCHY
#include "extended_locks.h"
#ifdef X0X_SPECIALISED_HIERARCHY
#include "specialised_locks.h"
extern sx_table specialised_hierarchy_live;
#define extended_hierarchy_live (specialised_hierarchy_live.base)
#define HIERARCHY_VALID() sx_valid(&specialised_hierarchy_live)
#else
extern mx_table extended_hierarchy_live;
#define HIERARCHY_VALID() mx_valid(&extended_hierarchy_live)
#endif
#define hierarchy_live (extended_hierarchy_live.legacy)
#else
extern mh_table hierarchy_live;
#define HIERARCHY_VALID() mh_valid(&hierarchy_live)
#endif
extern volatile uint8_t wider_lock_ready;
enum {HGEN_MUTABLE=(1u<<MH_GATE)|(1u<<MH_ACCENT)|(1u<<MH_SLIDE)|(1u<<MH_NOTE)|(1u<<MH_SEED)};
static int hgen_overlap(const void *a,unsigned an,const void *b,unsigned bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return an&&bn&&(x>=y?x-y<bn:y-x<an);}
static __attribute__((noinline)) int hgen_state_from(const mh_table *locks,int ready,int valid,unsigned block,unsigned pattern,unsigned lane){
 if(!ready||!valid||!mh_valid(locks)||(block>=192&&block!=255)||pattern>=32||lane>=24)return -1;
 unsigned bits=0;
 for(unsigned f=0;f<MH_FIELDS;f++){unsigned offset,module;if(!mh_field(f,lane,&offset,&module))continue;
  int locked=mh_alias_path(locks,f,block,pattern,lane);if(locked<0)return -1;if(locked)bits|=1u<<f;
 }
 return (int)bits;
}
/* Match the existing six-level request, without changing legacy SL intents. */
static __attribute__((noinline)) int hgen_note_path_from(const mh_table *locks,int ready,int valid,unsigned block,unsigned pattern,unsigned bass,sg_lock path[6]){
 if(!path||hgen_overlap(path,6*sizeof *path,locks,sizeof *locks)||!ready||!valid||!mh_valid(locks)||(block>=192&&block!=255)||pattern>=32||bass>=2)return 0;
 unsigned lane=22+bass;
 if(mh_get(locks,MH_COMPOSITION,0,0,0)>0)path[0].fields|=SG_SCOPE;
 if(block<192&&mh_get(locks,MH_BLOCK,block,0,0)>0)path[1].fields|=SG_SCOPE;
 if(mh_get(locks,MH_PATTERN,pattern,0,0)>0)path[2].fields|=SG_SCOPE;
 if(mh_get(locks,MH_LANE,pattern,lane,0)>0)path[3].fields|=SG_SCOPE;
 if(mh_get(locks,MH_MODULE,pattern,lane,MH_NOTES)>0)path[4].fields|=SG_NOTES;
 if(mh_get(locks,MH_MODULE,pattern,lane,MH_GENERATOR)>0)path[4].fields|=SG_SEED;
 if(mh_get(locks,MH_PARAMETER,pattern,lane,MH_NOTE)>0)path[5].fields|=SG_NOTES;
 if(mh_get(locks,MH_PARAMETER,pattern,lane,MH_SEED)>0)path[5].fields|=SG_SEED;
 return 1;
}
static __attribute__((noinline)) int hgen_state(unsigned block,unsigned pattern,unsigned lane){return hgen_state_from(&hierarchy_live,wider_lock_ready,HIERARCHY_VALID(),block,pattern,lane);}
static __attribute__((noinline)) int hgen_note_path(unsigned block,unsigned pattern,unsigned bass,sg_lock path[6]){return hgen_note_path_from(&hierarchy_live,wider_lock_ready,HIERARCHY_VALID(),block,pattern,bass,path);}
