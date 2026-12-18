/* Private offline adapter under qualification. Not bound to target flash hooks.
 * All nine sectors have legacy USR ownership; a verified external backup and
 * device-specific manifest are mandatory before enabling this on a device. */
#pragma once
#include "wide_lock_transaction.h"
enum {NWO_BASE=0xea000,NWO_BANK_BYTES=2*WL_BANK,NWO_JOURNAL=0xf2000,
      NWO_END=0xf3000,NWO_BYTES=NWO_END-NWO_BASE,NWO_RECORD=96};
#define NWO_MAGIC 0x314f5758u
typedef struct {
 uint32_t head_crc,legacy_crc;
 uint8_t backup_sha256[32];
} nwo_manifest;
typedef struct {
 void *ctx;
 int (*read)(void *,uint32_t,void *,unsigned);
 int (*erase)(void *,uint32_t);
 int (*program)(void *,uint32_t,const void *,unsigned);
 uint8_t *scratch;unsigned scratch_bytes;
 unsigned lease,admitted,poisoned;
} nwo_owner;
static int nwo_ready(const nwo_owner *o){return o&&o->read&&o->erase&&o->program&&o->scratch&&o->scratch_bytes>=256;}
static int nwo_crc(nwo_owner *o,uint32_t off,unsigned n,uint32_t *out){
 uint32_t crc=~0u;while(n){unsigned k=n>256?256:n;
  if(o->read(o->ctx,off,o->scratch,k))return WT_IO;
  crc=wt_crc_add(crc,o->scratch,k);off+=k;n-=k;
 }*out=~crc;return WL_OK;
}
static int nwo_blank(nwo_owner *o,uint32_t off,unsigned n){
 while(n){unsigned k=n>256?256:n;if(o->read(o->ctx,off,o->scratch,k))return WT_IO;
  for(unsigned i=0;i<k;i++)if(o->scratch[i]!=255)return WT_FOREIGN;
  off+=k;n-=k;
 }return WL_OK;
}
static void nwo_record(uint8_t *h,const nwo_manifest *m){
 memset(h,0,NWO_RECORD);wl_put32(h,NWO_MAGIC);h[4]=1;h[5]=3;h[6]=NWO_RECORD;
 wl_put32(h+8,NWO_BASE);wl_put32(h+12,NWO_BANK_BYTES);wl_put32(h+16,NWO_JOURNAL);
 wl_put32(h+20,m->head_crc);wl_put32(h+24,m->legacy_crc);memcpy(h+28,m->backup_sha256,32);
 wl_put32(h+92,wl_crc(h,92));
}
/* Claim marker commits before bank erasure. State3 means owned initialization;
 * state1 means ready. That one-way NOR bit transition excludes the state byte
 * from semantic CRC variation by restoring its canonical value before checking.
 * A partial/invalid marker never authorizes erasure on restart. */
static int nwo_open(nwo_owner *o,const nwo_manifest *m){
 if(o)o->admitted=o->poisoned=0;
 if(!nwo_ready(o)||!m||!o->lease)return WL_INVALID;
 unsigned digest=0;for(unsigned i=0;i<32;i++)digest|=m->backup_sha256[i];if(!digest)return WT_FOREIGN;
 uint32_t crc;int rc=nwo_crc(o,0,1024,&crc);if(rc)return rc;if(crc!=m->head_crc)return WT_FOREIGN;
 uint8_t expected[NWO_RECORD],h[NWO_RECORD];nwo_record(expected,m);
 if(o->read(o->ctx,NWO_JOURNAL,h,sizeof h))return WT_IO;
 unsigned state=h[5];
 if(wl_u32(h)==NWO_MAGIC){
  if(h[4]!=1||h[6]!=NWO_RECORD||h[7])return WL_UNSUPPORTED;
  if(state!=1&&state!=3)return WT_FOREIGN;
  h[5]=3;if(memcmp(h,expected,sizeof h))return WT_FOREIGN;
  rc=nwo_blank(o,NWO_JOURNAL+NWO_RECORD,WL_SECTOR-NWO_RECORD);if(rc)return rc;
 }else{
  rc=nwo_crc(o,NWO_BASE,NWO_BYTES,&crc);if(rc)return rc;if(crc!=m->legacy_crc)return WT_FOREIGN;
  if(o->erase(o->ctx,NWO_JOURNAL))return WT_IO;
  rc=nwo_blank(o,NWO_JOURNAL,WL_SECTOR);if(rc)return rc;
  if(o->program(o->ctx,NWO_JOURNAL,expected,sizeof expected))return WT_IO;
  if(o->read(o->ctx,NWO_JOURNAL,h,sizeof h)||memcmp(h,expected,sizeof h))return WT_IO;
  state=3;
 }
 if(state==3){
  for(unsigned i=0;i<NWO_BANK_BYTES;i+=WL_SECTOR){
   if(o->erase(o->ctx,NWO_BASE+i))return WT_IO;
   rc=nwo_blank(o,NWO_BASE+i,WL_SECTOR);if(rc)return rc;
  }
  const uint8_t ready=1;if(o->program(o->ctx,NWO_JOURNAL+5,&ready,1))return WT_IO;
  if(o->read(o->ctx,NWO_JOURNAL,h,sizeof h))return WT_IO;
  expected[5]=1;if(memcmp(h,expected,sizeof h))return WT_IO;
 }
 o->admitted=1;return WL_OK;
}
static int nwo_read(void *ctx,unsigned bank,unsigned offset,void *out,unsigned bytes){
 nwo_owner *o=ctx;if(!nwo_ready(o)||!o->admitted||bank>1||offset>WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset)return WL_INVALID;
 return o->read(o->ctx,NWO_BASE+bank*WL_BANK+offset,out,bytes);
}
static int nwo_erase(void *ctx,unsigned bank,unsigned sector){
 nwo_owner *o=ctx;if(!nwo_ready(o)||!o->admitted||!o->lease||o->poisoned||bank>1||sector>=WL_CHUNKS)return WL_INVALID;
 int rc=o->erase(o->ctx,NWO_BASE+bank*WL_BANK+sector*WL_SECTOR);if(rc)o->poisoned=1;return rc;
}
static int nwo_program(void *ctx,unsigned bank,unsigned offset,const void *in,unsigned bytes){
 nwo_owner *o=ctx;if(!nwo_ready(o)||!o->admitted||!o->lease||o->poisoned||bank>1||offset>=WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset||bytes>256-(offset&255u))return WL_INVALID;
 int rc=o->program(o->ctx,NWO_BASE+bank*WL_BANK+offset,in,bytes);if(rc)o->poisoned=1;return rc;
}
static wt_io nwo_bank_io(nwo_owner *o){return o?(wt_io){o,nwo_read,nwo_erase,nwo_program,o->scratch,o->scratch_bytes}:(wt_io){0};}
