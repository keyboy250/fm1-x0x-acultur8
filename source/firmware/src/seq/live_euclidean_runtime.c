/* SPDX-License-Identifier: GPL-3.0-only */
#include "live_euclidean_runtime.h"
#include "rate_families.h"
#include <string.h>
#ifndef X0X_HOST
#define LE_BANK_SECTION __attribute__((section(".le_pattern_bank")))
#else
#define LE_BANK_SECTION
#endif
static uint8_t bank[LE_BANK_BYTES] LE_BANK_SECTION;
static le_voice_result effective[24];
static uint8_t owner[24];
static uint32_t revision;
static uint64_t position;
static uint8_t *record(unsigned p,unsigned v){return bank+32+(p*24+v)*LE_RECORD_BYTES;}
void le_runtime_defaults(void){le_bank_defaults(bank,sizeof bank);revision=1;position=0;memset(owner,255,sizeof owner);memset(effective,0,sizeof effective);}
int le_runtime_get(unsigned p,unsigned v,le_voice *c){return revision&&p<32&&v<24&&le_record_decode(c,record(p,v));}
int le_runtime_set(unsigned p,unsigned v,const le_voice *c){uint8_t r[LE_RECORD_BYTES];if(!revision||revision==UINT32_MAX||p>=32||v>=24||!le_record_encode(r,c))return 0;if(memcmp(record(p,v),r,sizeof r)){memcpy(record(p,v),r,sizeof r);revision++;}return 1;}
int le_runtime_import(const uint8_t *in,size_t n){
 le_bank_view view;if(!le_bank_open(&view,in,n))return 0;
 if(view.version==4)memcpy(bank,in,n);
 else for(unsigned p=0;p<32;p++)for(unsigned v=0;v<24;v++){
  le_voice old;le_bank_get(&view,p,v,&old);le_record_encode(record(p,v),&old);
 }
 revision=view.generation;position=0;memset(owner,255,sizeof owner);return 1;
}
int le_runtime_export(uint8_t *out,size_t n){if(!out||out==bank||n!=sizeof bank||!revision)return 0;memcpy(out,bank,n);return le_bank_seal(out,n,revision);}
uint32_t le_runtime_hash(uint32_t h){for(unsigned i=32;i<sizeof bank;i++)h=(h^bank[i])*16777619u;return h;}
void le_runtime_transport(int playing,int from_top){if(playing&&from_top){position=0;memset(owner,255,sizeof owner);}}
void le_runtime_pulse(int playing){if(playing&&position<=UINT64_MAX-4)position+=4;}
static int prepare(unsigned p,unsigned v,unsigned family,uint64_t ticks,le_voice_result *result){
 le_voice c;uint8_t rates[RF_COUNT];unsigned count=0;
 if(family>=RF_FAMILIES||!le_runtime_get(p,v,&c)||!c.enabled)return 0;
 unsigned adjusted=0;
 /* Persistent endpoints are stable division IDs; oscillator interpolates the
  * ordered policy list only. Never rewrite an endpoint when policy changes. */
 if(c.lfo[LE_RATE].enabled){count=rf_count(family);for(unsigned i=0;i<count;i++)rates[i]=(uint8_t)rf_ordered(family,i);le_lfo *l=&c.lfo[LE_RATE];unsigned a=rf_nearest(family,l->low),b=rf_nearest(family,l->high);adjusted=(a!=l->low||b!=l->high);for(unsigned i=0;i<count;i++){if(rates[i]==a)l->low=(uint8_t)i;if(rates[i]==b)l->high=(uint8_t)i;}}
 if(!le_voice_prepare(result,&c,ticks,384,rates,count))return 0;
 result->clamped|=(uint8_t)(adjusted?4:0);return 1;
}
int le_runtime_boundary(unsigned p,unsigned v,unsigned family){
 if(v>=24||family>=RF_FAMILIES||p>=32||!revision)return 0;
 if(!(record(p,v)[0]&1u)){effective[v].enabled=0;return 1;}
 if(!prepare(p,v,family,position,&effective[v]))return 0;
 owner[v]=(uint8_t)p;return 1;
}
int le_runtime_preview(unsigned p,unsigned v,unsigned family,le_voice_result *result){return prepare(p,v,family,0,result);}
const le_voice_result *le_runtime_effective(unsigned p,unsigned v){return v<24&&owner[v]==p&&effective[v].enabled?&effective[v]:0;}
int le_runtime_gate(unsigned p,unsigned v,unsigned step,int original){const le_voice_result *r=le_runtime_effective(p,v);return r?(int)((r->words[(step%r->length)>>5]>>((step%r->length)&31))&1u):original;}

uint32_t le_runtime_revision(void){return revision;}

int le_runtime_field(unsigned p,unsigned v,unsigned f,unsigned value){le_voice c;return le_runtime_get(p,v,&c)&&le_field_set(&c,f,value)&&le_runtime_set(p,v,&c);}

int le_runtime_matches(const uint8_t *in,size_t n){
 le_bank_view view;if(!le_bank_open(&view,in,n))return 0;
 if(view.version==4)return !memcmp(bank+32,view.records,LE_BANK_BYTES-32);
 for(unsigned p=0;p<32;p++)for(unsigned v=0;v<24;v++){
  le_voice saved,current;
  if(!le_bank_get(&view,p,v,&saved)||!le_runtime_get(p,v,&current)||memcmp(&saved,&current,sizeof saved))return 0;
 }
 return 1;
}
void le_runtime_touch(void){if(revision==1)revision=2;}

void le_runtime_invalidate(unsigned p,unsigned v){if(v<24&&owner[v]==p)effective[v].enabled=0;}

uint64_t le_runtime_position(void){return position;}

const uint8_t *le_runtime_bytes(void){return bank+32;}

