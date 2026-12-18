#pragma once
/* Resource/stack pilot only. Caller-owned abstract I/O; no flash address or project binding. */
#ifdef X0X_WIDER_STREAM_CRC_REUSE
#ifdef X0X_HOST
#include "wide_crc_host.inc"
#else
static uint32_t bu_crc(uint32_t,const uint8_t *,uint32_t);
#endif
#define WL_CRC32_REUSE(p,n) bu_crc(0,(p),(n))
#define WT_CRC_ACCUM_REUSE(c,p,n) (~bu_crc(~(c),(p),(n)))
#endif
#define WL_MEMORY_ALREADY_DECLARED 1
#ifdef X0X_WIDER_STREAM_WIRE_COLD
#define WL_WIRE_COLD POLY_COLD
#endif
#include "wide_lock_transaction.h"
#undef WL_MEMORY_ALREADY_DECLARED
#undef WL_CRC32_REUSE
#undef WT_CRC_ACCUM_REUSE
#undef WL_WIRE_COLD
POLY_COLD int wider_stream_prepare(const wt_io *io,const uint8_t *payload,unsigned bytes,const wt_meta *committed,wt_meta *prepared){return wt_prepare_project(io,payload,bytes,committed,prepared);}
POLY_COLD int wider_stream_load(const wt_io *io,const wt_meta *reference,uint8_t *out,unsigned capacity,wt_meta *meta){return wt_load_project(io,reference,out,capacity,meta);}
POLY_COLD int wider_stream_inspect(const wt_io *io,wt_meta *meta){return wt_select(io,meta);}
