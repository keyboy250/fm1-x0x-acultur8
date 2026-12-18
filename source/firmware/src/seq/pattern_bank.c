#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#include "pattern_bank.h"
#include <string.h>
/* All packed fields are1..8 bits. Read the second byte only when the
 * field crosses a byte boundary; never read past the21-byte record. */
static unsigned readbits(const uint8_t *p,unsigned *at,unsigned bits){
 unsigned shift=*at&7u,byte=*at>>3;
 unsigned x=(unsigned)p[byte]>>shift;
 if(bits+shift>8u)x|=(unsigned)p[byte+1]<<(8u-shift);
 *at+=bits;
 return x&((1u<<bits)-1u);
}
static void writebits(uint8_t *p,unsigned *at,unsigned bits,unsigned x){for(unsigned i=0;i<bits;i++,(*at)++)p[*at>>3]|=((x>>i)&1u)<<(*at&7);}
/* le_voice is an explicitly checked byte ABI, shared by UI and NRPN. */
typedef char le_voice_byte_abi[(sizeof(le_voice)==33 && offsetof(le_voice,lfo)==5 && sizeof(le_lfo)==7)?1:-1];
static const uint8_t fields[33][3]={{1,0,1},{7,0,64},{6,1,64},{6,0,63},{5,0,28},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{7,0,64},{7,0,64},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{6,1,64},{6,1,64},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{6,0,63},{6,0,63},{4,2,16},{1,0,1},{2,0,5},{7,1,68},{8,0,255},{5,0,28},{5,0,28},{4,2,16}};
int le_field_bounds(unsigned field,unsigned *lo,unsigned *hi){if(field>=33||!lo||!hi)return 0;*lo=fields[field][1];*hi=fields[field][2];return 1;}
int le_field_set(le_voice *c,unsigned field,unsigned value){unsigned lo,hi;if(!c||!le_field_bounds(field,&lo,&hi)||value<lo||value>hi)return 0;((uint8_t *)c)[field]=(uint8_t)value;return 1;}
int le_record_encode(uint8_t out[21],const le_voice *c){
 uint8_t b[21]={0};unsigned at=0;if(!out||!c)return 0;
 for(unsigned i=0;i<33;i++){unsigned value=((const uint8_t *)c)[i],lo=fields[i][1];if(value<lo||value>fields[i][2])return 0;writebits(b,&at,fields[i][0],value-lo);}
 for(unsigned q=0;q<4;q++)b[20]|=(uint8_t)((c->lfo[q].shape>>2)<<(q+1));
 memcpy(out,b,21);return 1;
}
int le_record_decode(le_voice *out,const uint8_t in[21]){
 le_voice c;unsigned at=0;if(!out||!in||(in[20]&224u))return 0;
 for(unsigned i=0;i<33;i++){unsigned value=readbits(in,&at,fields[i][0])+fields[i][1];if(value>fields[i][2])return 0;((uint8_t *)&c)[i]=(uint8_t)value;}
 for(unsigned q=0;q<4;q++){c.lfo[q].shape|=(uint8_t)(((in[20]>>(q+1))&1u)<<2);if(c.lfo[q].shape>LE_ROUNDED)return 0;}
 *out=c;return 1;
}
static uint32_t crc(const uint8_t *p,size_t n){return x0x_crc32_continue(0,p,n);}
static uint32_t get32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void put32(uint8_t *p,uint32_t x){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(x>>(8*i));}
static void header(uint8_t *p,uint32_t generation){memset(p,0,32);memcpy(p,"LEF2",4);p[4]=2;p[6]=32;put32(p+8,LE_BANK_BYTES);put32(p+12,generation);put32(p+16,crc(p+32,LE_BANK_BYTES-32));p[24]=21;p[25]=32;p[26]=24;p[27]=4;put32(p+20,crc(p,32));}
int le_bank_seal(uint8_t *out,size_t bytes,uint32_t generation){le_voice c;if(!out||bytes!=LE_BANK_BYTES||!generation)return 0;for(unsigned i=0;i<768;i++)if(!le_record_decode(&c,out+32+i*21))return 0;header(out,generation);return 1;}
int le_bank_defaults(uint8_t *out,size_t bytes){
 if(!out||bytes!=LE_BANK_BYTES)return 0;le_voice c={0};c.base[0]=4;c.base[1]=16;for(unsigned i=0;i<4;i++){c.lfo[i].period=8;c.lfo[i].levels=4;c.lfo[i].low=c.lfo[i].high=c.base[i];}uint8_t record[21];if(!le_record_encode(record,&c))return 0;for(unsigned i=0;i<768;i++)memcpy(out+32+i*21,record,21);header(out,1);return 1;
}
int le_bank_open(le_bank_view *out,const uint8_t *bank,size_t bytes){
 if(!out||!bank||bytes!=LE_BANK_BYTES||(bank[4]!=1&&bank[4]!=2)||memcmp(bank,bank[4]==1?"LEF1":"LEF2",4)||bank[5]||bank[6]!=32||bank[7]||get32(bank+8)!=LE_BANK_BYTES||!get32(bank+12)||bank[24]!=21||bank[25]!=32||bank[26]!=24||bank[27]!=4||get32(bank+28))return 0;
 uint8_t h[32];memcpy(h,bank,32);uint32_t expected=get32(h+20);put32(h+20,0);if(expected!=crc(h,32)||get32(bank+16)!=crc(bank+32,bytes-32))return 0;
 le_voice c;for(unsigned i=0;i<768;i++){
  const uint8_t *r=bank+32+i*21;if(!le_record_decode(&c,r))return 0;
  if(bank[4]==1){if(r[20]&254u)return 0;for(unsigned q=0;q<4;q++)if(c.lfo[q].shape>LE_STEPPED)return 0;}
 }
 le_bank_view next={bank+32,get32(bank+12)};*out=next;return 1;
}
int le_bank_get(const le_bank_view *v,unsigned pattern,unsigned voice,le_voice *out){return v&&v->records&&v->generation&&pattern<32&&voice<24?le_record_decode(out,v->records+(pattern*24+voice)*21):0;}
int le_bank_patch(uint8_t *out,size_t bytes,const le_bank_view *v,unsigned pattern,unsigned voice,const le_voice *c){
 uint8_t record[21];if(!out||bytes!=LE_BANK_BYTES||!v||!v->records||!v->generation||v->generation==UINT32_MAX||pattern>=32||voice>=24||!le_record_encode(record,c))return 0;
 uintptr_t a=(uintptr_t)out,b=(uintptr_t)v->records-32;if(a<b+bytes&&b<a+bytes)return 0;
 memcpy(out,v->records-32,bytes);memcpy(out+32+(pattern*24+voice)*21,record,21);header(out,v->generation+1);return 1;
}

#ifdef X0X_SHARED_CRC32
uint32_t x0x_crc32_continue(uint32_t c,const void *data,size_t n){
 const uint8_t *p=data;c=~c;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;
}
#endif
