/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only in-process transport. No device command or CC assignment. */
static uint8_t web_eu_input[EW_MAX_REQUEST],web_eu_output[EW_MAX_REPLY];
static uint32_t web_eu_route,web_eu_ready,web_eu_lease,web_eu_info[7],web_eu_reply[5];
static int web_eu_current(void *ctx,uint32_t source,uint32_t route){(void)ctx;return web_eu_ready&&source==0&&route!=0&&route==web_eu_route;}
static int web_eu_reserve(void *ctx,uint32_t source,uint32_t route,uint32_t n){(void)ctx;if(!web_eu_current(0,source,route)||n!=EW_MAX_REPLY)return -1;if(web_eu_lease)return 0;web_eu_lease=1;return 1;}
static int web_eu_commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *bytes,uint32_t n){(void)ctx;int ok=web_eu_lease&&web_eu_current(0,source,route)&&bytes==web_eu_output&&n<=EW_MAX_REPLY;web_eu_lease=0;return ok?1:-1;}
static void web_eu_cancel(void *ctx){(void)ctx;web_eu_lease=0;}
__attribute__((used,visibility("default"))) int web_euclidean_open(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t route){
 if(!route||web_eu_ready)return -1;uint32_t boot[4]={a,b,c,d};int rc=euclidean_wire_begin(boot,1);if(rc)return rc;web_eu_route=route;web_eu_ready=1;return 0;
}
__attribute__((used,visibility("default"))) int web_euclidean_rebind(uint32_t route){if(!web_eu_ready||web_eu_lease||!route||route<web_eu_route)return -1;web_eu_route=route;return 0;}
__attribute__((used,visibility("default"))) uint32_t *web_euclidean_identity(void){web_eu_info[0]=1;for(unsigned i=0;i<4;i++)web_eu_info[1+i]=ew.boot[i];web_eu_info[5]=web_eu_route;web_eu_info[6]=web_eu_ready;return web_eu_info;}
__attribute__((used,visibility("default"))) uint8_t *web_euclidean_input(void){return web_eu_input;}
__attribute__((used,visibility("default"))) uint32_t *web_euclidean_exchange(unsigned n,uint32_t route){
 uint32_t written=0;int rc=EW_FRAME;
 ew_request q;
 if(n<=EW_MAX_REQUEST&&route==web_eu_route&&web_eu_ready&&ew_decode(web_eu_input,n,&q)==EW_OK){
#ifdef X0X_BROWSER_RECOVERY_INPUT
  if(q.op==EW_APPLY&&q.w[4]>ew.highwater&&web_recovery_input_busy())rc=EW_WAIT;
  else
#endif
  {const performance_route_guard guard={0,web_eu_current,0,route};const ew_io io={0,web_eu_reserve,web_eu_commit,web_eu_cancel};rc=euclidean_wire_process(web_eu_input,n,web_eu_output,sizeof web_eu_output,&written,&guard,&io);}
 }
 web_eu_reply[0]=1;web_eu_reply[1]=(uint32_t)rc;web_eu_reply[2]=written;web_eu_reply[3]=web_eu_route;web_eu_reply[4]=(uint32_t)(uintptr_t)web_eu_output;return web_eu_reply;
}
