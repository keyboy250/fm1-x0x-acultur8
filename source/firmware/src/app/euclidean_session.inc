#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#include "euclidean_session.h"
typedef struct {uint32_t op,n,w[12];} ew_request;
typedef struct {uint32_t op,id,code,n,w[13];} ew_reply;
/* Only APPLY is cached. Boot/op/extent are canonical outside this record.
 * Requested mask/version/length/exact are pure functions of retained fields. */
typedef struct {uint32_t id,recipe,witness[5],effective[2];int32_t rc;uint8_t steps,changed,locked,ties;} ew_entry;
typedef char ew_entry_compact_size[(sizeof(ew_entry)==44)?1:-1];
static struct {uint32_t boot[4],started,ready,highwater,next;ew_entry cache[EW_CACHE];} ew X0X_POOL;
static const uint8_t ew_words[4]={1,7,12,6};
static uint32_t ew_crc(const uint8_t *p,unsigned n){return x0x_crc32_continue(0,p,n);}
static void ew_word(uint8_t *p,uint32_t v){for(unsigned i=0;i<5;i++)p[i]=(uint8_t)((v>>(i*7))&127u);}
static int ew_read(const uint8_t *p,uint32_t *v){*v=0;for(unsigned i=0;i<5;i++){if(p[i]>127||(i==4&&p[i]>15))return 0;*v|=(uint32_t)p[i]<<(i*7);}return 1;}
int euclidean_wire_begin(const uint32_t boot[4],int verified){
 if(ew.started)return -2;ew.started=1;if(!boot||verified!=1||!(boot[0]|boot[1]|boot[2]|boot[3]))return -1;
 memcpy(ew.boot,boot,sizeof ew.boot);ew.ready=1;return 0;
}
static int ew_decode(const uint8_t *p,unsigned n,ew_request *q){
 if(!p||n<7||p[0]!=EW_VERSION||p[1]>EW_RESULT)return EW_FRAME;
 memset(q,0,sizeof *q);q->op=p[1];q->n=ew_words[q->op];if(n!=7+q->n*5)return EW_FRAME;
 for(unsigned i=0;i<q->n;i++)if(!ew_read(p+2+i*5,q->w+i))return EW_FRAME;
 uint32_t crc;if(!ew_read(p+n-5,&crc)||crc!=ew_crc(p,n-5))return EW_FRAME;return EW_OK;
}
static void ew_encode(const ew_reply *r,uint8_t *p,uint32_t *n){
 p[0]=EW_VERSION;p[1]=(uint8_t)(64|r->op);for(unsigned i=0;i<4;i++)ew_word(p+2+i*5,ew.boot[i]);ew_word(p+22,r->id);ew_word(p+27,r->code);
 for(unsigned i=0;i<r->n;i++)ew_word(p+32+i*5,r->w[i]);*n=32+r->n*5;ew_word(p+*n,ew_crc(p,*n));*n+=5;
}
static ew_entry *ew_find(uint32_t id){for(unsigned i=0;i<EW_CACHE;i++)if(ew.cache[i].id==id)return &ew.cache[i];return 0;}
static void ew_state_words(ew_reply *r,int rc,const ac8_euclidean_state *s,const ac8_euclidean_witness *w){
 r->w[0]=(uint32_t)rc;r->n=1;if(rc)return;
 r->w[1]=s->version|((uint32_t)s->result.length<<8)|((uint32_t)s->result.hits<<16)|((uint32_t)s->result.changed<<24);
 r->w[2]=s->result.protected_cells|((uint32_t)s->result.ties<<8)|((uint32_t)s->result.exact<<16);
 r->w[3]=s->requested[0];r->w[4]=s->requested[1];r->w[5]=s->effective[0];r->w[6]=s->effective[1];memcpy(r->w+7,w,sizeof *w);r->n=12;
}
static void ew_restore(const ew_entry *e,ew_reply *r){
 memset(r,0,sizeof *r);r->op=EW_APPLY;r->id=e->id;r->w[0]=(uint32_t)e->rc;r->n=1;if(e->rc)return;
 unsigned hits=0;for(unsigned i=0;i<2;i++)for(uint32_t bits=e->effective[i];bits;bits&=bits-1u)hits++;
 r->w[1]=EW_VERSION|((uint32_t)e->steps<<8)|(hits<<16)|((uint32_t)e->changed<<24);
 r->w[2]=e->locked|((uint32_t)e->ties<<8)|((uint32_t)(!e->locked&&!e->ties)<<16);
 ac8_euclidean_mask(r->w+3,e->steps,(e->recipe>>10)&127u,(e->recipe>>17)&63u);
 memcpy(r->w+5,e->effective,8);memcpy(r->w+7,e->witness,20);r->n=12;
}
static POLY_COLD void ew_store(ew_entry *e,const ew_request *q,const ew_reply *r){
 e->id=q->w[4];e->recipe=q->w[5];e->steps=(uint8_t)q->w[6];memcpy(e->witness,q->w+7,20);e->rc=(int32_t)r->w[0];
 e->changed=(uint8_t)(r->w[1]>>24);e->locked=(uint8_t)r->w[2];e->ties=(uint8_t)(r->w[2]>>8);memcpy(e->effective,r->w+5,8);
}
static int ew_handle(const ew_request *q,ew_reply *r,const performance_route_guard *guard){
 memset(r,0,sizeof *r);r->op=q->op;r->id=q->w[q->op==EW_CAPS?0:4];if(!r->id){r->code=EW_ID;return EW_OK;}
 if(q->op==EW_CAPS){r->w[0]=EW_VERSION;r->w[1]=ew.ready;r->w[2]=EW_CACHE;r->w[3]=EW_MAX_REQUEST;r->w[4]=EW_MAX_REPLY;r->w[5]=ew.highwater;r->w[6]=0x1ffffffu;r->w[7]=0xffffffu;r->n=8;return EW_OK;}
 if(!ew.ready){r->code=EW_NO_SESSION;return EW_OK;}if(memcmp(q->w,ew.boot,sizeof ew.boot)){r->code=EW_SESSION;return EW_OK;}
 if(q->op==EW_RESULT){uint32_t target=q->w[5];ew_entry *e=ew_find(target);if(!target){r->code=EW_ID;return EW_OK;}if(!e){r->code=target<=ew.highwater?EW_EXPIRED:EW_MISSING;r->w[0]=target;r->n=1;return EW_OK;}ew_restore(e,r);r->op=EW_RESULT;r->id=q->w[4];for(unsigned i=r->n;i;i--)r->w[i]=r->w[i-1];r->w[0]=target;r->n++;return EW_OK;}
 if(q->op==EW_APPLY){ew_entry *e=ew_find(r->id);if(e){if(q->w[5]!=e->recipe||q->w[6]!=e->steps||memcmp(q->w+7,e->witness,20))r->code=EW_CONFLICT;else ew_restore(e,r);return EW_OK;}if(r->id<=ew.highwater){r->code=EW_EXPIRED;return EW_OK;}}
 uint32_t packed=q->w[5];if(packed&0x80000000u||q->w[6]<1||q->w[6]>64){r->code=EW_FRAME;return EW_OK;}
 ac8_euclidean_request recipe={EW_VERSION,packed&31u,(packed>>23)&255u,(packed>>5)&31u,q->w[6],(packed>>10)&127u,(packed>>17)&63u,0};
 ac8_euclidean_state state;ac8_euclidean_witness witness;int rc;
 if(q->op==EW_PREVIEW)rc=ui_euclidean_preview(&recipe,&state,&witness);
 else{memcpy(&witness,q->w+7,sizeof witness);rc=ui_euclidean_apply_routed(&recipe,&witness,&state,guard);}
 if(rc==AC8_EUCLIDEAN_ROUTE)return EW_ROUTE;
 ew_state_words(r,rc,&state,&witness);
 if(q->op==EW_APPLY){ew.highwater=r->id;ew_entry *e=&ew.cache[ew.next];ew.next=(ew.next+1u)%EW_CACHE;ew_store(e,q,r);}
 return EW_OK;
}
int euclidean_wire_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io){
 if(!written)return EW_BUFFER;*written=0;if(!output||capacity<EW_MAX_REPLY)return EW_BUFFER;
 ew_request q;int rc=ew_decode(input,n,&q);if(rc)return rc;
 if(!guard||!guard->current||!io||!io->reserve||!io->commit||!io->cancel||guard->current(guard->ctx,guard->source,guard->route)!=1)return EW_ROUTE;
 int reserved=io->reserve(io->ctx,guard->source,guard->route,EW_MAX_REPLY);if(reserved!=1)return reserved<0?EW_ROUTE:EW_WAIT;
 if(guard->current(guard->ctx,guard->source,guard->route)!=1){io->cancel(io->ctx);return EW_ROUTE;}
 ew_reply reply;rc=ew_handle(&q,&reply,guard);if(rc){io->cancel(io->ctx);return rc;}
 ew_encode(&reply,output,written);int sent=io->commit(io->ctx,guard->source,guard->route,output,*written);return sent==1?EW_OK:EW_DELIVERY;
}
