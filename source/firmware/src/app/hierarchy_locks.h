/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Dense component for reviewed main-profile domains; not a project schema,
 * physical bank owner or native allocation. Legacy note/seed intents remain
 * separate and must be unioned, never reinterpreted as wider field locks. */
enum {MH_COMPOSITION,MH_BLOCK,MH_PATTERN,MH_LANE,MH_MODULE,MH_PARAMETER,
 MH_SOUNDS,MH_SOUND_LANE,MH_SOUND_PARAMETER,MH_PROGRESSION,MH_PROGRESS_BLOCK,MH_PROGRESS_PARAMETER};
enum {MH_GATE,MH_ACCENT,MH_SLIDE,MH_LENGTH,MH_RATE,MH_NOTE,MH_SEED,MH_FIELDS};
enum {MH_RHYTHM,MH_NOTES,MH_GENERATOR};
enum {MH_HIGHPASS,MH_LOWPASS,MH_REVERB,MH_DELAY,MH_TUNE,MH_DECAY};
enum {MH_DEGREE,MH_DURATION};
enum {MH_LANES_START=225,MH_MODULES_START=993,MH_PARAMETERS_START=1889,
 MH_SOUNDS_START=5153,MH_SOUND_LANES_START=5154,MH_SOUND_PARAMETERS_START=5178,
 MH_PROGRESSION_START=5317,MH_PROGRESS_BLOCKS_START=5318,MH_PROGRESS_PARAMETERS_START=5510,
 MH_BITS=5894,MH_BIT_BYTES=737,MH_DATA_BYTES=740,MH_WIRE_BYTES=756};
typedef struct {uint8_t data[MH_DATA_BYTES];} mh_table;
static int mh_field(unsigned field,unsigned lane,unsigned *offset,unsigned *module){
 if(!offset||!module||lane>=24||field>=MH_FIELDS)return 0;
 switch(field){
 case MH_GATE:*offset=lane;break;
 case MH_ACCENT:*offset=24+lane;break;
 case MH_SLIDE:if(lane<22)return 0;*offset=48+lane-22;break;
 case MH_LENGTH:*offset=50+lane;break;
 case MH_RATE:*offset=74+lane;break;
 case MH_NOTE:if(lane<22)return 0;*offset=98+lane-22;break;
 default:if(lane<22)return 0;*offset=100+lane-22;break;
 }
 *module=field==MH_NOTE?MH_NOTES:field==MH_SEED?MH_GENERATOR:MH_RHYTHM;return 1;
}
/* Unused coordinates must be zero; rejected indices leave output unchanged. */
static int mh_index(unsigned kind,unsigned pattern,unsigned lane,unsigned field,unsigned *out){
 if(!out)return 0;unsigned id=0,offset,module;
 switch(kind){
 case MH_COMPOSITION:if(pattern||lane||field)return 0;id=0;break;
 case MH_BLOCK:if(pattern>=192||lane||field)return 0;id=1+pattern;break;
 case MH_PATTERN:if(pattern>=32||lane||field)return 0;id=193+pattern;break;
 case MH_LANE:if(pattern>=32||lane>=24||field)return 0;id=MH_LANES_START+pattern*24+lane;break;
 case MH_MODULE:
  if(pattern>=32||lane>=24||field>MH_GENERATOR||(field!=MH_RHYTHM&&lane<22))return 0;
  offset=field==MH_RHYTHM?lane:field==MH_NOTES?24+lane-22:26+lane-22;
  id=MH_MODULES_START+pattern*28+offset;break;
 case MH_PARAMETER:
  if(pattern>=32||!mh_field(field,lane,&offset,&module))return 0;
  id=MH_PARAMETERS_START+pattern*102+offset;break;
 case MH_SOUNDS:if(pattern||lane||field)return 0;id=MH_SOUNDS_START;break;
 case MH_SOUND_LANE:if(pattern||lane>=24||field)return 0;id=MH_SOUND_LANES_START+lane;break;
 case MH_SOUND_PARAMETER:
  if(pattern||lane>=24||field>MH_DECAY||(field>=MH_TUNE&&lane>=22)||(field==MH_DECAY&&lane==5))return 0;
  offset=lane<22?lane*6-(lane>5):131+(lane-22)*4;
  id=MH_SOUND_PARAMETERS_START+offset+field;break;
 case MH_PROGRESSION:if(pattern||lane||field)return 0;id=MH_PROGRESSION_START;break;
 case MH_PROGRESS_BLOCK:if(pattern>=192||lane||field)return 0;id=MH_PROGRESS_BLOCKS_START+pattern;break;
 case MH_PROGRESS_PARAMETER:if(pattern>=192||lane||field>MH_DURATION)return 0;id=MH_PROGRESS_PARAMETERS_START+pattern*2+field;break;
 default:return 0;
 }
 *out=id;return 1;
}
static void mh_defaults(mh_table *t){for(unsigned i=0;i<MH_DATA_BYTES;i++)t->data[i]=0;}
static void mh_move(uint8_t *to,const uint8_t *from,unsigned bytes){
 uintptr_t a=(uintptr_t)to,b=(uintptr_t)from;
 if(a>b&&a-b<bytes){while(bytes){bytes--;to[bytes]=from[bytes];}}
 else for(unsigned i=0;i<bytes;i++)to[i]=from[i];
}
static int mh_valid(const mh_table *t){
 if(!t||(t->data[MH_BIT_BYTES-1]&0xc0u))return 0;
 for(unsigned i=MH_BIT_BYTES;i<MH_DATA_BYTES;i++)if(t->data[i])return 0;
 return 1;
}
static int mh_get(const mh_table *t,unsigned kind,unsigned pattern,unsigned lane,unsigned field){
 unsigned id;if(!mh_valid(t)||!mh_index(kind,pattern,lane,field,&id))return -1;return (t->data[id>>3]>>(id&7))&1u;
}
static int mh_put(mh_table *t,unsigned kind,unsigned pattern,unsigned lane,unsigned field,unsigned value){
 unsigned id;if(value>1||!mh_valid(t)||!mh_index(kind,pattern,lane,field,&id))return 0;
 t->data[id>>3]=(uint8_t)((t->data[id>>3]&~(1u<<(id&7)))|(value<<(id&7)));return 1;
}
/* Context block255 means no selected block. A child's zero never clears an
 * ancestor. Shared drum accent backing requires every sibling's ancestor and
 * parameter intent to be unioned, including siblings outside the edit scope. */
static int mh_path(const mh_table *t,unsigned field,unsigned block,unsigned pattern,unsigned lane){
 unsigned offset,module;
 if(!mh_valid(t)||(block>=192&&block!=255)||pattern>=32||!mh_field(field,lane,&offset,&module))return -1;
 return mh_get(t,MH_COMPOSITION,0,0,0)||
  (block<192&&mh_get(t,MH_BLOCK,block,0,0))||mh_get(t,MH_PATTERN,pattern,0,0)||
  mh_get(t,MH_LANE,pattern,lane,0)||mh_get(t,MH_MODULE,pattern,lane,module)||mh_get(t,MH_PARAMETER,pattern,lane,field);
}
static int mh_alias_path(const mh_table *t,unsigned field,unsigned block,unsigned pattern,unsigned lane){
 int value=mh_path(t,field,block,pattern,lane);if(value<0)return -1;
 if(field!=MH_ACCENT||lane>=22)return value;
 unsigned first=lane/11*11;
 for(unsigned sibling=first;sibling<first+11;sibling++)if(mh_path(t,field,block,pattern,sibling)>0)return 1;
 return 0;
}
static int mh_sound_path(const mh_table *t,unsigned lane,unsigned field){
 if(mh_get(t,MH_SOUND_PARAMETER,0,lane,field)<0)return -1;
 return mh_get(t,MH_COMPOSITION,0,0,0)||mh_get(t,MH_SOUNDS,0,0,0)||mh_get(t,MH_SOUND_LANE,0,lane,0)||mh_get(t,MH_SOUND_PARAMETER,0,lane,field);
}
static int mh_progress_path(const mh_table *t,unsigned block,unsigned field){
 if(mh_get(t,MH_PROGRESS_PARAMETER,block,0,field)<0)return -1;
 return mh_get(t,MH_COMPOSITION,0,0,0)||mh_get(t,MH_BLOCK,block,0,0)||mh_get(t,MH_PROGRESSION,0,0,0)||mh_get(t,MH_PROGRESS_BLOCK,block,0,0)||mh_get(t,MH_PROGRESS_PARAMETER,block,0,field);
}
static uint32_t mh_u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void mh_put32(uint8_t *p,uint32_t value){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(value>>(i*8));}
/* Standalone canonical framing, to be version-bound by a future project/bank
 * descriptor. The outer bank CRC remains responsible for data corruption. */
static int mh_pack(uint8_t *out,unsigned capacity,const mh_table *t){
 if(!out||capacity<MH_WIRE_BYTES||!mh_valid(t))return 0;
 mh_move(out+16,t->data,MH_DATA_BYTES);mh_put32(out,0x31484c4du);out[4]=1;out[5]=0;out[6]=(uint8_t)MH_WIRE_BYTES;out[7]=(uint8_t)(MH_WIRE_BYTES>>8);mh_put32(out+8,MH_BITS);mh_put32(out+12,1);return 1;
}
static int mh_wire_valid(const uint8_t *in,unsigned bytes){
 if(!in||bytes!=MH_WIRE_BYTES||mh_u32(in)!=0x31484c4du||in[4]!=1||in[5]||in[6]!=(uint8_t)MH_WIRE_BYTES||in[7]!=(uint8_t)(MH_WIRE_BYTES>>8)||mh_u32(in+8)!=MH_BITS||mh_u32(in+12)!=1)return 0;
 if((in[16+MH_BIT_BYTES-1]&0xc0u))return 0;
 for(unsigned i=MH_BIT_BYTES;i<MH_DATA_BYTES;i++)if(in[16+i])return 0;
 return 1;
}
static int mh_unpack(const uint8_t *in,unsigned bytes,mh_table *out){
 if(!out||!mh_wire_valid(in,bytes))return 0;
 mh_move(out->data,in+16,MH_DATA_BYTES);return 1;
}
