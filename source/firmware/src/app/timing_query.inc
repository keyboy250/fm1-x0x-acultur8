#include "../shared_crc32.h"
#include "native_command_ids.h"
/* CRC32 seed for fixed 7d 46 4c 34 request header. */
#if defined(ED_HDR0) && (ED_HDR0!=0x7d || ED_HDR1!=0x46 || ED_HDR2!=0x4c)
#error Timing_CRC_seed_requires_original_editor_header
#endif
typedef char timing_crc_seed_command[(X0X_CMD_TIMING==52u)?1:-1];
/* SPDX-License-Identifier: GPL-3.0-only */
static uint32_t ed_tc_crc(const uint8_t *p,uint32_t n) {return x0x_crc32_continue(0,p,n);}
static int ed_tc_word(const uint8_t *p,uint32_t *v) {
 if(p[4]>15)return 0;
 *v=0;for(unsigned i=0;i<5;i++)*v|=(uint32_t)p[i]<<(i*7);return 1;
}
static void ed_timing_query(const uint8_t *a,uint32_t n) {
 uint32_t w[10],*args=w,status=0;
 unsigned op=n>2?a[2]:127;
 for(unsigned i=0;i<n;i++)status|=a[i];status>>=7;
 if(n<3||a[0]!=1)status=n&&a[0]!=1?7:1;
 else if(op>2||n!=(op?33u:3u))status=1;
 if(!status&&op){
  for(unsigned i=0;i<6;i++)status|=(uint32_t)!ed_tc_word(a+3+i*5,args+i);
  if(!status&&x0x_crc32_continue(0xb17ea293u,a,28)!=args[5])status=1;
  /* Here op is 1 (nonzero rate) or 2 (zero/reset rate). */
  if(!status&&((args[0]!=0)!=(op==1)))status=1;
  if(!status&&!ED_TIMING_TX_IDLE())status=2;
  if(!status)status=(uint32_t)engine_timing_update(args[0],args[1],args[2],args[3],args[4]);
 }
 engine_timing_status(w);
 ed_b(1);ed_b(n>1?a[1]:0);ed_b(op);ed_b(status);ed_b(10);
 for(unsigned j=0;j<10;j++)ed_pq_u32(w[j]);
 ed_pq_u32(ed_tc_crc(ed_out+1,ed_n-1));
}
