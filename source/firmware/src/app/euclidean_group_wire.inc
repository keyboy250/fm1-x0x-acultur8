/* SPDX-License-Identifier: GPL-3.0-only */
/* Canonical private payload codec. No MIDI command address is assigned. */
typedef struct {int32_t rc;ac8_euclidean_group_state state;uint32_t context[4];} egw_preview;
typedef union {uint32_t words[158];egw_preview preview;} egw_body;
typedef char egw_preview_layout[(sizeof(egw_preview)==632)?1:-1];
static const uint8_t egw_arity[4]={1,31,35,6};
static const uint16_t egw_reply_capacity[4]={77,827,47,52};
#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
static POLY_COLD int euclidean_group_wire_core(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io,const egw_snapshot_io *snapshot)
#else
POLY_COLD int euclidean_group_wire_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io)
#endif
{
 if(!written)return EW_BUFFER;*written=0;
 if(!input||n<7||input[0]!=EGW_VERSION||input[1]>EW_RESULT)return EW_FRAME;
 unsigned op=input[1],arity=egw_arity[op];if(n!=7+5*arity)return EW_FRAME;
 uint32_t w[35],crc;for(unsigned i=0;i<arity;i++)if(!ew_read(input+2+5*i,w+i))return EW_FRAME;
 if(!ew_read(input+n-5,&crc)||crc!=ew_crc(input,n-5))return EW_FRAME;
 ac8_euclidean_group_request q;ac8_euclidean_group_witness witness;
 if(op==EW_PREVIEW||op==EW_APPLY){uint8_t *bytes=(uint8_t *)&q;for(unsigned i=0;i<104;i++)bytes[i]=(uint8_t)(w[5+i/4]>>(8*(i%4)));if(!euclidean_group_valid(&q))return EW_FRAME;witness.recipe=q;if(op==EW_APPLY)memcpy(&witness,w+31,16);}
 unsigned bound=egw_reply_capacity[op];if(!output)return EW_BUFFER;
#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
 if(!snapshot&&capacity<bound)return EW_BUFFER;
#else
 if(capacity<bound)return EW_BUFFER;
#endif
 if(!guard||!guard->current||!io||!io->reserve||!io->cancel||
#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
 (snapshot?!snapshot->commit_words:!io->commit)||
#else
 !io->commit||
#endif
 guard->current(guard->ctx,guard->source,guard->route)!=1)return EW_ROUTE;
 int reserved=io->reserve(io->ctx,guard->source,guard->route,bound);if(reserved!=1)return reserved<0?EW_ROUTE:EW_WAIT;
 if(guard->current(guard->ctx,guard->source,guard->route)!=1){io->cancel(io->ctx);return EW_ROUTE;}
 uint32_t id=w[op==EW_CAPS?0:4],code=EW_OK,count=0;egw_body body;
 if(!id)code=EW_ID;
 else if(op==EW_CAPS){uint32_t caps[8]={EGW_VERSION,ew.ready,EW_CACHE,EGW_MAX_REQUEST,EGW_MAX_REPLY,egs.highwater,0x1ffffffu,1};memcpy(body.words,caps,sizeof caps);count=8;}
 else if(!ew.ready)code=EW_NO_SESSION;
 else if(memcmp(w,ew.boot,16))code=EW_SESSION;
 else if(op==EW_PREVIEW){int rc=ui_euclidean_group_preview(&q,&body.preview.state,&witness);body.preview.rc=rc;count=1;if(!rc){memcpy(body.preview.context,&witness,16);count=158;}}
 else{ac8_euclidean_group_receipt receipt={0,0};code=op==EW_APPLY?euclidean_group_session_apply(w,id,&q,&witness,&receipt,guard):euclidean_group_session_result(w,w[5],&receipt,guard);
  if(!code){unsigned at=0;if(op==EW_RESULT)body.words[at++]=w[5];body.words[at++]=(uint32_t)receipt.rc;body.words[at++]=receipt.changed;count=at;}
  else if(op==EW_RESULT&&(code==EW_EXPIRED||code==EW_MISSING)){body.words[0]=w[5];count=1;}
 }
 if(code==EW_ROUTE||guard->current(guard->ctx,guard->source,guard->route)!=1){io->cancel(io->ctx);return EW_ROUTE;}
 output[0]=EGW_VERSION;output[1]=(uint8_t)(64|op);for(unsigned i=0;i<4;i++)ew_word(output+2+5*i,ew.boot[i]);ew_word(output+22,id);ew_word(output+27,code);
 #ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
 if(snapshot)return snapshot->commit_words(io->ctx,guard->source,guard->route,output,body.words,count)==1?EW_OK:EW_DELIVERY;
#endif
 for(unsigned i=0;i<count;i++)ew_word(output+32+5*i,body.words[i]);*written=32+5*count;ew_word(output+*written,ew_crc(output,*written));*written+=5;
 return io->commit(io->ctx,guard->source,guard->route,output,*written)==1?EW_OK:EW_DELIVERY;
}

#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
POLY_COLD int euclidean_group_wire_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io){return euclidean_group_wire_core(input,n,output,capacity,written,guard,io,0);}
POLY_COLD int euclidean_group_snapshot_process(const uint8_t *input,uint32_t n,const performance_route_guard *guard,const egw_snapshot_io *io){
 if(!io)return EW_ROUTE;
 uint8_t header[32];uint32_t written;
 return euclidean_group_wire_core(input,n,header,sizeof header,&written,guard,&io->transport,io);
}
#endif
