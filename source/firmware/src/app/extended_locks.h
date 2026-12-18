/* Component only. Include the unchanged native hierarchy_locks.h first. */
#pragma once
#include "registry_data.h"
typedef struct {mh_table legacy;uint8_t extension[MX_EXT_BYTES];} mx_table;
typedef char mx_table_size[(sizeof(mx_table)==MX_DATA_BYTES)?1:-1];
static void mx_defaults(mx_table *t){mh_defaults(&t->legacy);for(unsigned i=0;i<MX_EXT_BYTES;i++)t->extension[i]=0;}
static int mx_valid(const mx_table *t){
 if(!t||!mh_valid(&t->legacy))return 0;
 unsigned used=(MX_NEW_BITS+7)/8,tail=MX_NEW_BITS%8;
 if(tail&&(t->extension[used-1]&~((1u<<tail)-1u)))return 0;
 for(unsigned i=used;i<MX_EXT_BYTES;i++)if(t->extension[i])return 0;return 1;
}
static unsigned mx_raw(const mx_table *t,unsigned id){return id<MH_BITS?(t->legacy.data[id>>3]>>(id&7))&1u:(t->extension[(id-MH_BITS)>>3]>>((id-MH_BITS)&7))&1u;}
static int mx_get(const mx_table *t,unsigned id){return !mx_valid(t)||id>=MX_BITS?-1:(int)mx_raw(t,id);}
static int mx_put(mx_table *t,unsigned id,unsigned value){
 if(!mx_valid(t)||id>=MX_BITS||value>1)return 0;
 uint8_t *byte=id<MH_BITS?&t->legacy.data[id>>3]:&t->extension[(id-MH_BITS)>>3];unsigned bit=id<MH_BITS?id&7:(id-MH_BITS)&7;
 *byte=(uint8_t)((*byte&~(1u<<bit))|(value<<bit));return 1;
}
static int mx_macro(unsigned record){for(unsigned group=0;group<3;group++)if(mx_macro_records[group][1]==record)return (int)group;return -1;}
static int mx_leaf_locked(const mx_table *t,unsigned record){
 if(mx_raw(t,MX_NODE_ID(&mx_nodes[record])))return 1;
 /* A locked macro protects its complete write set. A locked direct child
  * does not unnecessarily lock a different independent direct child. */
 for(unsigned group=0;group<3;group++)if(mx_raw(t,MX_NODE_ID(&mx_nodes[mx_macro_records[group][1]])))
  for(unsigned i=1;i<=mx_macro_records[group][0];i++)if(mx_macro_records[group][i]==record)return 1;
 return 0;
}
static int mx_path(const mx_table *t,unsigned record,unsigned block){
 if(!mx_valid(t)||record>=MX_RECORDS||(block>=192&&block!=255))return -1;
 const mx_node *r=&mx_nodes[record];if(mx_raw(t,0)||mx_raw(t,MX_NODE_MODULE(r)))return 1;
 if(MX_NODE_KIND(r)==2){
  if((block<192&&mx_raw(t,1+block))||mx_raw(t,193+MX_NODE_PATTERN(r))||mx_raw(t,225+MX_NODE_PATTERN(r)*24+MX_NODE_LANE(r)))return 1;
 }else{
  if(mx_raw(t,MH_SOUNDS_START))return 1;
  for(unsigned lane=0;lane<24;lane++)if((MX_NODE_LANES(r)&(1u<<lane))&&mx_raw(t,MH_SOUND_LANES_START+lane))return 1;
 }
 int group=mx_macro(record);
 if(group>=0){for(unsigned i=1;i<=mx_macro_records[group][0];i++)if(mx_leaf_locked(t,mx_macro_records[group][i]))return 1;return 0;}
 return mx_leaf_locked(t,record);
}
static int mx_pack(uint8_t *out,unsigned capacity,const mx_table *t){
 if(!out||capacity<MX_WIRE_BYTES||!mx_valid(t))return 0;
 mh_move(out+16,(const uint8_t *)t,MX_DATA_BYTES);mh_put32(out,0x31484c4du);out[4]=2;out[5]=0;out[6]=(uint8_t)MX_WIRE_BYTES;out[7]=(uint8_t)(MX_WIRE_BYTES>>8);mh_put32(out+8,MX_BITS);mh_put32(out+12,2);return 1;
}
static int mx_wire_valid(const uint8_t *in,unsigned bytes){
 if(!in||bytes!=MX_WIRE_BYTES||mh_u32(in)!=0x31484c4du||in[4]!=2||in[5]||in[6]!=(uint8_t)MX_WIRE_BYTES||in[7]!=(uint8_t)(MX_WIRE_BYTES>>8)||mh_u32(in+8)!=MX_BITS||mh_u32(in+12)!=2)return 0;
 /* Bytewise canonical validation also supports an unaligned wire buffer. */
 if(in[16+MH_BIT_BYTES-1]&0xc0u)return 0;for(unsigned i=MH_BIT_BYTES;i<MH_DATA_BYTES;i++)if(in[16+i])return 0;
 unsigned used=(MX_NEW_BITS+7)/8,tail=MX_NEW_BITS%8;
 if(tail&&(in[16+MH_DATA_BYTES+used-1]&~((1u<<tail)-1u)))return 0;
 for(unsigned i=used;i<MX_EXT_BYTES;i++)if(in[16+MH_DATA_BYTES+i])return 0;return 1;
}
static int mx_unpack(const uint8_t *in,unsigned bytes,mx_table *out){
 if(!out)return 0;
 if(bytes==MH_WIRE_BYTES){if(!mh_wire_valid(in,bytes))return 0;mh_move(out->legacy.data,in+16,MH_DATA_BYTES);for(unsigned i=0;i<MX_EXT_BYTES;i++)out->extension[i]=0;return 1;}
 if(!mx_wire_valid(in,bytes))return 0;mh_move((uint8_t *)out,in+16,MX_DATA_BYTES);return 1;
}
