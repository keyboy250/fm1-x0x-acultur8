/* Private main-owner snapshot. This is not a wire command or provisioned API. */
#pragma once
#include <stdint.h>
enum {EUL_READBACK_VERSION=1,EUL_READBACK_BYTES=104};
#define EUL_READBACK_PROTOCOL ((1u<<16)|EUL_READBACK_BYTES)
typedef struct {
 uint32_t protocol,ticket,changed;
 int32_t result;
 uint32_t tick_lo,tick_hi,generation,age;
 uint8_t role_source,clock_state,clock_pending,clock_flags;
 uint32_t epoch,stop;
 uint32_t due_lo,due_hi,origin_lo,origin_hi;
 uint32_t captured_generation,captured_epoch,captured_stop;
 uint16_t captured_block,locks,ties;
 uint8_t captured_patterns[5];
 uint8_t state,unit,idle,phase,seen,captured_source,exact,captured;
 uint8_t external,playing,hold,stage;
 uint8_t patterns[5];
 uint16_t block,reserved;
} eul_readback;
typedef char eul_readback_size[(sizeof(eul_readback)==EUL_READBACK_BYTES)?1:-1];
typedef char eul_readback_alignment[(__alignof__(eul_readback)==4)?1:-1];
typedef char eul_readback_clock_offset[(__builtin_offsetof(eul_readback,role_source)==32)?1:-1];
typedef char eul_readback_tail_offset[(__builtin_offsetof(eul_readback,state)-__builtin_offsetof(eul_readback,captured_block)==11)?1:-1];
typedef char eul_readback_reserved_offset[(__builtin_offsetof(eul_readback,reserved)==102)?1:-1];
int ui_euclidean_live_readback(uint32_t version,uint32_t ticket,eul_readback *out,uint32_t capacity);
