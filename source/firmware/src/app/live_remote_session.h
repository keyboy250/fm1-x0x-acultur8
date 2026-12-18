/* SPDX-License-Identifier: GPL-3.0-only */
/* Isolated serialized-main component. No command address or transport binding.
 * The native adapter MUST recheck publication_allowed at the actual commit,
 * and recheck the route at each callback's mutation point. Main-loop polling
 * alone cannot establish retirement safety during an audio interval. */
#pragma once
#include <stdint.h>
#ifndef LR_NATIVE_LIB
#include <string.h>
#endif
#include "app/euclidean_project.h"
#include "app/euclidean_live_readback.h"

enum {LR_VERSION=1,LR_PREVIEW=1,LR_ARM=2,LR_CANCEL=3};
enum {LR_READ_RETAINED=1};
enum {LR_OK,LR_FRAME,LR_VERSION_ERROR,LR_NOT_READY,LR_SESSION,LR_ROUTE,
      LR_ID,LR_CONFLICT,LR_EXPIRED,LR_MISSING,LR_OWNER,LR_BUFFER};
typedef struct {
 uint32_t version,op,id,ticket,unit,boot[4];
 ac8_euclidean_group_request recipe;
} lr_request;
typedef struct {uint32_t id,ticket;int32_t result;} lr_receipt;
typedef struct {
 uint32_t boot[4],highwater,owner_ticket,owner_source,owner_route;
 lr_request last;
 lr_receipt receipt;
 uint32_t last_source,last_route;
 uint8_t started,ready;
} lr_session;
typedef struct {
 void *ctx;
 int (*current)(void *,uint32_t,uint32_t);
 int (*preview)(void *,const ac8_euclidean_group_request *,uint32_t *,uint32_t,uint32_t);
 int (*arm)(void *,uint32_t,unsigned,uint32_t,uint32_t);
 int (*cancel)(void *,uint32_t,uint32_t,uint32_t);
 int (*read)(void *,uint32_t,eul_readback *);
} lr_backend;
typedef char lr_session_budget[(sizeof(lr_session)<=224)?1:-1];
typedef char lr_request_layout[(sizeof(lr_request)==140)?1:-1];

static int lr_overlap(const void *a,unsigned an,const void *b,unsigned bn){
 uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
 if(!a||!b||x>UINTPTR_MAX-an||y>UINTPTR_MAX-bn)return 1;
 return x<y+bn&&y<x+an;
}

static int lr_begin(lr_session *s,const uint32_t boot[4],int verified){
 if(!s)return LR_BUFFER;
 if(s->started)return LR_SESSION;
 s->started=1;
 if(verified!=1||!boot||(!boot[0]&&!boot[1]&&!boot[2]&&!boot[3]))return LR_NOT_READY;
 memcpy(s->boot,boot,16);s->ready=1;return LR_OK;
}
static int lr_route(const lr_backend *b,uint32_t source,uint32_t route){
 return b&&b->current&&b->current(b->ctx,source,route)==1;
}
static int lr_admit(const lr_session *s,uint32_t version,const uint32_t boot[4],const lr_backend *b,uint32_t source,uint32_t route){
 if(!s||!boot)return LR_BUFFER;
 if(version!=LR_VERSION)return LR_VERSION_ERROR;
 if(!s->ready)return LR_NOT_READY;
 if(memcmp(boot,s->boot,16))return LR_SESSION;
 return lr_route(b,source,route)?LR_OK:LR_ROUTE;
}
/* Typed capability words: version,ready,highwater,lanes,steps,operations,
 * receipt depth,request bytes,boot[4]. No physical wire opcode is assigned. */
static int lr_caps(const lr_session *s,uint32_t version,uint32_t out[12],const lr_backend *b,uint32_t source,uint32_t route){
#ifndef LR_TRUSTED_OUTPUTS
 if(!s||!out||lr_overlap(out,48,s,sizeof *s))return LR_BUFFER;
#endif
 if(version!=LR_VERSION)return LR_VERSION_ERROR;
 if(!lr_route(b,source,route))return LR_ROUTE;
 uint32_t value[12]={LR_VERSION,s->ready,s->highwater,24,64,63,1,sizeof(lr_request),0,0,0,0};
 memcpy(value+8,s->boot,16);memcpy(out,value,sizeof value);return LR_OK;
}
static int lr_recipe_valid(const ac8_euclidean_group_request *q){
 if(q->version!=1||q->pattern>=32||(q->block>=192&&q->block!=255)||!q->count||q->count>24)return 0;
 for(unsigned i=0;i<25;i++){
  const ac8_euclidean_group_lane *r=q->lane+i;
  if(i>=q->count){if(r->lane||r->steps||r->hits||r->rotation)return 0;continue;}
  if(r->lane>=24||(i&&r->lane<=q->lane[i-1].lane)||!r->steps||r->steps>64||r->hits>r->steps||r->rotation>=r->steps)return 0;
 }
 return 1;
}
static int lr_request_valid(const lr_request *q){
 if(!q->id)return LR_ID;
 if(q->op==LR_PREVIEW)return !q->ticket&&!q->unit&&lr_recipe_valid(&q->recipe)?LR_OK:LR_FRAME;
 ac8_euclidean_group_request zero={0};
 if(memcmp(&q->recipe,&zero,sizeof zero)||!q->ticket)return LR_FRAME;
 if(q->op==LR_ARM)return q->unit==24||q->unit==96?LR_OK:LR_FRAME;
 if(q->op==LR_CANCEL)return !q->unit?LR_OK:LR_FRAME;
 return LR_FRAME;
}
static int lr_owner(const lr_session *s,uint32_t source,uint32_t route){
 return s->owner_source==source&&s->owner_route==route;
}
/* Keep retired ownership as a tombstone. Clearing owner_ticket on disconnect
 * would turn the old native ticket into an apparently unowned publication. */
static int lr_publication_allowed(const lr_session *s,uint32_t live_ticket,const lr_backend *b){
 return !s->owner_ticket||live_ticket!=s->owner_ticket||lr_route(b,s->owner_source,s->owner_route);
}
static int lr_control(lr_session *s,const lr_request *q,lr_receipt *out,const lr_backend *b,uint32_t source,uint32_t route){
 if(!s||!q||!out||!b||!b->preview||!b->arm||!b->cancel||!b->read)return LR_BUFFER;
#ifndef LR_TRUSTED_OUTPUTS
 if(lr_overlap(q,sizeof *q,s,sizeof *s)||lr_overlap(out,sizeof *out,s,sizeof *s)||lr_overlap(out,sizeof *out,q,sizeof *q))return LR_BUFFER;
#endif
 int code=lr_admit(s,q->version,q->boot,b,source,route);if(code)return code;
 code=lr_request_valid(q);if(code)return code;
 if(q->id==s->highwater){
  if(source!=s->last_source||route!=s->last_route)return LR_OWNER;
  if(memcmp(q,&s->last,sizeof *q))return LR_CONFLICT;
  *out=s->receipt;return LR_OK;
 }
 if(q->id<s->highwater)return LR_EXPIRED;
 if(q->op!=LR_PREVIEW){
  if(q->ticket!=s->owner_ticket||!lr_owner(s,source,route))return LR_OWNER;
 }else if(s->owner_ticket&&!lr_owner(s,source,route)){
  eul_readback status;int rc=b->read(b->ctx,s->owner_ticket,&status);
  /* A stale ticket means another native owner has replaced it. A backend
   * error other than stale cannot grant permission to steal a pending edit. */
  if(rc!=AC8_EUCLIDEAN_STALE&&((rc!=0&&rc!=LR_READ_RETAINED)||status.state!=5))return LR_OWNER;
 }
 if(!lr_route(b,source,route))return LR_ROUTE;
 lr_receipt value={q->id,q->ticket,0};
 if(q->op==LR_PREVIEW){
  uint32_t ticket=0;value.result=b->preview(b->ctx,&q->recipe,&ticket,source,route);
  if(!value.result){value.ticket=ticket;s->owner_ticket=ticket;s->owner_source=source;s->owner_route=route;}
 }else if(q->op==LR_ARM)value.result=b->arm(b->ctx,q->ticket,q->unit,source,route);
 else value.result=b->cancel(b->ctx,q->ticket,source,route);
 /* Cache before delivery. Native refusal is also a stable receipt; a caller
  * wanting a fresh attempt after BUSY must use a new mutation ID. */
 s->last=*q;s->receipt=value;s->last_source=source;s->last_route=route;s->highwater=q->id;
 *out=value;return LR_OK;
}
static int lr_result(const lr_session *s,uint32_t version,const uint32_t boot[4],uint32_t id,lr_receipt *out,const lr_backend *b,uint32_t source,uint32_t route){
 if(!out||!id)return !out?LR_BUFFER:LR_ID;
#ifndef LR_TRUSTED_OUTPUTS
 if(!s||!boot||lr_overlap(out,sizeof *out,s,sizeof *s)||lr_overlap(out,sizeof *out,boot,16))return LR_BUFFER;
#endif
 int code=lr_admit(s,version,boot,b,source,route);if(code)return code;
 if(id!=s->highwater)return id<s->highwater?LR_EXPIRED:LR_MISSING;
 if(source!=s->last_source||route!=s->last_route)return LR_OWNER;
 *out=s->receipt;return LR_OK;
}
static int lr_status(const lr_session *s,uint32_t version,const uint32_t boot[4],uint32_t ticket,eul_readback *out,int *native_result,const lr_backend *b,uint32_t source,uint32_t route){
 if(!out||!native_result||!b||!b->read)return LR_BUFFER;
#ifndef LR_TRUSTED_OUTPUTS
 if(!s||!boot||lr_overlap(out,sizeof *out,s,sizeof *s)||lr_overlap(native_result,sizeof *native_result,s,sizeof *s)||lr_overlap(out,sizeof *out,native_result,sizeof *native_result)||lr_overlap(out,sizeof *out,boot,16)||lr_overlap(native_result,sizeof *native_result,boot,16))return LR_BUFFER;
#endif
 int code=lr_admit(s,version,boot,b,source,route);if(code)return code;
 if(s->owner_ticket&&(!ticket||ticket==s->owner_ticket)&&!lr_owner(s,source,route))return LR_OWNER;
 eul_readback snapshot;int rc=b->read(b->ctx,ticket,&snapshot);
 *native_result=rc;if(rc==0||rc==LR_READ_RETAINED)*out=snapshot;return LR_OK;
}
