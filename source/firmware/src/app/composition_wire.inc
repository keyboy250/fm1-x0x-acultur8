/* Command51 ABI2 read-only view of the ONE local review. No per-source draft,
 * setter, panel retarget, Apply authority or persistent schema change. */
#include <stddef.h>
#define RU review_ui
typedef char cw_schema_fixed[(CX_STAMP_WORDS==14&&RU_CONFIG==28&&PD_REASONS==12)?1:-1];
enum {CW_OK,CW_INVALID,CW_BUSY,CW_UNSUPPORTED,CW_STALE,CW_EMPTY,CW_REFUSED};
/* Copy only schema-asserted sequences of32-bit fields into numeric words.
 * Canonical wire encoding still serializes each numeric word individually. */
typedef char cw_named_layout[(offsetof(cx_witness,engine.tempo.live)==88&&offsetof(cs_report,candidate.settings.tempo_after.live)==32&&offsetof(cs_report,candidate.settings.tempo_changed)==40&&sizeof(cs_report)==80)?1:-1];
typedef char cw_packed_layout[(sizeof(cr_change)==24&&offsetof(cr_change,record)==12&&offsetof(cr_change,pattern)==14&&offsetof(cr_change,block)==16&&offsetof(cr_change,step)==18&&offsetof(cr_change,kind)==20&&offsetof(cr_change,field)==21&&offsetof(cr_change,value_kind)==22&&sizeof(pd_event)==16&&offsetof(pd_event,domain)==8&&offsetof(pd_event,reason)==10&&offsetof(pd_event,pattern)==12&&offsetof(pd_event,block)==14)?1:-1];
typedef char cw_origin_layout[(offsetof(__typeof__(review_ui),pattern)==offsetof(__typeof__(review_ui),part)+1&&offsetof(__typeof__(review_ui),voice)==offsetof(__typeof__(review_ui),part)+2&&offsetof(__typeof__(review_ui),block)==offsetof(__typeof__(review_ui),part)+3)?1:-1];
static unsigned cw_copy_words(uint32_t *w,unsigned n,const void *base,unsigned count){
 memcpy(w+n,base,count*4);return n+count;
}
#define CW(v) (w[n++]=(uint32_t)(v))
/* Caller supplies48 words. Negative return is a wire status; output on error
 * is unspecified and MUST NOT be sent. Cached metadata is not revalidation. */
POLY_COLD int ui_composition_wire_snapshot(unsigned section,uint32_t index,uint32_t generation,uint32_t *w){
 unsigned n=0,i;int rc;
 if(section>5)return -CW_UNSUPPORTED;
 if(section!=4&&section!=5&&index)return -CW_INVALID;
 if(section&&generation!=RU.revision)return -CW_STALE;
 if(section>1&&!RU.ready)return -CW_EMPTY;
 CW(RU.revision);CW(RU.ready);CW(RU.ready?cx_hash(2166136261u,&RU.witness,sizeof RU.witness):0);
 if(section==0){
  CW(1);CW(15);CW(RU_CONFIG);CW(6);CW(4);CW(6);CW(4096);CW(RU.total);CW(RU.diagnostics);
 }else if(section==1){
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && !defined(X0X_WIRE_PORTABLE_PACK)
  n=cw_copy_words(w,n,&RU.part,1);n=cw_copy_words(w,n,RU.config,RU_CONFIG/4);
#else
  CW(RU.part|((uint32_t)RU.pattern<<8)|((uint32_t)RU.voice<<16)|((uint32_t)RU.block<<24));
  for(i=0;i<RU_CONFIG;i+=4)CW(RU.config[i]|((uint32_t)RU.config[i+1]<<8)|((uint32_t)RU.config[i+2]<<16)|((uint32_t)RU.config[i+3]<<24));
#endif
 }else if(section==2){
  const cx_witness *v=&RU.witness;
  n=cw_copy_words(w,n,v,23);CW(v->engine.tempo.saved);
 }else if(section==4){
  cr_change rows[6];cr_page page;cs_report report;cx_witness witness;
  if(RU.ready!=1)return -CW_REFUSED;
  rc=ui_composition_result_page(&RU.recipe,&RU.witness,&report,&witness,index,rows,6,&page);if(rc!=VR_OK)goto failure;
  CW(index);CW(page.total);CW(page.next);CW(page.returned);CW(page.settings_fields);CW(page.step_fields);
  for(i=0;i<page.returned;i++){
   const cr_change *r=rows+i;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && !defined(X0X_WIRE_PORTABLE_PACK)
   n=cw_copy_words(w,n,r,6);w[n-1]&=0xffffffu;
#else
   CW(r->before);CW(r->after);CW(r->lanes);CW(r->record|((uint32_t)r->pattern<<16));CW(r->block|((uint32_t)r->step<<16));CW(r->kind|((uint32_t)r->field<<8)|((uint32_t)r->value_kind<<16));
#endif
  }
 }else{
  pd_event rows[6];cd_page page;
  rc=ui_composition_diagnostic_page(&RU.recipe,&RU.witness,index,rows,section==5?6:0,&page);if(rc!=VR_OK)goto failure;
  CW(page.planning_status);
  if(section==3){
   const cs_report *s=&page.summary;const cp_report *p=&s->candidate.settings;
   CW(page.total);n=cw_copy_words(w,n,s,9);CW(p->tempo_after.saved);n=cw_copy_words(w,n,(const uint8_t *)s+offsetof(cs_report,candidate.settings.tempo_changed),10);
  }else{CW(index);CW(page.total);CW(page.next);CW(page.returned);}
  for(i=0;i<PD_REASONS;i++)CW(page.count[i]);
  if(section==5)for(i=0;i<page.returned;i++){
   const pd_event *r=rows+i;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && !defined(X0X_WIRE_PORTABLE_PACK)
   n=cw_copy_words(w,n,r,4);
#else
   CW(r->control);CW(r->detail);CW(r->domain|((uint32_t)r->reason<<16));CW(r->pattern|((uint32_t)r->block<<16));
#endif
  }
 }
 return (int)n;
failure:
 return rc==SG_APPLY_STALE?-CW_STALE:rc==VR_BUSY?-CW_BUSY:-CW_INVALID;
}
#undef CW
#undef RU
