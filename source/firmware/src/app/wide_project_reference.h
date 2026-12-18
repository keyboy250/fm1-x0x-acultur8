/* Private storage-owned reference codec. Requires the project stream's CRC.
 * No flash address, allocation, live publication or transaction is performed.
 * Version1 identifies the fixed12928-byte wider-plane payload contract only. */
#pragma once
#include "wide_lock_transaction.h"

enum {WR_BYTES=32,WR_PAYLOAD_BYTES=12928};
#ifdef X0X_HIERARCHY_PROJECT
#include "hierarchy_locks.h"
#ifdef X0X_EXTENDED_HIERARCHY
#include "extended_locks.h"
#ifdef X0X_SPECIALISED_HIERARCHY
#include "specialised_locks.h"
enum {WR_HIERARCHY_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+MH_WIRE_BYTES,WR_EXTENDED_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+MX_WIRE_BYTES,WR_SPECIALISED_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+SX_WIRE_BYTES,WR_STAGE_BYTES=WR_SPECIALISED_PAYLOAD_BYTES};
#else
enum {WR_HIERARCHY_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+MH_WIRE_BYTES,WR_EXTENDED_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+MX_WIRE_BYTES,WR_STAGE_BYTES=WR_EXTENDED_PAYLOAD_BYTES};
#endif
#else
enum {WR_HIERARCHY_PAYLOAD_BYTES=WR_PAYLOAD_BYTES+MH_WIRE_BYTES,WR_STAGE_BYTES=WR_HIERARCHY_PAYLOAD_BYTES};
#endif
#else
enum {WR_STAGE_BYTES=WR_PAYLOAD_BYTES};
#endif
static unsigned wr_version(unsigned bytes){
#ifdef X0X_SPECIALISED_HIERARCHY
 if(bytes==WR_SPECIALISED_PAYLOAD_BYTES)return 4;
#endif
#ifdef X0X_EXTENDED_HIERARCHY
 if(bytes==WR_EXTENDED_PAYLOAD_BYTES)return 3;
#endif
#ifdef X0X_HIERARCHY_PROJECT
 if(bytes==WR_HIERARCHY_PAYLOAD_BYTES)return 2;
#endif
 return bytes==WR_PAYLOAD_BYTES?1:0;
}
#define WR_MAGIC 0x31524c57u /* WLR1, little endian */
typedef struct {uint8_t wire[WR_BYTES];} wide_project_reference;

static int wr_meta_valid(const wt_meta *meta){
 return meta && meta->bank<2 && wr_version(meta->bytes)!=0 && meta->generation;
}
/* Zero means absent. An absent or refused decode leaves metadata untouched. */
static int wr_decode(const wide_project_reference *ref,wt_meta *meta){
 if(!ref||!meta)return WL_INVALID;
 const uint8_t *p=ref->wire;unsigned nonzero=0;
 for(unsigned i=0;i<WR_BYTES;i++)nonzero|=p[i];
 if(!nonzero)return WL_EMPTY;
 if(wl_u32(p)!=WR_MAGIC)return WL_INVALID;
 if(p[5]||p[6]!=WR_BYTES||p[7])return WL_UNSUPPORTED;
 wt_meta candidate={wl_u32(p+8),wl_u32(p+12),wl_u32(p+16),wl_u32(p+20)};
 unsigned version=wr_version(candidate.bytes);if(!version)return WL_INVALID;
 if(p[4]!=version||wl_u32(p+24)!=version)return WL_UNSUPPORTED;
 if(wl_u32(p+28)||!wr_meta_valid(&candidate))return WL_INVALID;
 *meta=candidate;return WL_OK;
}
/* Invalid input never partly replaces the caller's descriptor. */
static int wr_encode(wide_project_reference *ref,const wt_meta *meta){
 if(!ref||!wr_meta_valid(meta))return WL_INVALID;
 uint8_t *p=ref->wire;
 wl_put32(p,WR_MAGIC);p[4]=(uint8_t)wr_version(meta->bytes);p[5]=0;p[6]=WR_BYTES;p[7]=0;
 wl_put32(p+8,meta->bank);wl_put32(p+12,meta->bytes);
 wl_put32(p+16,meta->generation);wl_put32(p+20,meta->crc);
 wl_put32(p+24,wr_version(meta->bytes));wl_put32(p+28,0);return WL_OK;
}
