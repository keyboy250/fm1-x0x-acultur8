/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_delivery.h"
#include "plat.h"
#include <string.h>
static struct {uint32_t pending,source,route,request_n,reply_n;uint8_t request[PW_MAX_REQUEST],reply[PW_MAX_REPLY];} delivery X0X_POOL;
static int valid_io(const pd_io *io){return io && io->reserve && io->commit && io->cancel;}
int pd_pump(uint32_t source,uint32_t route,const pd_io *io){
 if(!valid_io(io))return PDEL_INVALID;
 if(!delivery.pending)return PDEL_SENT;
 if(source!=delivery.source || route!=delivery.route)return PDEL_ROUTE;
 int reserved=io->reserve(io->ctx,source,route,PW_MAX_REPLY);
 if(reserved<=0)return reserved<0?PDEL_ROUTE:PDEL_WAIT;
 int sent=io->commit(io->ctx,source,route,delivery.reply,delivery.reply_n);
 if(sent==1){delivery.pending=0;return PDEL_SENT;}
 return PDEL_WAIT;
}
static int service(const uint8_t *request,uint32_t n,uint32_t source,uint32_t route,const pd_io *io,const performance_route_guard *guard){
 if(!request || n>PW_MAX_REQUEST || !valid_io(io))return PDEL_INVALID;
 if(delivery.pending){
  if(source!=delivery.source || route!=delivery.route)return PDEL_ROUTE;
  if(n!=delivery.request_n || memcmp(request,delivery.request,n))return PDEL_BUSY;
  return pd_pump(source,route,io);
 }
 int reserved=io->reserve(io->ctx,source,route,PW_MAX_REPLY);
 if(reserved<=0)return reserved<0?PDEL_ROUTE:PDEL_WAIT;
 uint32_t written=0;int rc=guard?pw_process_routed(request,n,delivery.reply,sizeof delivery.reply,&written,guard):pw_process(request,n,delivery.reply,sizeof delivery.reply,&written);
 if(rc){io->cancel(io->ctx);return PDEL_INVALID;}
 memcpy(delivery.request,request,n);delivery.request_n=n;delivery.source=source;delivery.route=route;delivery.reply_n=written;delivery.pending=1;
 int sent=io->commit(io->ctx,source,route,delivery.reply,written);
 if(sent==1){delivery.pending=0;return PDEL_SENT;}
 return PDEL_WAIT;
}
int pd_service(const uint8_t *p,uint32_t n,uint32_t source,uint32_t route,const pd_io *io){return service(p,n,source,route,io,0);}
int pd_service_routed(const uint8_t *p,uint32_t n,uint32_t source,uint32_t route,const pd_io *io,const performance_route_guard *guard){if(!guard || !guard->current || guard->source!=source || guard->route!=route)return PDEL_ROUTE;return service(p,n,source,route,io,guard);}
int pd_pending(void){return delivery.pending!=0;}
int pd_abandon(void){int pending=delivery.pending!=0;memset(&delivery,0,sizeof delivery);return pending;}
int pd_try_enqueue(pd_queue *q,const uint8_t *frame,uint32_t n,uint32_t expected_route){
 if(!q || !q->words || !q->write || !q->read || !q->route || !q->connected || !q->enter || !q->leave || !q->capacity || q->capacity>0x7fffffffu || !frame || n<2 || n>118 || frame[0]!=0xf0 || frame[n-1]!=0xf7)return PDEL_INVALID;
 for(uint32_t i=1;i+1<n;i++)if(frame[i]&128u)return PDEL_INVALID;
 if(!*q->connected || *q->route!=expected_route)return PDEL_ROUTE;
 uint32_t start=*q->write,used=start-*q->read,packets=(n+2u)/3u;
 if(used>q->capacity || packets>q->capacity-used)return PDEL_WAIT;
 uint32_t off=0;
 for(uint32_t i=0;i<n;){
  uint32_t k=n-i<3u?n-i:3u,cin=i+k<n?4u:4u+k;
  uint32_t packet=cin|((uint32_t)frame[i]<<8)|(k>1?(uint32_t)frame[i+1]<<16:0)|(k>2?(uint32_t)frame[i+2]<<24:0);
  q->words[(start+off)%q->capacity]=packet;off++;i+=k;
 }
 uint32_t saved=q->enter(q->ctx);int rc;
 if(!*q->connected || *q->route!=expected_route || *q->write!=start)rc=PDEL_ROUTE;
 else{__asm__ volatile("" ::: "memory");*q->write=start+packets;rc=PDEL_SENT;}
 q->leave(q->ctx,saved);return rc;
}
#endif
