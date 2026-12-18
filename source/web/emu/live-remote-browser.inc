/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only source-zero route stub and raw native payload bridge.
 * No physical USB, flash-backed identity or durable journal is implied. */
static uint32_t web_lr_route,web_lr_ready,web_lr_lease,web_lr_wait;
static uint8_t web_lr_input[LRW_MAX_REQUEST];
static struct {uint32_t version,result,route,n;uint8_t bytes[LRW_MAX_REPLY];} web_lr_output;
int performance_usb_route(uint32_t *route){
 if(!route)return -1;*route=web_lr_route;
 return web_lr_ready&&web_eu_current(0,0,web_lr_route)?1:-1;
}
static int web_lr_current(void *ctx,uint32_t source,uint32_t route){(void)ctx;uint32_t now;return !source&&performance_usb_route(&now)==1&&route==now;}
static int web_lr_reserve(void *ctx,uint32_t source,uint32_t route,uint32_t n){(void)ctx;if(!web_lr_current(0,source,route)||n>LRW_MAX_REPLY)return -1;if(web_lr_lease||web_lr_wait)return 0;web_lr_lease=1;return 1;}
static void web_lr_cancel(void *ctx){(void)ctx;web_lr_lease=0;}
static int web_lr_commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *header,const uint32_t *words,uint32_t n){
 (void)ctx;int ok=web_lr_lease&&web_lr_current(0,source,route)&&header&&words&&n<=27;web_lr_lease=0;if(!ok)return -1;
 memcpy(web_lr_output.bytes,header,32);for(unsigned i=0;i<n;i++)lrw_word(web_lr_output.bytes+32+5*i,words[i]);
 unsigned extent=32+5*n;lrw_word(web_lr_output.bytes+extent,lrw_crc(web_lr_output.bytes,extent));web_lr_output.n=extent+5;return 1;
}
__attribute__((used,visibility("default"))) int web_live_remote_open(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t route){
 uint32_t boot[4]={a,b,c,d};if(!web_eu_ready||!route||route!=web_eu_route||memcmp(boot,ew.boot,16))return LR_SESSION;
 int rc=ui_euclidean_live_remote_begin(boot,1);if(!rc){web_lr_route=route;web_lr_ready=1;}return rc;
}
__attribute__((used,visibility("default"))) int web_live_remote_close(void){web_lr_ready=0;web_lr_lease=0;ui_euclidean_live_remote_poll();return 0;}
__attribute__((used,visibility("default"))) int web_live_remote_rebind(uint32_t route){
 if(!eul_remote.ready||web_lr_ready||web_lr_lease||!web_eu_ready||route!=web_eu_route||route<=web_lr_route)return LR_ROUTE;
 web_lr_route=route;web_lr_ready=1;return 0;
}
__attribute__((used,visibility("default"))) uint8_t *web_live_remote_input(void){return web_lr_input;}
__attribute__((used,visibility("default"))) uint32_t *web_live_remote_exchange(unsigned n,uint32_t route){
 web_lr_output.version=1;web_lr_output.result=LR_FRAME;web_lr_output.route=web_lr_route;web_lr_output.n=0;
 ui_euclidean_live_remote_poll();if(n>LRW_MAX_REQUEST)return (uint32_t *)&web_lr_output;
 web_lr_wait=0;
#ifdef X0X_BROWSER_RECOVERY_INPUT
 lr_request request;
 if(lrw_decode(web_lr_input,n,&request)==LR_OK&&request.op>=LR_PREVIEW&&request.op<=LR_CANCEL&&request.id>eul_remote.highwater&&web_recovery_input_busy())web_lr_wait=1;
#endif
 const performance_route_guard guard={0,web_lr_current,0,route};const egw_snapshot_io sink={{0,web_lr_reserve,0,web_lr_cancel},web_lr_commit};
 web_lr_output.result=ui_euclidean_live_remote_wire(web_lr_input,n,&guard,&sink);web_lr_wait=0;return (uint32_t *)&web_lr_output;
}
