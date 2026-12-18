/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Unbound prototype. Main constructs an immutable reply; the USB consumer only
 * reads it. Caller retains both descriptor and words until handoff/retirement.
 * No route, RX ownership, namespace or boot-identity contract is supplied here. */
typedef struct {
 const uint32_t *words;
 uint32_t count;
 uint8_t prefix[37]; /* opaque outer F0/address/command plus payload header */
 uint8_t tail[6];    /* encoded payload CRC and F7 */
} group_reply_cursor;
static uint8_t grc_byte(const group_reply_cursor *c,uint32_t at){
 if(at<37)return c->prefix[at];
 at-=37;
 if(at<5*c->count)return (uint8_t)((c->words[at/5]>>(7*(at%5)))&127u);
 return c->tail[at-5*c->count];
}
/* Complete frame byte count: maximum833. No out-of-range access on bad index. */
static uint32_t grc_size(const group_reply_cursor *c){return 43+5*c->count;}
static int grc_packet(const group_reply_cursor *c,uint32_t index,uint32_t *word){
 if(!c||!word||c->count>158||(!c->words&&c->count))return 0;
 uint32_t n=grc_size(c),packets=(n+2)/3;
 if(index>=packets)return 0;
 uint32_t at=3*index,k=n-at<3?n-at:3;
 uint32_t value=at+k<n?4:4+k;
 for(uint32_t i=0;i<k;i++)value|=(uint32_t)grc_byte(c,at+i)<<(8+8*i);
 *word=value;return 1;
}
/* Prefix is complete opaque outer5 + existing v3 payload header32. It must
 * already contain the proper session/query/result fields. CRC covers payload
 * only. No application admission or mutation occurs in this constructor. */
static int grc_init(group_reply_cursor *c,const uint8_t prefix[37],const uint32_t *words,uint32_t count){
 if(!c||!prefix||count>158||(!words&&count)||prefix[0]!=240)return 0;
 for(unsigned i=1;i<37;i++)if(prefix[i]>127)return 0;
 c->words=words;c->count=count;for(unsigned i=0;i<37;i++)c->prefix[i]=prefix[i];
 uint32_t crc=~0u;
 for(uint32_t at=5;at<37+5*count;at++){
  crc^=grc_byte(c,at);
  for(unsigned bit=0;bit<8;bit++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
 }
 crc=~crc;for(unsigned i=0;i<5;i++)c->tail[i]=(uint8_t)((crc>>(7*i))&127u);
 c->tail[5]=247;return 1;
}
