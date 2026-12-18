/* Component only: native allocation/format/adapters remain unbound. */
#pragma once
#include "hierarchy_locks.h"
#include "extended_locks.h"
#include "registry_specialised.h"
typedef struct {mx_table base;uint8_t special[SX_EXT_BYTES];} sx_table;
typedef char sx_size[(sizeof(sx_table)==SX_DATA_BYTES)?1:-1];
typedef struct {const uint8_t *patterns;unsigned blocks,stride;} sx_context;
static int sx_suffix_valid(const uint8_t *p){
 unsigned used=(SX_NEW_BITS+7)/8,tail=SX_NEW_BITS%8;
 if(tail&&(p[used-1]&~((1u<<tail)-1u)))return 0;
 for(unsigned i=used;i<SX_EXT_BYTES;i++)if(p[i])return 0;return 1;
}
static void sx_defaults(sx_table *t){mx_defaults(&t->base);for(unsigned i=0;i<SX_EXT_BYTES;i++)t->special[i]=0;}
static int sx_valid(const sx_table *t){return t&&mx_valid(&t->base)&&sx_suffix_valid(t->special);}
static unsigned sx_raw(const sx_table *t,unsigned id){return id<SX_START?mx_raw(&t->base,id):(t->special[(id-SX_START)>>3]>>((id-SX_START)&7))&1u;}
static int sx_get(const sx_table *t,unsigned id){return !sx_valid(t)||id>=SX_BITS?-1:(int)sx_raw(t,id);}
static int sx_put(sx_table *t,unsigned id,unsigned value){
 if(!sx_valid(t)||id>=SX_BITS||value>1)return 0;if(id<SX_START)return mx_put(&t->base,id,value);
 unsigned bit=id-SX_START;uint8_t *p=&t->special[bit>>3];*p=(uint8_t)((*p&~(1u<<(bit&7)))|(value<<(bit&7)));return 1;
}
static int sx_legacy_module(const sx_table *t,const sx_node *r,unsigned pattern,unsigned lane){
 if(SX_NODE_DOMAIN(r)==SXD_PHASE||SX_NODE_DOMAIN(r)==SXD_HYBRID||SX_NODE_DOMAIN(r)==SXD_MODULATION)return (int)mx_raw(&t->base,5894+lane*3);
 if(SX_NODE_DOMAIN(r)==SXD_FOLD||SX_NODE_DOMAIN(r)==SXD_ARP||SX_NODE_DOMAIN(r)==SXD_MELODY)return (int)mx_raw(&t->base,993+pattern*28+24+lane-22);
 if(SX_NODE_DOMAIN(r)==SXD_SWING||SX_NODE_DOMAIN(r)==SXD_TIMING)return (int)mx_raw(&t->base,993+pattern*28+lane);
 return 0;
}
/* Shared settings conservatively inherit every referencing pattern/lane;
 * pattern-local values inherit only their own pattern and referencing blocks.
 * MIDI/BREAK part4 remains stored but is never treated as a main sound lane. */
static int sx_path(const sx_table *t,unsigned record,const sx_context *ctx,unsigned block){
 if(!sx_valid(t)||record>=SX_RECORDS||!ctx||ctx->blocks>192||ctx->stride<4||(!ctx->patterns&&ctx->blocks)||(block>=192&&block!=255))return -1;
 if(block<192&&block>=ctx->blocks)return -2;
 const sx_node *r=&sx_nodes[record];
 if(block<192){unsigned referenced=0;for(unsigned lane=0;lane<24;lane++)if(LOCK_NODE_LANES(r)&(1u<<lane)){unsigned part=lane<22?lane/11:lane-20,p=ctx->patterns[block*ctx->stride+part];if(p<32&&(SX_NODE_PATTERN(r)==65535||SX_NODE_PATTERN(r)==p))referenced=1;}if(!referenced)return -2;}
 if(sx_raw(t,0)||sx_raw(t,SX_NODE_MODULE(r))||sx_raw(t,SX_NODE_ID(r)))return 1;
 int sound=SX_NODE_DOMAIN(r)==SXD_PHASE||SX_NODE_DOMAIN(r)==SXD_HYBRID||SX_NODE_DOMAIN(r)==SXD_MODULATION;
 if(sound&&sx_raw(t,MH_SOUNDS_START))return 1;
 for(unsigned lane=0;lane<24;lane++)if(LOCK_NODE_LANES(r)&(1u<<lane)){
  if(sound&&sx_raw(t,MH_SOUND_LANES_START+lane))return 1;
  for(unsigned p=0;p<32;p++)if(SX_NODE_PATTERN(r)==65535||SX_NODE_PATTERN(r)==p){if(sx_raw(t,193+p)||sx_raw(t,225+p*24+lane)||sx_legacy_module(t,r,p,lane))return 1;}
  unsigned part=lane<22?lane/11:lane-20;
  for(unsigned b=0;b<ctx->blocks;b++){unsigned p=ctx->patterns[b*ctx->stride+part];if(p<32&&(SX_NODE_PATTERN(r)==65535||SX_NODE_PATTERN(r)==p)&&sx_raw(t,1+b))return 1;}
 }
 return 0;
}
static int sx_pack(uint8_t *out,unsigned capacity,const sx_table *t){
 if(!out||capacity<SX_WIRE_BYTES||!sx_valid(t))return 0;mh_move(out+16,(const uint8_t *)t,SX_DATA_BYTES);mh_put32(out,0x31484c4du);out[4]=3;out[5]=0;out[6]=(uint8_t)SX_WIRE_BYTES;out[7]=(uint8_t)(SX_WIRE_BYTES>>8);mh_put32(out+8,SX_BITS);mh_put32(out+12,3);return 1;
}
/* Conservative write-set guard for the observed family/override aliases.
 * Future adapters must compare the candidate's actual changed fields before
 * choosing a narrower disjoint write set; this alone is not operation binding. */
static int sx_alias_path(const sx_table *t,unsigned record,const sx_context *ctx,unsigned block){
 int value=sx_path(t,record,ctx,block);if(value!=0)return value;
 for(unsigned i=0;i<SX_ALIAS_PAIRS;i++)if(sx_alias_pairs[i][0]==record||sx_alias_pairs[i][1]==record){unsigned other=sx_alias_pairs[i][0]==record?sx_alias_pairs[i][1]:sx_alias_pairs[i][0];value=sx_path(t,other,ctx,block);if(value!=0)return value;}
 return 0;
}
static int sx_wire_valid(const uint8_t *in,unsigned bytes){
 if(!in||bytes!=SX_WIRE_BYTES||mh_u32(in)!=0x31484c4du||in[4]!=3||in[5]||in[6]!=(uint8_t)SX_WIRE_BYTES||in[7]!=(uint8_t)(SX_WIRE_BYTES>>8)||mh_u32(in+8)!=SX_BITS||mh_u32(in+12)!=3)return 0;
 const uint8_t *base=in+16;
 if(base[MH_BIT_BYTES-1]&0xc0u)return 0;for(unsigned i=MH_BIT_BYTES;i<MH_DATA_BYTES;i++)if(base[i])return 0;
 unsigned used=(MX_NEW_BITS+7)/8,tail=MX_NEW_BITS%8;
 if(tail&&(base[MH_DATA_BYTES+used-1]&~((1u<<tail)-1u)))return 0;
 for(unsigned i=used;i<MX_EXT_BYTES;i++)if(base[MH_DATA_BYTES+i])return 0;
 return sx_suffix_valid(base+MX_DATA_BYTES);
}
static int sx_unpack(const uint8_t *in,unsigned bytes,sx_table *out){
 if(!out)return 0;
 if(bytes==MH_WIRE_BYTES||bytes==MX_WIRE_BYTES){if(!mx_unpack(in,bytes,&out->base))return 0;for(unsigned i=0;i<SX_EXT_BYTES;i++)out->special[i]=0;return 1;}
 if(!sx_wire_valid(in,bytes))return 0;mh_move((uint8_t *)out,in+16,SX_DATA_BYTES);return 1;
}
