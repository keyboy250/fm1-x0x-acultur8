/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "../seq/note_constraints.h"
/* Private field schema, not CC IDs: enable,low,high,capacity,policy,locks,seed. */
#define NC_FIELDS 7u
static int nc_field_get(const note_constraint_config *c,unsigned field,uint32_t *out){
 if(!c||!out||field>=NC_FIELDS)return 0;
 switch(field){case 0:*out=c->enabled;break;case 1:*out=c->low;break;case 2:*out=c->high;break;case 3:*out=c->cap;break;case 4:*out=c->policy;break;case 5:*out=c->locks;break;default:*out=c->seed;break;}return 1;
}
static int nc_field_put(note_constraint_config *c,unsigned field,uint32_t value){
 if(!c||field>=NC_FIELDS||value>(field==0?1u:field<3?127u:field==3?3u:field==4?2u:field==5?63u:UINT32_MAX))return 0;
 note_constraint_config next=*c;
 switch(field){case 0:next.enabled=(uint8_t)value;break;case 1:next.low=(uint8_t)value;break;case 2:next.high=(uint8_t)value;break;case 3:next.cap=(uint8_t)value;break;case 4:next.policy=(uint8_t)value;break;case 5:next.locks=(uint8_t)value;break;default:next.seed=value;break;}
 if(!nc_valid(&next))return 0;*c=next;return 1;
}
