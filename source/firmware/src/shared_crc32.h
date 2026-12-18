/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifdef X0X_SHARED_CRC32
uint32_t x0x_crc32_continue(uint32_t,const void *,size_t);
#else
static uint32_t x0x_crc32_continue(uint32_t c,const void *data,size_t n){
 const uint8_t *p=data;c=~c;while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;
}
#endif
