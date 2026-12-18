/* SPDX-License-Identifier: GPL-3.0-only */
/* Private native command53 under the existing editor header. No other generic
 * editor handler sees this command, including malformed or unready requests.
 * Main-only. Default startup has no physical owner and remains not-ready. */
#include "boot_identity.h"
#include "performance_usb.h"
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
#include "euclidean_live_remote.h"
#endif
enum {EGU_COMMAND=X0X_CMD_EUCLIDEAN};
typedef char egu_namespace_clear[(EGU_COMMAND>ED_GENERATION_QUERY&&EGU_COMMAND!=52)?1:-1];
typedef struct {uint32_t *words;uint32_t route;} egu_context;
static int egu_current(void *ctx,uint32_t source,uint32_t route){(void)ctx;uint32_t now;return !source&&performance_usb_route(&now)==1&&now==route;}
static int egu_reserve(void *ctx,uint32_t source,uint32_t route,uint32_t bound){
 egu_context *c=ctx;if(source||bound>EGW_MAX_REPLY)return -1;c->route=route;
 return performance_usb_snapshot_reserve(route,&c->words);
}
static void egu_cancel(void *ctx){performance_usb_cancel(((egu_context *)ctx)->route);}
static int egu_commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *header,const uint32_t *words,uint32_t count){
 egu_context *c=ctx;if(source||count>158){egu_cancel(ctx);return -1;}
 uint8_t prefix[37]={0xf0,ED_HDR0,ED_HDR1,ED_HDR2,EGU_COMMAND};
 for(unsigned i=0;i<32;i++)prefix[5+i]=header[i];
 for(unsigned i=0;i<count;i++)c->words[i]=words[i];
 return performance_usb_snapshot_commit(prefix,count,route);
}
/* HAL startup only, never reachable as a host command. Failed first attempts
 * latch the native session closed too; repeating startup must not burn another
 * journal position or replace a live identity/cache. */
POLY_COLD int egu_start(const bi_io *io,const uint32_t unit[2]){
 if(ew.started)return BI_ALREADY;
 bi_session identity={0};int rc=bi_begin(&identity,io,unit);
 int started=euclidean_wire_begin(identity.boot,rc==BI_OK&&identity.ready==1?1:0);
#ifdef X0X_PERFORMANCE_USB_COMMAND
 /* Share this one verified journal result; never allocate a second claim. */
 (void)pw_begin(identity.boot,rc==BI_OK&&identity.ready==1?1:0);
 (void)pu_begin(PW_MIDI_COMMAND,1); /* statically audited private namespace */
#endif
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 (void)ui_euclidean_live_remote_begin(identity.boot,rc==BI_OK&&identity.ready==1?1:0);
#endif
 return rc?rc:started?BI_FOREIGN:BI_OK;
}
static POLY_COLD int egu_service(void){
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 ui_euclidean_live_remote_poll();
#endif
 /* Main releases descriptor/RX ownership only after handoff or retirement. */
 performance_usb_snapshot_release();
 const uint8_t *p;uint32_t n,route;
 if(performance_usb_peek(&p,&n,&route)!=1||n<4||p[0]!=ED_HDR0||p[1]!=ED_HDR1||p[2]!=ED_HDR2||p[3]!=EGU_COMMAND)return 0;
 egu_context ctx={0,route};const egw_snapshot_io sink={{&ctx,egu_reserve,0,egu_cancel},egu_commit};
 const performance_route_guard guard={0,egu_current,0,route};
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 if(n>4&&p[4]==EUL_REMOTE_WIRE_VERSION)(void)ui_euclidean_live_remote_wire(p+4,n-4,&guard,&sink);
 else
#endif
 (void)euclidean_group_snapshot_process(p+4,n-4,&guard,&sink);
 ota_frame_done();return 1;
}
