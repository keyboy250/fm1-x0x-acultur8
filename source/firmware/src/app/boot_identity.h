#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Offline main-only provider. No flash offsets, device identity provisioning or
 * physical owner is assigned here. owner must verify exclusive ownership of two
 * erase blocks and a stable, independently provisioned unique64-bit unit ID.
 * Read/program must report truthful bytes; program only clears NOR bits. */
#ifdef __clang__
#define BI_COLD __attribute__((noinline,minsize))
#else
#define BI_COLD __attribute__((noinline))
#endif
enum {BI_OK,BI_ARGUMENT,BI_OWNER,BI_IO,BI_FOREIGN,BI_EXHAUSTED,BI_ALREADY};
typedef struct {
 void *ctx;
 int (*owner)(void *);
 int (*read)(void *,unsigned,unsigned,void *,unsigned);
 int (*erase)(void *,unsigned);
 int (*program)(void *,unsigned,unsigned,const void *,unsigned);
 unsigned sector_bytes; /* power of two,64..4096; physical default4096 */
} bi_io;
typedef struct {uint32_t started,ready,boot[4];} bi_session;
typedef struct {uint64_t base;unsigned used,valid,blank;} bi_bank;
static BI_COLD uint32_t bi_u32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static BI_COLD void bi_put(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(8*i));}
static uint32_t bi_crc(const uint8_t *p,unsigned n){return x0x_crc32_continue(0,p,n);}
static BI_COLD int bi_equal(const uint8_t *a,const uint8_t *b,unsigned n){for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;return 1;}
static void bi_header(uint8_t h[32],const uint32_t unit[2],uint64_t base,unsigned sector_bytes){
 for(unsigned i=0;i<32;i++){h[i]=0;}
 bi_put(h,0x31494241u);bi_put(h+4,1u|(sector_bytes<<8));bi_put(h+8,unit[0]);bi_put(h+12,unit[1]);
 bi_put(h+16,(uint32_t)base);bi_put(h+20,(uint32_t)(base>>32));bi_put(h+24,bi_crc(h,24));
}
static int bi_read(const bi_io *io,unsigned bank,unsigned off,void *p,unsigned n){
 if(io->owner(io->ctx)!=1)return BI_OWNER;
 return io->read(io->ctx,bank,off,p,n)?BI_IO:BI_OK;
}
static int bi_write(const bi_io *io,unsigned bank,unsigned off,const void *p,unsigned n){
 if(io->owner(io->ctx)!=1)return BI_OWNER;
 return io->program(io->ctx,bank,off,p,n)?BI_IO:BI_OK;
}
static BI_COLD int bi_scan(const bi_io *io,unsigned bank,const uint32_t unit[2],bi_bank *out,uint8_t head[32]){
 out->base=0;out->used=out->valid=out->blank=0;int rc=bi_read(io,bank,0,head,32);if(rc)return rc;
 unsigned nonblank=0;for(unsigned i=0;i<32;i++)nonblank|=head[i]^255u;
 out->blank=!nonblank;out->base=(uint64_t)bi_u32(head+16)|((uint64_t)bi_u32(head+20)<<32);
 out->valid=bi_u32(head)==0x31494241u&&bi_u32(head+4)==(1u|(io->sector_bytes<<8))&&bi_u32(head+8)==unit[0]&&bi_u32(head+12)==unit[1]&&bi_u32(head+24)==bi_crc(head,24)&&!bi_u32(head+28);
 uint8_t bytes[64];
 for(unsigned off=32;off<io->sector_bytes;){
  unsigned n=io->sector_bytes-off;if(n>sizeof bytes)n=sizeof bytes;
  rc=bi_read(io,bank,off,bytes,n);if(rc)return rc;
  for(unsigned i=0;i<n;i++)if(bytes[i]!=255)out->used=off+i-31;
  off+=n;
 }
 /* Any nonblank claim cell burns its ordinal, including a torn claim. Invalid
  * header plus used body cannot be a repairable, unexposed header write. */
 if(out->used)out->blank=0;
 return BI_OK;
}
static BI_COLD int bi_partial(const uint8_t got[32],const uint8_t expected[32]){
 for(unsigned i=0;i<32;i++)if((got[i]&expected[i])!=expected[i])return 0;
 return 1; /* only a NOR-program prefix/subset of this exact header */
}
static int bi_initialize(const bi_io *io,unsigned bank,const uint32_t unit[2],uint64_t base){
 uint8_t expected[32],readback[32];bi_header(expected,unit,base,io->sector_bytes);
 if(io->owner(io->ctx)!=1)return BI_OWNER;
 if(io->erase(io->ctx,bank))return BI_IO;
 /* Read back the complete sector before trusting erase, not just its header. */
 uint8_t bytes[64];
 for(unsigned off=0;off<io->sector_bytes;){
  unsigned n=io->sector_bytes-off;if(n>sizeof bytes)n=sizeof bytes;
  int rc=bi_read(io,bank,off,bytes,n);if(rc)return rc;
  for(unsigned i=0;i<n;i++)if(bytes[i]!=255)return BI_IO;
  off+=n;
 }
 int rc=bi_write(io,bank,0,expected,28);if(rc)return rc;
 rc=bi_read(io,bank,0,readback,32);if(rc)return rc;
 if(!bi_equal(readback,expected,28))return BI_IO;
 for(unsigned i=28;i<32;i++)if(readback[i]!=255)return BI_IO;
 rc=bi_write(io,bank,28,expected+28,4);if(rc)return rc;
 rc=bi_read(io,bank,0,readback,32);if(rc)return rc;
 return bi_equal(readback,expected,32)?BI_OK:BI_IO;
}
/* One attempt per hardware boot. Any failure latches not-ready; no frame handler
 * may retry initialization to replace the current boot identity or empty caches.
 * Success proves a new consumed journal position, given the owner preconditions.
 * Caller still must bind that proof to its native once-per-boot begin contract. */
static int bi_begin(bi_session *session,const bi_io *io,const uint32_t unit[2]){
 if(!session)return BI_ARGUMENT;
 if(session->started)return BI_ALREADY;
 session->started=1;session->ready=0;for(unsigned i=0;i<4;i++)session->boot[i]=0;
 if(!io||!io->owner||!io->read||!io->erase||!io->program||!unit||!(unit[0]|unit[1])||io->sector_bytes<64||io->sector_bytes>4096||(io->sector_bytes&(io->sector_bytes-1)))return BI_ARGUMENT;
 bi_bank banks[2];uint8_t head[2][32],expected[32];int rc;
 for(unsigned i=0;i<2;i++){rc=bi_scan(io,i,unit,&banks[i],head[i]);if(rc)return rc;}
 unsigned current=0;uint64_t base=0;unsigned slots=io->sector_bytes-32;
 if(banks[0].valid&&banks[1].valid){
  if(banks[0].base==banks[1].base)return BI_FOREIGN;
  current=banks[1].base>banks[0].base;
  if(banks[current].base-banks[1-current].base!=slots)return BI_FOREIGN;
 }else if(banks[0].valid||banks[1].valid)current=banks[1].valid;
 else{
  /* A first initialization may leave a partial bank0 header. Bank1 must still
   * be completely empty; no foreign data is treated as initialization. */
  bi_header(expected,unit,0,io->sector_bytes);
  if(!banks[1].blank||banks[0].used||!bi_u32(head[0]+28)||!bi_partial(head[0],expected))return BI_FOREIGN;
  rc=bi_initialize(io,0,unit,0);if(rc)return rc;
  banks[0].valid=1;banks[0].base=0;banks[0].used=0;
 }
 base=banks[current].base;
 unsigned next=1-current;
 if(!banks[next].valid&&!banks[next].blank){
  unsigned obsolete=0;
  if(banks[current].used==slots&&base>=slots){
   bi_header(expected,unit,base-slots,io->sector_bytes);
   obsolete=bi_partial(head[next],expected);
  }
  if(!obsolete){
   /* A torn erase may leave the obsolete lower epoch's used cells. Only a
    * full current epoch and an erase-compatible preceding header authorize
    * finishing that erase. A used newer/foreign invalid header is refused. */
   if(banks[next].used||!bi_u32(head[next]+28))return BI_FOREIGN;
   if(base>UINT64_MAX-slots)return BI_EXHAUSTED;
   bi_header(expected,unit,base+slots,io->sector_bytes);
   if(!bi_partial(head[next],expected))return BI_FOREIGN;
  }
 }
 if(banks[current].used==slots){
  if(base>UINT64_MAX-slots)return BI_EXHAUSTED;
  base+=slots;rc=bi_initialize(io,next,unit,base);if(rc)return rc;current=next;banks[current].used=0;
 }
 unsigned index=banks[current].used;
 if(base>UINT64_MAX-index-1u)return BI_EXHAUSTED;
 uint8_t zero=0,got=255;
 rc=bi_write(io,current,32+index,&zero,1);if(rc)return rc;
 rc=bi_read(io,current,32+index,&got,1);if(rc)return rc;if(got)return BI_IO;
 if(io->owner(io->ctx)!=1)return BI_OWNER;
 uint64_t counter=base+index+1u;
 session->boot[0]=unit[0];session->boot[1]=unit[1];session->boot[2]=(uint32_t)counter;session->boot[3]=(uint32_t)(counter>>32);session->ready=1;return BI_OK;
}
