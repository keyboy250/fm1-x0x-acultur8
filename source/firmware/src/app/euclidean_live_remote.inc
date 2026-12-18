/* SPDX-License-Identifier: GPL-3.0-only */
/* Experimental USB source0, existing command53 / new payload version4.
 * No physical freshness or native deadline acceptance is implied. */
#include "performance_usb.h"
#include "euclidean_live_remote.h"
#define LRW_SNAPSHOT 1
#define LR_NATIVE_LIB 1
/* All outputs below are compiler-owned local buffers or the fixed native cache;
 * no pointer/address is accepted from the wire. Keep generic API guards off
 * this internal path and retain them in the standalone component profile. */
#define LR_TRUSTED_OUTPUTS 1
#define LRW_NATIVE_LAYOUT 1
#include "live_remote_wire.h"
static lr_session eul_remote;
static eul_readback eul_remote_terminal;
static uint8_t eul_remote_terminal_valid;
static int eul_remote_current(void *ctx,uint32_t source,uint32_t route){
 (void)ctx;uint32_t current;
 return !source&&performance_usb_route(&current)==1&&current==route;
}
/* Main-only, called while the existing native preview critical section owns
 * replacement. No extra104-byte snapshot copy is added to the audio ISR. */
static void eul_remote_before_replace(void){
 if(!eul_remote.owner_ticket||eul.ticket!=eul_remote.owner_ticket)return;
 if(ui_euclidean_live_readback(1,eul.ticket,&eul_remote_terminal,sizeof eul_remote_terminal)!=0)return;
 if(eul_remote_terminal.state==EUL_READY){eul_remote_terminal.state=EUL_DONE;eul_remote_terminal.result=AC8_EUCLIDEAN_STALE;}
 eul_remote_terminal_valid=1;
}
static int eul_remote_preview(void *ctx,const ac8_euclidean_group_request *q,uint32_t *ticket,uint32_t source,uint32_t route){
 (void)ctx;uint32_t irq=plat_control_enter();
 int rc=eul_remote_current(0,source,route)?ui_euclidean_live_preview(q,ticket):AC8_EUCLIDEAN_ROUTE;
 if(!rc)eul_remote_terminal_valid=0;
 plat_control_leave(irq);return rc;
}
static int eul_remote_arm(void *ctx,uint32_t ticket,unsigned unit,uint32_t source,uint32_t route){
 (void)ctx;uint32_t irq=plat_control_enter();
 int rc=eul_remote_current(0,source,route)?ui_euclidean_live_confirm(ticket,unit):AC8_EUCLIDEAN_ROUTE;
 plat_control_leave(irq);return rc;
}
static int eul_remote_cancel(void *ctx,uint32_t ticket,uint32_t source,uint32_t route){
 (void)ctx;uint32_t irq=plat_control_enter();
 int rc=eul_remote_current(0,source,route)?ui_euclidean_live_cancel(ticket):AC8_EUCLIDEAN_ROUTE;
 plat_control_leave(irq);return rc;
}
static int eul_remote_read(void *ctx,uint32_t ticket,eul_readback *out){
 (void)ctx;
 if(ticket&&eul_remote_terminal_valid&&ticket==eul_remote_terminal.ticket){*out=eul_remote_terminal;return LR_READ_RETAINED;}
 return ui_euclidean_live_readback(1,ticket,out,sizeof *out);
}
static const lr_backend EUL_REMOTE_BACKEND={0,eul_remote_current,eul_remote_preview,eul_remote_arm,eul_remote_cancel,eul_remote_read};
/* Publication linearizes at this short late decision. Main remains excluded
 * by the offered owner interval until the already-validated commit finishes.
 * No shadow scan, history eviction or project/history write masks IRQs here. */
static int eul_remote_admit(void *ctx){
 (void)ctx;uint32_t irq=plat_control_enter();int rc=0;
 if(!lr_publication_allowed(&eul_remote,eul.ticket,&EUL_REMOTE_BACKEND))rc=UP_ROUTE;
 else if(!seq.playing||seq.transport_hold||seq.transport_stage||seq.req_stop||seq.req_start||seq.req_cont||seq.clock.pending||(seq.clock.flags&CLOCK_RETIRED)||
  eul.schedule.generation!=seq.clock.generation||eul.schedule.epoch!=seq.transport_epoch||eul.schedule.stop!=seq.stop_epoch||
  eul.source!=(unsigned)!!seq.ext||eul.block!=seq.song_pos||memcmp(eul.patterns,(const void *)seq.ppat,5)||
  engine_queue_read()!=engine_queue_written()||engine_queue_written()!=eul.context[3])rc=UP_STALE;
 plat_control_leave(irq);return rc;
}
static int eul_remote_commit(const up_delta *changes,unsigned count){
 if(!eul_remote.owner_ticket||eul.ticket!=eul_remote.owner_ticket)return up_commit(&undo,changes,count,4096);
 int rc=up_commit_guarded(&undo,changes,count,4096,eul_remote_admit,0);
 return rc==UP_ROUTE?AC8_EUCLIDEAN_ROUTE:rc;
}
POLY_COLD void ui_euclidean_live_remote_poll(void){
 if(!eul_remote.owner_ticket||eul.ticket!=eul_remote.owner_ticket)return;
 uint32_t irq=plat_control_enter();
 if(eul_active()&&!eul_remote_current(0,eul_remote.owner_source,eul_remote.owner_route))eul_done(AC8_EUCLIDEAN_ROUTE);
 plat_control_leave(irq);
}
POLY_COLD int ui_euclidean_live_remote_begin(const uint32_t boot[4],int verified){return lr_begin(&eul_remote,boot,verified);}
typedef struct {const performance_route_guard *route;const egw_snapshot_io *io;} eul_remote_sink;
static int eul_remote_reserve(void *ctx,uint32_t source,uint32_t route,unsigned bound){
 eul_remote_sink *sink=ctx;return sink->io->transport.reserve(sink->io->transport.ctx,source,route,bound);
}
static void eul_remote_abort(void *ctx,uint32_t source,uint32_t route){
 (void)source;(void)route;eul_remote_sink *sink=ctx;sink->io->transport.cancel(sink->io->transport.ctx);
}
static int eul_remote_words(void *ctx,uint32_t source,uint32_t route,const uint8_t *header,const uint32_t *words,unsigned count){
 eul_remote_sink *sink=ctx;
 if(sink->route->current(sink->route->ctx,source,route)!=1){sink->io->transport.cancel(sink->io->transport.ctx);return 0;}
 return sink->io->commit_words(sink->io->transport.ctx,source,route,header,words,count);
}
POLY_COLD int ui_euclidean_live_remote_wire(const uint8_t *input,unsigned n,const performance_route_guard *route,const egw_snapshot_io *sink){
 if(!route||!route->current||!sink||!sink->transport.reserve||!sink->transport.cancel||!sink->commit_words)return LR_ROUTE;
 if(route->current(route->ctx,route->source,route->route)!=1)return LR_ROUTE;
 eul_remote_sink ctx={route,sink};
 const lrw_io io={.ctx=&ctx,.reserve=eul_remote_reserve,.cancel=eul_remote_abort,.commit_words=eul_remote_words};
 uint8_t header[32];unsigned written;
 return lrw_process(&eul_remote,input,n,header,sizeof header,&written,&EUL_REMOTE_BACKEND,&io,route->source,route->route);
}
