/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef X0X_FIRST_REJECT_DETAIL
#include "../seq/first_reject_detail.h"
#define FOLLOW_MAX_OP 3u
#else
#define FOLLOW_MAX_OP 2u
#endif
/* Volatile private command55. Readback is applied state, never a Save request. */
/* CRC32 continuation seed for fixed 7d 46 4c 37 header. */
#if defined(ED_HDR0) && (ED_HDR0!=0x7d || ED_HDR1!=0x46 || ED_HDR2!=0x4c)
#error Follow_CRC_seed_requires_original_editor_header
#endif
typedef char follow_crc_seed_command[(X0X_CMD_FOLLOW==55u)?1:-1];
#ifdef X0X_USB_RX_TRACE_V1
#include "../usb_rx_trace.h"
static POLY_COLD void ed_usb_rx_trace(const uint8_t *a,uint32_t n){
 uint32_t words[18],nonce=0,ordinal=0,crc,route=0,count=0,status=1;
 unsigned op=a[2],body=op==7u?13u:8u;
 unsigned invalid=0;
 for(unsigned i=0;i<n;i++)invalid|=a[i]>>7;
 if(!invalid&&n==body+5u&&a[0]==1u&&a[1]&&
    ed_tc_word(a+3,&nonce)&&nonce&&
    (op!=7u||ed_tc_word(a+8,&ordinal))&&
    ed_tc_word(a+body,&crc)&&crc==x0x_crc32_continue(0x2877f329u,a,body)){
  uint32_t saved=plat_control_enter();
  status=3;
  if(performance_usb_route(&route)==1){
   engine_follow_snapshot(words);
   int stopped=words[2]==CLOCK_FOLLOW&&!words[3]&&!words[9]&&!words[12]&&
               !words[13]&&!words[14]&&!words[15];
   if(op==4u&&words[4]!=CLOCK_WAITING&&words[4]!=CLOCK_STOPPED&&words[4]!=CLOCK_LOST)stopped=0;
   count=plat_usb_rx_trace_query(op,nonce,ordinal,route,stopped,words);
   if(count)status=0;
  }
  plat_control_leave(saved);
 }
 ed_b(1);ed_b(n>1?a[1]&127u:0);ed_b(op);ed_b(status);ed_b(count);
 for(unsigned i=0;i<count;i++)ed_pq_u32(words[i]);
 ed_pq_u32(ed_tc_crc(ed_out+1,ed_n-1));
}
#endif
static POLY_COLD void ed_follow_control(const uint8_t *a,uint32_t n){
#ifdef X0X_USB_RX_TRACE_V1
 if(n>=3u&&a[2]>=4u&&a[2]<=9u){ed_usb_rx_trace(a,n);return;}
#endif
 uint32_t w[18],*args=w,status=0,accepted=0,route=0,saved,i;
 unsigned op=n>2?a[2]:127,count;
 for(i=0;i<n;i++)status|=a[i];status>>=7;
 /* Length is checked before the ABI byte, including empty frames. */
 if(n!=(op==1?30u:3u)||op>FOLLOW_MAX_OP||a[0]!=1)status=1;
 if(!status&&op==1){
  /* Decode four guard words and the CRC word into the reply workspace. */
  
  for(i=0;i<5;i++)if(!ed_tc_word(a+5+5*i,args+i))status=1;
  if(!status&&args[4]!=x0x_crc32_continue(0x2877f329u,a,25))status=1;
  if((a[3]!=CLOCK_LEGACY&&a[3]!=CLOCK_FOLLOW)||a[4]>11)status=1;
  if(!status&&args[2]!=X0X_FIRMWARE_ID)status=3;
 }
 saved=plat_control_enter();
 int ready=performance_usb_route(&route)==1;
 if(!status&&op==1){
  if(!ready||route!=args[3])status=3;
  else {int rc=engine_follow_request(args[0],args[1],a[4],a[3],&accepted);status=0u-(uint32_t)rc;if(status>3u)status=1u;}
 }
 if(op==2){memcpy(w,seq_retirement_diagnostic,16);count=4;}
#ifdef X0X_FIRST_REJECT_DETAIL
 else if(op==3){w[0]=FIRST_REJECT_PROTOCOL;w[1]=X0X_FIRMWARE_ID;memcpy(w+2,seq_retirement_diagnostic,16);memcpy(w+6,seq_first_reject_detail,36);if(!w[2]||(w[2]&255u)!=2u)w[14]&=~FR_VALID;count=15;}
#endif
 else{engine_follow_snapshot(w);w[16]=ready?route:0;w[17]=accepted;count=18;}
 plat_control_leave(saved);
 ed_b(1);ed_b(n>1?a[1]:0);ed_b(op);ed_b(status);ed_b(count);
 for(i=0;i<count;i++)ed_pq_u32(w[i]);
 ed_pq_u32(ed_tc_crc(ed_out+1,ed_n-1));
}
