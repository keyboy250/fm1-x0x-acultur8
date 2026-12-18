#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
/* Private bounded payload codec. No editor command/address is registered.
 * All request bytes are decoded before reserve may recycle the RX buffer.
 * commit consumes its reservation on both success and delivery failure. */
#pragma once
#include "live_remote_session.h"
enum {LRW_VERSION=4,LRW_CAPS=0,LRW_STATUS=4,LRW_RESULT=5,LRW_MAX_REQUEST=162,LRW_MAX_REPLY=172};
enum {LRW_WAIT=12,LRW_DELIVERY=13};
typedef struct {
 void *ctx;
 int (*reserve)(void *,uint32_t,uint32_t,unsigned);
 int (*commit)(void *,uint32_t,uint32_t,const uint8_t *,unsigned);
 void (*cancel)(void *,uint32_t,uint32_t);
#ifdef LRW_SNAPSHOT
 int (*commit_words)(void *,uint32_t,uint32_t,const uint8_t *,const uint32_t *,unsigned);
#endif
} lrw_io;
static uint32_t lrw_crc(const uint8_t *p,unsigned n){return x0x_crc32_continue(0,p,n);}
static void lrw_word(uint8_t *p,uint32_t v){for(unsigned i=0;i<5;i++)p[i]=(uint8_t)((v>>(i*7))&127u);}
static int lrw_read(const uint8_t *p,uint32_t *v){
 *v=0;for(unsigned i=0;i<5;i++){if(p[i]>127||(i==4&&p[i]>15))return 0;*v|=(uint32_t)p[i]<<(i*7);}return 1;
}
static int lrw_decode(const uint8_t *p,unsigned n,lr_request *q){
 static const uint8_t arity[6]={1,31,7,6,6,6};
 if(!p||!q||n<7)return LR_FRAME;
 if(p[0]!=LRW_VERSION)return LR_VERSION_ERROR;
 if(p[1]>LRW_RESULT||n!=7u+5u*arity[p[1]])return LR_FRAME;
 uint32_t crc;if(!lrw_read(p+n-5,&crc)||crc!=lrw_crc(p,n-5))return LR_FRAME;
 memset(q,0,sizeof *q);q->version=LR_VERSION;q->op=p[1];
 if(q->op==LRW_CAPS){if(!lrw_read(p+2,&q->id))return LR_FRAME;}
 else{
  for(unsigned i=0;i<4;i++)if(!lrw_read(p+2+5*i,q->boot+i))return LR_FRAME;
  if(!lrw_read(p+22,&q->id))return LR_FRAME;
  if(q->op==LR_PREVIEW){
   uint8_t *recipe=(uint8_t *)&q->recipe;
   for(unsigned i=0;i<26;i++){
    uint32_t value;if(!lrw_read(p+27+5*i,&value))return LR_FRAME;
    for(unsigned byte=0;byte<4;byte++)recipe[i*4+byte]=(uint8_t)(value>>(8*byte));
   }
  }else{
   if(!lrw_read(p+27,&q->ticket))return LR_FRAME;
   if(q->op==LR_ARM&&!lrw_read(p+32,&q->unit))return LR_FRAME;
  }
 }
 return q->id?LR_OK:LR_ID;
}
/* Explicit field packing avoids host struct byte order and incidental padding.
 * Snapshot words match the documented104-byte native ABI in little endian. */
static void lrw_snapshot_words(uint32_t out[26],const eul_readback *r){
#ifdef LRW_NATIVE_LAYOUT
#if !defined(__BYTE_ORDER__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Compact native snapshot requires the qualified little endian ABI
#endif
 memcpy(out,r,104);
#else
 out[0]=r->protocol;out[1]=r->ticket;out[2]=r->changed;out[3]=(uint32_t)r->result;
 out[4]=r->tick_lo;out[5]=r->tick_hi;out[6]=r->generation;out[7]=r->age;
 out[8]=r->role_source|((uint32_t)r->clock_state<<8)|((uint32_t)r->clock_pending<<16)|((uint32_t)r->clock_flags<<24);
 out[9]=r->epoch;out[10]=r->stop;out[11]=r->due_lo;out[12]=r->due_hi;out[13]=r->origin_lo;out[14]=r->origin_hi;
 out[15]=r->captured_generation;out[16]=r->captured_epoch;out[17]=r->captured_stop;
 out[18]=r->captured_block|((uint32_t)r->locks<<16);
 out[19]=r->ties|((uint32_t)r->captured_patterns[0]<<16)|((uint32_t)r->captured_patterns[1]<<24);
 out[20]=r->captured_patterns[2]|((uint32_t)r->captured_patterns[3]<<8)|((uint32_t)r->captured_patterns[4]<<16)|((uint32_t)r->state<<24);
 out[21]=r->unit|((uint32_t)r->idle<<8)|((uint32_t)r->phase<<16)|((uint32_t)r->seen<<24);
 out[22]=r->captured_source|((uint32_t)r->exact<<8)|((uint32_t)r->captured<<16)|((uint32_t)r->external<<24);
 out[23]=r->playing|((uint32_t)r->hold<<8)|((uint32_t)r->stage<<16)|((uint32_t)r->patterns[0]<<24);
 out[24]=r->patterns[1]|((uint32_t)r->patterns[2]<<8)|((uint32_t)r->patterns[3]<<16)|((uint32_t)r->patterns[4]<<24);
 out[25]=r->block|((uint32_t)r->reserved<<16);
#endif
}
static int lrw_process(lr_session *s,const uint8_t *input,unsigned n,uint8_t *output,unsigned capacity,unsigned *written,const lr_backend *backend,const lrw_io *io,uint32_t source,uint32_t route){
 if(!s||!written||!output)return LR_BUFFER;
#ifndef LR_TRUSTED_OUTPUTS
 if(lr_overlap(written,sizeof *written,s,sizeof *s)||lr_overlap(output,capacity,s,sizeof *s)||lr_overlap(written,sizeof *written,output,capacity))return LR_BUFFER;
#endif
#ifndef LR_TRUSTED_OUTPUTS
 if(input&&lr_overlap(written,sizeof *written,input,n))return LR_BUFFER;
#endif
 *written=0;
 lr_request q;int code=lrw_decode(input,n,&q);if(code)return code;
 unsigned bound=q.op==LRW_STATUS?LRW_MAX_REPLY:q.op==LRW_CAPS?107:52;
#ifdef LRW_SNAPSHOT
 if(capacity<32)return LR_BUFFER;
#else
 if(capacity<bound)return LR_BUFFER;
#endif
 if(!io||!io->reserve||!io->cancel||
#ifdef LRW_SNAPSHOT
 !io->commit_words||
#else
 !io->commit||
#endif
 !lr_route(backend,source,route))return LR_ROUTE;
 int reserved=io->reserve(io->ctx,source,route,bound);
 if(reserved!=1)return reserved<0?LR_ROUTE:LRW_WAIT;
 if(!lr_route(backend,source,route)){io->cancel(io->ctx,source,route);return LR_ROUTE;}
 uint32_t words[27]={0};unsigned count=0;
 if(q.op==LRW_CAPS){
  code=lr_caps(s,q.version,words,backend,source,route);
  if(!code){words[0]=LRW_VERSION;words[12]=LRW_MAX_REQUEST;words[13]=LRW_MAX_REPLY;count=14;}
 }else if(q.op==LRW_STATUS){
  eul_readback snapshot;int native_result=0;
  code=lr_status(s,q.version,q.boot,q.ticket,&snapshot,&native_result,backend,source,route);
  if(!code){words[0]=(uint32_t)native_result;count=1;if(native_result==0||native_result==LR_READ_RETAINED){lrw_snapshot_words(words+1,&snapshot);count=27;}}
 }else{
  lr_receipt receipt;
  code=q.op==LRW_RESULT?lr_result(s,q.version,q.boot,q.ticket,&receipt,backend,source,route):lr_control(s,&q,&receipt,backend,source,route);
  if(!code){words[0]=receipt.id;words[1]=receipt.ticket;words[2]=(uint32_t)receipt.result;count=3;}
 }
 if(!lr_route(backend,source,route)){io->cancel(io->ctx,source,route);return LR_ROUTE;}
 output[0]=LRW_VERSION;output[1]=(uint8_t)(64|q.op);
 for(unsigned i=0;i<4;i++)lrw_word(output+2+5*i,s->boot[i]);
 lrw_word(output+22,q.id);lrw_word(output+27,(uint32_t)code);
#ifdef LRW_SNAPSHOT
 *written=37+5*count;
 return io->commit_words(io->ctx,source,route,output,words,count)==1?LR_OK:LRW_DELIVERY;
#else
 for(unsigned i=0;i<count;i++)lrw_word(output+32+5*i,words[i]);
 unsigned size=32+5*count;lrw_word(output+size,lrw_crc(output,size));size+=5;
 *written=size;
 return io->commit(io->ctx,source,route,output,size)==1?LR_OK:LRW_DELIVERY;
#endif
}
