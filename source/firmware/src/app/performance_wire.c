/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_wire.h"
#include "performance_usb.h"
#include "performance_delivery.h"
#include "plat.h"
#include <string.h>
static uint8_t pu_frame[118] X0X_POOL;
static uint32_t pu_started,pu_ready,pu_command,pu_route,pu_seen;
static int current(void *ctx,uint32_t source,uint32_t route){(void)ctx;uint32_t now;return !source && performance_usb_route(&now)==1 && now==route;}
static int reserve(void *ctx,uint32_t source,uint32_t route,uint32_t max){(void)ctx;if(source || max>PW_MAX_REPLY)return -1;return performance_usb_reserve(route,max+6u);}
static int commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *p,uint32_t n){
 (void)ctx;if(source || n>PW_MAX_REPLY){performance_usb_cancel(route);return -1;}
 pu_frame[0]=0xf0;pu_frame[1]=0x7d;pu_frame[2]=0x46;pu_frame[3]=0x4c;pu_frame[4]=(uint8_t)pu_command;
 memcpy(pu_frame+5,p,n);pu_frame[n+5]=0xf7;return performance_usb_commit(pu_frame,n+6u,route);
}
static void cancel(void *ctx){(void)ctx;performance_usb_cancel(pu_route);}
static const pd_io native_io={0,reserve,commit,cancel};
int pu_begin(unsigned command,int verified_assignment){
 if(pu_started)return -2;pu_started=1;if(verified_assignment!=1 || command>127)return -1;pu_command=command;pu_ready=1;return 0;
}
int pu_abandon(void){if(pu_seen)performance_usb_cancel(pu_route);return pd_abandon();}
static int sync_route(void){
 uint32_t route;int ready=performance_usb_route(&route);
 if(pu_seen && route!=pu_route)pu_abandon();
 pu_route=route;pu_seen=1;return ready==1;
}
int pu_service(const uint8_t *request,uint32_t n,uint32_t source,uint32_t route){
 if(!pu_ready || source || !sync_route() || route!=pu_route)return PDEL_ROUTE;
 performance_route_guard guard={0,current,source,route};
 int rc=pd_service_routed(request,n,source,route,&native_io,&guard);
 if(!sync_route() || route!=pu_route)return PDEL_ROUTE;return rc;
}
int pu_pump(void){uint32_t old=pu_route,seen=pu_seen;if(!pu_ready || !sync_route() || (seen && old!=pu_route))return PDEL_ROUTE;uint32_t route=pu_route;int rc=pd_pump(0,route,&native_io);if(!sync_route() || route!=pu_route)return PDEL_ROUTE;return rc;}
#endif
