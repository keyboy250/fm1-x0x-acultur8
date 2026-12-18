/* Experimental main-owner streaming transaction. Abstract two-bank I/O only. */
#pragma once
#include "wide_lock_bank.h"
enum {WT_IO=-5,WT_FOREIGN=-6,WT_EXHAUSTED=-7,WT_CONFLICT=-8};
typedef struct {
 void *ctx;
 int (*read)(void *,unsigned,unsigned,void *,unsigned);
 int (*erase)(void *,unsigned,unsigned);
 int (*program)(void *,unsigned,unsigned,const void *,unsigned);
 uint8_t *scratch;unsigned scratch_bytes;
} wt_io;
typedef struct {unsigned bank,bytes;uint32_t generation,crc;} wt_meta;
static int wt_ready(const wt_io *io){return io&&io->read&&io->erase&&io->program&&io->scratch&&io->scratch_bytes>=256;}
static uint32_t wt_crc_add(uint32_t crc,const uint8_t *p,unsigned bytes){
#ifdef WT_CRC_ACCUM_REUSE
 return WT_CRC_ACCUM_REUSE(crc,p,bytes);
#else
 while(bytes--){crc^=*p++;for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}return crc;
#endif
}
static int wt_ff(const wt_io *io,unsigned bank,unsigned offset,unsigned bytes){
 while(bytes){unsigned count=bytes>256?256:bytes;
  if(io->read(io->ctx,bank,offset,io->scratch,count))return WT_IO;
  for(unsigned i=0;i<count;i++)if(io->scratch[i]!=255)return WL_INVALID;
  offset+=count;bytes-=count;
 }return WL_OK;
}
static int wt_validate(const wt_io *io,unsigned bank,wt_meta *meta){
 uint8_t root[32],header[32];
 if(io->read(io->ctx,bank,0,root,32))return WT_IO;
 if(wl_u32(root)!=WL_MAGIC){
  int rc=wt_ff(io,bank,0,WL_BANK);return rc==WL_OK?WL_EMPTY:rc;
 }
 if(wl_crc(root,28)!=wl_u32(root+28))return WL_INVALID;
 if(root[4]!=1||root[5])return WL_UNSUPPORTED;
 unsigned length=wl_u32(root+12),chunks=root[7];uint32_t gen=wl_u32(root+8),whole=wl_u32(root+24),crc=~0u;
 if(!length||length>WL_CAPACITY||!gen||chunks!=(length+WL_BODY-1)/WL_BODY)return WL_INVALID;
 for(unsigned chunk=0,done=0;chunk<WL_CHUNKS;chunk++){
  unsigned base=chunk*WL_SECTOR;int rc;
  if(chunk>=chunks){rc=wt_ff(io,bank,base,WL_SECTOR);if(rc)return rc;continue;}
  if(io->read(io->ctx,bank,base,header,32))return WT_IO;
  unsigned count=length-done;if(count>WL_BODY)count=WL_BODY;
  if(wl_u32(header)!=WL_MAGIC||header[4]!=1||header[5]||header[6]!=chunk||header[7]!=chunks||
     wl_u32(header+8)!=gen||wl_u32(header+12)!=length||wl_u32(header+16)!=count||
     wl_u32(header+24)!=whole||wl_crc(header,28)!=wl_u32(header+28))return WL_INVALID;
  rc=wt_ff(io,bank,base+32,224);if(rc)return rc;
  uint32_t piece=~0u;
  for(unsigned offset=0;offset<count;){
   unsigned n=count-offset;if(n>256)n=256;
   if(io->read(io->ctx,bank,base+256+offset,io->scratch,n))return WT_IO;
   piece=wt_crc_add(piece,io->scratch,n);crc=wt_crc_add(crc,io->scratch,n);offset+=n;
  }
  if(~piece!=wl_u32(header+20))return WL_INVALID;
  rc=wt_ff(io,bank,base+256+count,WL_SECTOR-256-count);if(rc)return rc;
  done+=count;
 }
 if(~crc!=whole)return WL_INVALID;
 *meta=(wt_meta){bank,length,gen,whole};return WL_OK;
}
/* A committed supported root identifies an already-owned two-bank store. An
 * invalid inactive copy may then be an interrupted write. With no valid root,
 * only an entirely erased store permits first save; foreign data fails closed.
 * Physical region claiming/backups are a separate caller responsibility. */
static int wt_select(const wt_io *io,wt_meta *out){
 if(!wt_ready(io)||!out)return WL_INVALID;
 wt_meta a,b;int ra=wt_validate(io,0,&a),rb=wt_validate(io,1,&b);
 if(ra==WT_IO||rb==WT_IO)return WT_IO;
 if(ra==WL_UNSUPPORTED||rb==WL_UNSUPPORTED)return WL_UNSUPPORTED;
 if(!ra&&!rb){if(a.generation==b.generation)return WT_CONFLICT;*out=a.generation>b.generation?a:b;return WL_OK;}
 if(!ra){*out=a;return WL_OK;}if(!rb){*out=b;return WL_OK;}
 return ra==WL_EMPTY&&rb==WL_EMPTY?WL_EMPTY:WT_FOREIGN;
}
static int wt_write(const wt_io *io,unsigned bank,unsigned offset,const uint8_t *p,unsigned bytes){
 if(bank>1||offset>WL_BANK||!bytes||bytes>256||bytes>WL_BANK-offset||bytes>256-(offset&255u))return WL_INVALID;
 if(io->program(io->ctx,bank,offset,p,bytes))return WT_IO;
 if(io->read(io->ctx,bank,offset,io->scratch,bytes)||memcmp(io->scratch,p,bytes))return WT_IO;
 return WL_OK;
}
/* Payload and scratch must be disjoint and immutable for this main-owner call.
 * The selected bank is never erased. Sector0's header is the final commit. A
 * failed result after that write is ambiguous and requires readback, not replay. */
static int wt_store_bank(const wt_io *io,const uint8_t *payload,unsigned bytes,unsigned bank,uint32_t generation,wt_meta *out){
 if(!wt_ready(io)||!payload||!out||!bytes||bytes>WL_CAPACITY||bank>1||!generation)return WL_INVALID;
 int rc;
 unsigned chunks=(bytes+WL_BODY-1)/WL_BODY;uint32_t whole=wl_crc(payload,bytes);uint8_t root[32],header[32];
 for(unsigned chunk=0;chunk<WL_CHUNKS;chunk++){
  if(io->erase(io->ctx,bank,chunk))return WT_IO;
  rc=wt_ff(io,bank,chunk*WL_SECTOR,WL_SECTOR);if(rc)return WT_IO;
 }
 for(unsigned chunk=0,done=0;chunk<chunks;chunk++){
  unsigned count=bytes-done;if(count>WL_BODY)count=WL_BODY;
  memset(header,0,32);wl_put32(header,WL_MAGIC);header[4]=1;header[6]=(uint8_t)chunk;header[7]=(uint8_t)chunks;
  wl_put32(header+8,generation);wl_put32(header+12,bytes);wl_put32(header+16,count);
  wl_put32(header+20,wl_crc(payload+done,count));wl_put32(header+24,whole);wl_put32(header+28,wl_crc(header,28));
  for(unsigned offset=0;offset<count;){unsigned n=count-offset;if(n>256)n=256;
   rc=wt_write(io,bank,chunk*WL_SECTOR+256+offset,payload+done+offset,n);if(rc)return rc;offset+=n;
  }
  if(chunk){rc=wt_write(io,bank,chunk*WL_SECTOR,header,32);if(rc)return rc;}else memcpy(root,header,32);
  done+=count;
 }
 rc=wt_write(io,bank,0,root,32);if(rc)return rc;
 wt_meta verified;rc=wt_validate(io,bank,&verified);if(rc)return rc;
 if(verified.generation!=generation||verified.bytes!=bytes||verified.crc!=whole)return WT_IO;
 *out=verified;return WL_OK;
}
static int wt_save(const wt_io *io,const uint8_t *payload,unsigned bytes,uint32_t expected_generation,wt_meta *out){
 if(!wt_ready(io)||!payload||!out||!bytes||bytes>WL_CAPACITY)return WL_INVALID;
 wt_meta current;int rc=wt_select(io,&current);unsigned bank;uint32_t generation;
 if(rc==WL_EMPTY){if(expected_generation)return WT_CONFLICT;bank=0;generation=1;}
 else {if(rc)return rc;if(current.generation!=expected_generation)return WT_CONFLICT;
  if(current.generation==0xffffffffu)return WT_EXHAUSTED;
  bank=1-current.bank;generation=current.generation+1;
 }
 return wt_store_bank(io,payload,bytes,bank,generation,out);
}
static int wt_same(const wt_meta *a,const wt_meta *b){return a->bank==b->bank&&a->bytes==b->bytes&&a->generation==b->generation&&a->crc==b->crc;}
/* Caller holds the sole main-owner project lease. committed is read from that
 * actual committed project, not from the newest standalone bank. Null means a
 * known committed project with no extension. The returned descriptor is staged
 * until the project itself commits. It must not alias the committed descriptor. */
#ifdef X0X_NATIVE_PROJECT_BANK
static int wt_plan_project(const wt_io *io,const uint8_t *payload,unsigned bytes,const wt_meta *committed,wt_meta *prepared){
 if(!wt_ready(io)||!payload||!prepared||!bytes||bytes>WL_CAPACITY||prepared==committed)return WL_INVALID;
 wt_meta newest;int rc=wt_select(io,&newest);unsigned bank=0;uint32_t generation=1;
 if(rc!=WL_EMPTY&&rc!=WL_OK)return rc;
 if(rc==WL_EMPTY){if(committed)return WT_CONFLICT;}
 else {if(newest.generation==0xffffffffu)return WT_EXHAUSTED;
  generation=newest.generation+1;bank=1-newest.bank;
 }
 if(committed){
  if(committed->bank>1)return WL_INVALID;
  wt_meta checked;rc=wt_validate(io,committed->bank,&checked);
  if(rc==WT_IO)return rc;
  if(rc||!wt_same(committed,&checked))return WT_CONFLICT;
  bank=1-committed->bank;
 }
 *prepared=(wt_meta){bank,bytes,generation,wl_crc(payload,bytes)};return WL_OK;
}
static int wt_prepare_project(const wt_io *io,const uint8_t *payload,unsigned bytes,const wt_meta *committed,wt_meta *prepared){
 wt_meta plan;int rc=wt_plan_project(io,payload,bytes,committed,&plan);if(rc)return rc;
 return wt_store_bank(io,payload,bytes,plan.bank,plan.generation,prepared);
}
#else
static int wt_prepare_project(const wt_io *io,const uint8_t *payload,unsigned bytes,const wt_meta *committed,wt_meta *prepared){
 if(!wt_ready(io)||!payload||!prepared||!bytes||bytes>WL_CAPACITY||prepared==committed)return WL_INVALID;
 wt_meta newest;int rc=wt_select(io,&newest);unsigned bank=0;uint32_t generation=1;
 if(rc!=WL_EMPTY&&rc!=WL_OK)return rc;
 if(rc==WL_EMPTY){if(committed)return WT_CONFLICT;}
 else {if(newest.generation==0xffffffffu)return WT_EXHAUSTED;
  generation=newest.generation+1;bank=1-newest.bank;
 }
 if(committed){
  if(committed->bank>1)return WL_INVALID;
  wt_meta checked;rc=wt_validate(io,committed->bank,&checked);
  if(rc==WT_IO)return rc;
  if(rc||!wt_same(committed,&checked))return WT_CONFLICT;
  bank=1-committed->bank;
 }
 return wt_store_bank(io,payload,bytes,bank,generation,prepared);
}
#endif

/* Output is private staging. Read failure may change staging bytes but never
 * publishes metadata; caller must not commit that staging after a refusal. */
static int wt_copy_payload(const wt_io *io,const wt_meta *selected,uint8_t *out,unsigned capacity,wt_meta *meta){
 if(selected->bytes>capacity)return WL_FULL;
 uint32_t crc=~0u;
 for(unsigned done=0;done<selected->bytes;){unsigned n=selected->bytes-done;if(n>256)n=256;
  unsigned left=WL_BODY-done%WL_BODY;if(n>left)n=left;
  if(io->read(io->ctx,selected->bank,(done/WL_BODY)*WL_SECTOR+256+done%WL_BODY,out+done,n))return WT_IO;
  crc=wt_crc_add(crc,out+done,n);done+=n;
 }
 if(~crc!=selected->crc)return WT_IO;
 *meta=*selected;return WL_OK;
}
static int wt_load(const wt_io *io,uint8_t *out,unsigned capacity,wt_meta *meta){
 if(!out||!meta)return WL_INVALID;
 wt_meta selected;int rc=wt_select(io,&selected);if(rc)return rc;
 return wt_copy_payload(io,&selected,out,capacity,meta);
}
static int wt_load_project(const wt_io *io,const wt_meta *reference,uint8_t *out,unsigned capacity,wt_meta *meta){
 if(!wt_ready(io)||!reference||!out||!meta||reference->bank>1)return WL_INVALID;
 wt_meta selected;int rc=wt_validate(io,reference->bank,&selected);if(rc)return rc;
 if(!wt_same(&selected,reference))return WT_CONFLICT;
 return wt_copy_payload(io,&selected,out,capacity,meta);
}
