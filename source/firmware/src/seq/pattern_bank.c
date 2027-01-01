#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#include "pattern_bank.h"
#include <string.h>
/* Read only the bytes occupied by a packed field. */
static unsigned readbits(const uint8_t *p,unsigned *at,unsigned bits){
 unsigned shift=*at&7u,byte=*at>>3;
 unsigned x=p[byte];
 for(unsigned i=8;i<bits+shift;i+=8)x|=(unsigned)p[++byte]<<i;
 *at+=bits;
 return (x>>shift)&((1u<<bits)-1u);
}
static void writebits(uint8_t *p,unsigned *at,unsigned bits,unsigned x){for(unsigned i=0;i<bits;i++,(*at)++)p[*at>>3]|=((x>>i)&1u)<<(*at&7);}
/* le_voice is an explicitly checked byte ABI, shared by UI and NRPN. */
typedef char le_voice_byte_abi[(sizeof(le_voice)==33 && offsetof(le_voice,lfo)==5 && sizeof(le_lfo)==7)?1:-1];
static const uint8_t fields[33][3]={{1,0,1},{7,0,64},{6,1,64},{6,0,63},{5,0,28},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{7,0,64},{7,0,64},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{6,1,64},{6,1,64},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{6,0,63},{6,0,63},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{5,0,28},{5,0,28},{4,2,16}};
static int long_field(unsigned f){return f==1||f==2||f==3||f==9||f==10||f==16||f==17||f==23||f==24;}
int le_field_bounds(unsigned field,unsigned *lo,unsigned *hi){if(field>=33||!lo||!hi)return 0;*lo=fields[field][1];*hi=fields[field][2]+(long_field(field)?64u:0u);return 1;}
int le_field_set(le_voice *c,unsigned field,unsigned value){unsigned lo,hi;if(!c||!le_field_bounds(field,&lo,&hi)||value<lo||value>hi)return 0;((uint8_t *)c)[field]=(uint8_t)value;return 1;}
int le_record_encode(uint8_t out[LE_RECORD_BYTES],const le_voice *c){
 uint8_t b[LE_RECORD_BYTES]={0};unsigned at=0;if(!out||!c)return 0;
 for(unsigned i=0;i<33;i++){
  unsigned value=((const uint8_t *)c)[i],lo,hi;
  le_field_bounds(i,&lo,&hi);if(value<lo||value>hi)return 0;
 }
 writebits(b,&at,1,c->enabled);
 writebits(b,&at,7,c->base[LE_LENGTH]-1u);
 writebits(b,&at,7,c->base[LE_ROTATION]);
 writebits(b,&at,5,c->base[LE_RATE]);
 /* Three base-129 hit counts fit in 22 bits. Each LFO's shape, period
  * and levels fit in 13 bits. Together the whole record fits 21 bytes. */
 const le_lfo *hits=&c->lfo[LE_HITS];
 writebits(b,&at,22,(c->base[LE_HITS]*129u+hits->low)*129u+hits->high);
 for(unsigned q=0;q<4;q++){
  const le_lfo *l=&c->lfo[q];
  writebits(b,&at,1,l->enabled);
  writebits(b,&at,8,l->phase);
  writebits(b,&at,13,((l->shape*68u+l->period-1u)*15u)+l->levels-2u);
 }
 writebits(b,&at,7,c->lfo[LE_LENGTH].low-1u);
 writebits(b,&at,7,c->lfo[LE_LENGTH].high-1u);
 writebits(b,&at,7,c->lfo[LE_ROTATION].low);
 writebits(b,&at,7,c->lfo[LE_ROTATION].high);
 writebits(b,&at,5,c->lfo[LE_RATE].low);
 writebits(b,&at,5,c->lfo[LE_RATE].high);
 memcpy(out,b,sizeof b);return 1;
}
static int decode(le_voice *out,const uint8_t *in,unsigned version){
 le_voice c;unsigned at=0;if(!out||!in)return 0;
 if(version==4){
  c.enabled=(uint8_t)readbits(in,&at,1);
  c.base[LE_LENGTH]=(uint8_t)(readbits(in,&at,7)+1u);
  c.base[LE_ROTATION]=(uint8_t)readbits(in,&at,7);
  c.base[LE_RATE]=(uint8_t)readbits(in,&at,5);
  unsigned hits=readbits(in,&at,22);
  if(hits>=129u*129u*129u || c.base[LE_RATE]>28u)return 0;
  c.lfo[LE_HITS].high=(uint8_t)(hits%129u);hits/=129u;
  c.lfo[LE_HITS].low=(uint8_t)(hits%129u);
  c.base[LE_HITS]=(uint8_t)(hits/129u);
  for(unsigned q=0;q<4;q++){
   le_lfo *l=&c.lfo[q];
   l->enabled=(uint8_t)readbits(in,&at,1);
   l->phase=(uint8_t)readbits(in,&at,8);
   unsigned x=readbits(in,&at,13);
   if(x>=6u*68u*15u)return 0;
   l->levels=(uint8_t)(x%15u+2u);x/=15u;
   l->period=(uint8_t)(x%68u+1u);
   l->shape=(uint8_t)(x/68u);
  }
  c.lfo[LE_LENGTH].low=(uint8_t)(readbits(in,&at,7)+1u);
  c.lfo[LE_LENGTH].high=(uint8_t)(readbits(in,&at,7)+1u);
  c.lfo[LE_ROTATION].low=(uint8_t)readbits(in,&at,7);
  c.lfo[LE_ROTATION].high=(uint8_t)readbits(in,&at,7);
  c.lfo[LE_RATE].low=(uint8_t)readbits(in,&at,5);
  c.lfo[LE_RATE].high=(uint8_t)readbits(in,&at,5);
  if(c.lfo[LE_RATE].low>28u || c.lfo[LE_RATE].high>28u)return 0;
  *out=c;return 1;
 }
 if(in[20]&224u)return 0;
 for(unsigned i=0;i<33;i++){
  unsigned value=readbits(in,&at,fields[i][0])+fields[i][1];
  if(value>fields[i][2])return 0;
  ((uint8_t *)&c)[i]=(uint8_t)value;
 }
 for(unsigned q=0;q<4;q++){
  c.lfo[q].shape|=(uint8_t)(((in[20]>>(q+1))&1u)<<2);
  if(c.lfo[q].shape>(version==1?LE_STEPPED:LE_ROUNDED))return 0;
 }
 *out=c;return 1;
}
int le_record_decode(le_voice *out,const uint8_t in[LE_RECORD_BYTES]){return decode(out,in,4);}
static uint32_t crc(const uint8_t *p,size_t n){return x0x_crc32_continue(0,p,n);}
static uint32_t get32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
static void header(uint8_t *p,uint32_t generation){memset(p,0,32);memcpy(p,"LEF4",4);p[4]=4;p[6]=32;put32(p+8,LE_BANK_BYTES);put32(p+12,generation);put32(p+16,crc(p+32,LE_BANK_BYTES-32));p[24]=LE_RECORD_BYTES;p[25]=32;p[26]=24;p[27]=4;put32(p+20,crc(p,32));}
int le_bank_seal(uint8_t *out,size_t bytes,uint32_t generation){le_voice c;if(!out||bytes!=LE_BANK_BYTES||!generation)return 0;for(unsigned i=0;i<768;i++)if(!le_record_decode(&c,out+32+i*LE_RECORD_BYTES))return 0;header(out,generation);return 1;}
int le_bank_defaults(uint8_t *out,size_t bytes){
 if(!out||bytes!=LE_BANK_BYTES)return 0;le_voice c={0};c.base[0]=4;c.base[1]=16;for(unsigned i=0;i<4;i++){c.lfo[i].period=8;c.lfo[i].levels=4;c.lfo[i].low=c.lfo[i].high=c.base[i];}uint8_t record[LE_RECORD_BYTES];if(!le_record_encode(record,&c))return 0;for(unsigned i=0;i<768;i++)memcpy(out+32+i*LE_RECORD_BYTES,record,sizeof record);header(out,1);return 1;
}
int le_bank_open(le_bank_view *out,const uint8_t *bank,size_t bytes){
 if(!out||!bank||bytes!=LE_BANK_BYTES)return 0;
 const unsigned version=bank[4],stride=LE_RECORD_BYTES;
 if((version!=1&&version!=2&&version!=4)||memcmp(bank,"LEF",3)||bank[3]!='0'+version||bank[5]||bank[6]!=32||bank[7]||get32(bank+8)!=bytes||!get32(bank+12)||bank[24]!=stride||bank[25]!=32||bank[26]!=24||bank[27]!=4||get32(bank+28))return 0;
 uint8_t h[32];memcpy(h,bank,32);uint32_t expected=get32(h+20);put32(h+20,0);if(expected!=crc(h,32)||get32(bank+16)!=crc(bank+32,bytes-32))return 0;
 le_voice c;for(unsigned i=0;i<768;i++){
  const uint8_t *r=bank+32+i*stride;if(!decode(&c,r,version)||(version==1&&(r[20]&254u)))return 0;
 }
 le_bank_view next={bank+32,get32(bank+12),version};*out=next;return 1;
}
int le_bank_get(const le_bank_view *v,unsigned pattern,unsigned voice,le_voice *out){
 if(!v||!v->records||!v->generation||pattern>=32||voice>=24)return 0;
 return decode(out,v->records+(pattern*24+voice)*LE_RECORD_BYTES,v->version);
}
int le_bank_patch(uint8_t *out,size_t bytes,const le_bank_view *v,unsigned pattern,unsigned voice,const le_voice *c){
 uint8_t record[LE_RECORD_BYTES];if(!out||bytes!=LE_BANK_BYTES||!v||!v->records||!v->generation||v->generation==UINT32_MAX||pattern>=32||voice>=24||!le_record_encode(record,c))return 0;
 uintptr_t a=(uintptr_t)out,b=(uintptr_t)v->records-32;if(a<b+bytes&&b<a+bytes)return 0;
 if(v->version==4)memcpy(out,v->records-32,bytes);
 else for(unsigned i=0;i<768;i++){
  le_voice old;if(!le_bank_get(v,i/24,i%24,&old)||!le_record_encode(out+32+i*LE_RECORD_BYTES,&old))return 0;
 }
 memcpy(out+32+(pattern*24+voice)*LE_RECORD_BYTES,record,sizeof record);header(out,v->generation+1);return 1;
}

#ifdef X0X_SHARED_CRC32
uint32_t x0x_crc32_continue(uint32_t c,const void *data,size_t n){
 const uint8_t *p=data;c=~c;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;
}
#endif
