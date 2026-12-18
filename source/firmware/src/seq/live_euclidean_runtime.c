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
static uint8_t *record(unsigned p,unsigned v){return bank+32+(p*24+v)*21;}
void le_runtime_defaults(void){le_bank_defaults(bank,sizeof bank);revision=1;position=0;memset(owner,255,sizeof owner);memset(effective,0,sizeof effective);}
int le_runtime_get(unsigned p,unsigned v,le_voice *c){return revision&&p<32&&v<24&&le_record_decode(c,record(p,v));}
int le_runtime_set(unsigned p,unsigned v,const le_voice *c){uint8_t r[21];if(!revision||revision==UINT32_MAX||p>=32||v>=24||!le_record_encode(r,c))return 0;if(memcmp(record(p,v),r,21)){memcpy(record(p,v),r,21);revision++;}return 1;}
int le_runtime_import(const uint8_t *in,size_t n){le_bank_view view;if(!le_bank_open(&view,in,n))return 0;memcpy(bank,in,n);revision=view.generation;position=0;memset(owner,255,sizeof owner);return 1;}
int le_runtime_export(uint8_t *out,size_t n){if(!out||out==bank||n!=sizeof bank||!revision)return 0;memcpy(out,bank,n);return le_bank_seal(out,n,revision);}
uint32_t le_runtime_hash(uint32_t h){for(unsigned i=32;i<sizeof bank;i++)h=(h^bank[i])*16777619u;return h;}
void le_runtime_transport(int playing,int from_top){if(playing&&from_top){position=0;memset(owner,255,sizeof owner);}}
void le_runtime_pulse(int playing){if(playing&&position<=UINT64_MAX-4)position+=4;}
int le_runtime_boundary(unsigned p,unsigned v,unsigned family){
 le_voice c;le_voice_result r;uint8_t rates[RF_COUNT];unsigned count=0;
 if(v>=24||family>=RF_FAMILIES||p>=32||!revision)return 0;
 const uint8_t *packed=record(p,v);
 /* The private bank is validated by defaults/set/import. A disabled result
  * is never exposed by le_runtime_effective; invalidate activation without
  * decoding or evaluating stateless LFOs. The stored record stays intact. */
 if(!(packed[0]&1u)){effective[v].enabled=0;return 1;}
 if(!le_record_decode(&c,packed))return 0;
 unsigned adjusted=0;
 /* Persistent endpoints are stable division IDs; oscillator interpolates the
  * ordered policy list only. Never rewrite an endpoint when policy changes. */
 if(c.lfo[LE_RATE].enabled){count=rf_count(family);for(unsigned i=0;i<count;i++)rates[i]=(uint8_t)rf_ordered(family,i);le_lfo *l=&c.lfo[LE_RATE];unsigned a=rf_nearest(family,l->low),b=rf_nearest(family,l->high);adjusted=(a!=l->low||b!=l->high);for(unsigned i=0;i<count;i++){if(rates[i]==a)l->low=(uint8_t)i;if(rates[i]==b)l->high=(uint8_t)i;}}
 if(!le_voice_prepare(&r,&c,position,384,rates,count))return 0;
 r.clamped|=(uint8_t)(adjusted?4:0);effective[v]=r;owner[v]=(uint8_t)p;return 1;
}
const le_voice_result *le_runtime_effective(unsigned p,unsigned v){return v<24&&owner[v]==p&&effective[v].enabled?&effective[v]:0;}
int le_runtime_gate(unsigned p,unsigned v,unsigned step,int original){const le_voice_result *r=le_runtime_effective(p,v);return r?(int)((r->words[(step%r->length)>>5]>>((step%r->length)&31))&1u):original;}

uint32_t le_runtime_revision(void){return revision;}

int le_runtime_field(unsigned p,unsigned v,unsigned f,unsigned value){le_voice c;return le_runtime_get(p,v,&c)&&le_field_set(&c,f,value)&&le_runtime_set(p,v,&c);}

int le_runtime_matches(const uint8_t *in,size_t n){le_bank_view v;return le_bank_open(&v,in,n)&&!memcmp(bank+32,in+32,LE_BANK_BYTES-32);}
void le_runtime_touch(void){if(revision==1)revision=2;}

uint64_t le_runtime_position(void){return position;}

const uint8_t *le_runtime_bytes(void){return bank+32;}
