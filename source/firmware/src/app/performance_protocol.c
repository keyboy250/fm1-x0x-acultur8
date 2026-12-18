/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_protocol.h"
#include "performance_readback.h"
#include "plat.h"
#include <string.h>
typedef struct {uint32_t op,n,w[10];} pw_request;
typedef struct {uint32_t op,id,code,n,w[16];} pw_reply;
typedef struct {uint32_t used;pw_request request;pw_reply reply;} pw_cache_entry;
typedef struct {uint32_t boot[4],started,ready,highwater,nextslot;pw_cache_entry cache[PW_CACHE];} pw_state;
static pw_state pw X0X_POOL;
typedef char pw_result_layout[(sizeof(performance_result)==32)?1:-1];
typedef char pw_snapshot_layout[(sizeof(performance_readback)==64)?1:-1];
#ifdef X0X_AUTO_BREAK_PROTOTYPE
#include "auto_break_settings.h"
#include "performance_settings.h"
#include "x0x.h"
static const uint8_t request_words[]={1,5,10,6,1,8,10,7,7,8,6
#ifdef X0X_PERFORMANCE_MOTION_WIRE
,7,7,1
#endif
};
#else
static const uint8_t request_words[]={1,5,10,6};
#endif
int pw_begin(const uint32_t boot[4],int verified_fresh_identity){
 if(pw.started)return -2;
 pw.started=1;
 if(!boot || verified_fresh_identity!=1 || !(boot[0]|boot[1]|boot[2]|boot[3]))return -1;
 memcpy(pw.boot,boot,sizeof pw.boot);pw.ready=1;return 0;
}
static int decode(const uint8_t *p,uint32_t n,pw_request *q){
 if(!p || n<2 || n>PW_MAX_REQUEST || p[0]!=PW_VERSION || p[1]>=sizeof request_words)return PW_BAD_FRAME;
 memset(q,0,sizeof *q);q->op=p[1];q->n=request_words[q->op];
 if(n!=2+q->n*5)return PW_BAD_FRAME;
 for(uint32_t j=0;j<q->n;j++){
  uint32_t v=0;
  for(uint32_t b=0;b<5;b++){
   uint8_t x=p[2+j*5+b];if(x>127 || (b==4 && x>15))return PW_BAD_FRAME;
   v|=(uint32_t)x<<(b*7);
  }
  q->w[j]=v;
 }
 return PW_OK;
}
static void word(uint8_t *p,uint32_t v){for(unsigned b=0;b<5;b++)p[b]=(uint8_t)((v>>(7*b))&127u);}
static void encode(const pw_reply *r,uint8_t *p,uint32_t *n){
 p[0]=PW_VERSION;p[1]=(uint8_t)(64u|r->op);
 for(unsigned i=0;i<4;i++)word(p+2+5*i,pw.boot[i]);
 word(p+22,r->id);word(p+27,r->code);
 for(unsigned i=0;i<r->n;i++)word(p+32+5*i,r->w[i]);*n=32+5*r->n;
}
#ifdef X0X_AUTO_BREAK_PROTOTYPE
#include "automatic_protocol.inc"
#endif
#ifdef X0X_PERFORMANCE_MOTION_WIRE
#include "performance_motion_protocol.inc"
#endif
static void handle(const pw_request *q,pw_reply *r,const performance_route_guard *guard){
 memset(r,0,sizeof *r);r->op=q->op;r->id=q->w[(q->op==PW_CAPS||q->op==PW_AUTO_CAPS
#ifdef X0X_PERFORMANCE_MOTION_WIRE
 ||q->op==PW_MOTION_CAPS
#endif
 )?0:4];
 if(!r->id){r->code=PW_BAD_ID;return;}
 if(q->op==PW_CAPS){
  performance_readback snapshot;engine_performance_readback(&snapshot);
  r->w[0]=PW_VERSION;r->w[1]=7u|(pw.ready?8u:0u);r->w[2]=0x00ffffffu;r->w[3]=4;
  r->w[4]=PR_SLOTS;r->w[5]=PW_CACHE;r->w[6]=7; /* manual, solo, group intent only */
  r->w[7]=0; /* no arbitrary seek, external fade, configuration or persistence capability */
  r->w[8]=PR_VERSION;r->w[9]=snapshot.enabled;r->w[10]=snapshot.epoch;r->w[11]=snapshot.clock;
  r->w[12]=PW_MAX_REQUEST;r->w[13]=PW_MAX_REPLY;r->w[14]=pw.highwater;r->w[15]=pw.highwater==UINT32_MAX;r->n=16;return;
 }
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 if(q->op==PW_AUTO_CAPS){automatic_caps(r);return;}
#endif
#ifdef X0X_PERFORMANCE_MOTION_WIRE
 if(q->op==PW_MOTION_CAPS){memcpy(r->w,pwm_schema,sizeof pwm_schema);r->w[5]=1;r->w[6]=pw.ready;r->n=7;return;}
#endif
 if(!pw.ready){r->code=PW_NO_SESSION;return;}
 if(memcmp(q->w,pw.boot,sizeof pw.boot)){r->code=PW_BAD_SESSION;return;}
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 if(q->op==PW_AUTO_STATE){automatic_snapshot(q,r);return;}
 if(q->op==PW_AUTO_RECEIPT){automatic_receipt(q,r);return;}
#endif
#ifdef X0X_PERFORMANCE_MOTION_WIRE
 if(q->op==PW_MOTION_PAGE){pwm_query(q,r,guard);return;}
#endif
 if(q->op==PW_SNAPSHOT){
  performance_readback snapshot;engine_performance_readback(&snapshot);memcpy(r->w,&snapshot,sizeof snapshot);r->n=16;return;
 }
 if(q->op==PW_RESULT){
  performance_result result={0};int rc=engine_performance_result(q->w[5],&result);
  r->w[0]=(uint32_t)rc;
  /* Result body is rc plus7 fields; token is the request's explicit operand. */
  r->w[1]=result.status;r->w[2]=result.op;r->w[3]=result.index;r->w[4]=result.state;r->w[5]=result.epoch;r->w[6]=result.clock;r->w[7]=result.tick;r->n=8;return;
 }
 for(unsigned i=0;i<PW_CACHE;i++)if(pw.cache[i].used && pw.cache[i].request.w[4]==r->id){
  if(memcmp(q,&pw.cache[i].request,sizeof *q)){r->code=PW_CONFLICT;return;}
  *r=pw.cache[i].reply;return;
 }
 if(r->id<=pw.highwater){r->code=PW_EXPIRED;return;}
#ifdef X0X_PERFORMANCE_MOTION_WIRE
 if(q->op==PW_MOTION_CAPTURE){pwm_query(q,r,guard);if(r->code==PW_BAD_ROUTE)return;}else
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 if(q->op>=PW_AUTO_SET){if(automatic_mutate(q,r,guard))return;}else
#endif
 {
 uint32_t token=0;int rc=guard?engine_performance_submit_routed(q->w[7],q->w[8],q->w[9],q->w[5],q->w[6],guard,&token):engine_performance_submit_guarded(q->w[7],q->w[8],q->w[9],q->w[5],q->w[6],&token);
 if(rc==-7){r->code=PW_BAD_ROUTE;return;}
 if(rc==-6)r->code=PW_STALE_CONTEXT;
 else if(rc==-4)r->code=PW_EXHAUSTED;
 r->w[0]=(uint32_t)rc;r->w[1]=token;
 if(token){performance_result result;int query=engine_performance_result(token,&result);if(!query)r->w[2]=result.status;}
 r->w[3]=q->w[5];r->w[4]=q->w[6];r->n=5;
 }
 pw.highwater=r->id;
 pw_cache_entry *entry=&pw.cache[pw.nextslot];pw.nextslot=(pw.nextslot+1u)%PW_CACHE;entry->request=*q;entry->reply=*r;entry->used=1;
}
static int process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard){
 if(!written)return PW_BAD_BUFFER;*written=0;
 /* Reserve the maximum complete reply BEFORE admitting any mutation. */
 if(!output || capacity<PW_MAX_REPLY)return PW_BAD_BUFFER;
 pw_request q;int rc=decode(input,n,&q);if(rc)return rc;
 pw_reply r;handle(&q,&r,guard);encode(&r,output,written);return PW_OK;
}
int pw_process(const uint8_t *p,uint32_t n,uint8_t *out,uint32_t cap,uint32_t *written){return process(p,n,out,cap,written,0);}
int pw_process_routed(const uint8_t *p,uint32_t n,uint8_t *out,uint32_t cap,uint32_t *written,const performance_route_guard *guard){if(!guard || !guard->current){if(written)*written=0;return PW_BAD_ROUTE;}return process(p,n,out,cap,written,guard);}
#endif
