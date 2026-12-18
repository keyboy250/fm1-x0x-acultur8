#include "../shared_crc32.h"
/* Exact backup.c CRC body for the host-only translation unit. */
static uint32_t bu_crc(uint32_t c, const uint8_t *p, uint32_t n)   /* zlib's crc32(c, p, n): chains */
{return x0x_crc32_continue(c,p,n);}
