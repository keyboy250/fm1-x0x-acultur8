/* Private main-thread staging. No MIDI address, boot identity or Apply token.
 * guard is supplied by a trusted route adapter, never decoded from wire data. */
#include "performance_admission.h"
#include "master_control.h"
enum {RST_BEGIN,RST_WRITE,RST_CANCEL,RST_BUILD,RST_READ};
typedef struct {uint32_t op,request,token,sequence,slot,word;} review_stage_request;
typedef struct {uint32_t token,sequence,mask,request,word;} review_stage_status;
static struct {
 uint32_t token,request,sequence,last_word,project,input,source,route,fingerprint,locks,master_last,master_origin;
 uint8_t config[RU_CONFIG];review_context origin;
 uint8_t active,mask,last_slot,master_seen;
} review_stage X0X_POOL;
#define RS review_stage
#ifdef X0X_COMPOSITION_SESSION
static void review_session_reset(void);
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static int review_session_error_disjoint(const void *out,unsigned bytes);
#endif
#endif
static void review_stage_reset(void){RS.active=RS.mask=0;
#ifdef X0X_COMPOSITION_SESSION
 review_session_reset();
#endif
}
/* Trusted main-producer filtered Q12 sample. Keep the draft origin frozen
 * while recording the latest sample for a later independent BEGIN. */
void ui_composition_stage_master_sample(uint32_t value){
 if(value>4096u)return;
 if(RS.active&&RS.master_seen&&(value+MC_MOVEMENT<=RS.master_origin||value>=RS.master_origin+MC_MOVEMENT))review_stage_reset();
 RS.master_last=value;if(!RS.master_seen){RS.master_origin=value;RS.master_seen=1;}
}
void ui_composition_stage_source_reset(unsigned source){if(RS.active&&RS.source==source)review_stage_reset();}
static int review_stage_route(const performance_route_guard *g){return g->current(g->ctx,g->source,g->route)==1;}
static uint8_t *review_stage_slot(unsigned slot){return slot?RS.config+(slot-1)*4:(uint8_t *)&RS.origin;}
static POLY_COLD int review_stage_epoch(void){return RS.project==variant_current_revision()&&RS.input==review_revision();}
static POLY_COLD int review_stage_project(void){return RS.fingerprint==project_fingerprint()&&RS.locks==scoped_lock_revision;}
/* Caller owns output buffers. Error status leaves status_out unchanged;
 * failed recipe construction may retain the builder's partial recipe output.
 * token/sequence are staging correlation ONLY, scoped to this boot instance. */
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static int st_error_current(const review_stage_request *r,const performance_route_guard *g){return review_stage_route(g)&&RS.active&&RS.source==g->source&&RS.route==g->route&&RS.token==r->token&&RS.sequence==r->sequence&&review_stage_epoch()&&review_stage_project();}
static POLY_COLD int st_run(const review_stage_request *request,const performance_route_guard *guard,cs_recipe *recipe,review_stage_status *status_out,cx_error_info *error){
#else
POLY_COLD int ui_composition_stage(const review_stage_request *request,const performance_route_guard *guard,cs_recipe *recipe,review_stage_status *status_out){
#endif
 if(!request||!guard||!guard->current||guard->source>=3||!status_out||ud_overlap(status_out,sizeof *status_out,request,sizeof *request)||ud_overlap(status_out,sizeof *status_out,&RS,sizeof RS)||ud_overlap(status_out,sizeof *status_out,guard,sizeof *guard))return VR_INVALID;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error&&(!cx_output(recipe,error,sizeof *error)||!cx_output(recipe,status_out,sizeof *status_out)||!review_session_error_disjoint(error,sizeof *error)||ud_overlap(error,sizeof *error,&RS,sizeof RS)||ud_overlap(error,sizeof *error,request,sizeof *request)||ud_overlap(error,sizeof *error,guard,sizeof *guard)||ud_overlap(error,sizeof *error,status_out,sizeof *status_out)))return VR_INVALID;
#endif
 review_stage_request r=*request;
 if(r.op>RST_READ||r.slot>7||(r.op!=RST_BEGIN&&r.request)||(r.op!=RST_WRITE&&r.word)||(r.op!=RST_WRITE&&r.op!=RST_BUILD&&r.sequence)||(r.op!=RST_WRITE&&r.op!=RST_READ&&r.slot)||(r.op==RST_BEGIN&&(!r.request||r.token)))return VR_INVALID;
 uint32_t word=0;
 if(!review_stage_route(guard)){if(RS.active&&RS.source==guard->source&&RS.route==guard->route)review_stage_reset();return SG_APPLY_STALE;}
 if(RS.active&&(!review_stage_epoch()||(RS.source==guard->source&&RS.route!=guard->route)))review_stage_reset();
 if(ui.btn||ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0||ui.brk_held>=0){review_stage_reset();return VR_BUSY;}
 if(r.op==RST_BEGIN){
  if(RS.active){if(RS.source!=guard->source||RS.route!=guard->route||RS.request!=r.request)return VR_BUSY;}
  else{
   if(RS.token==UINT32_MAX||variant_current_revision()==UINT32_MAX||review_revision()==UINT32_MAX)return VR_FULL;
   RS.token++;RS.request=r.request;RS.sequence=1;RS.source=guard->source;RS.route=guard->route;RS.project=variant_current_revision();RS.input=review_revision();RS.fingerprint=project_fingerprint();RS.locks=scoped_lock_revision;RS.master_origin=RS.master_last;RS.active=1;RS.mask=0;
#ifdef X0X_COMPOSITION_SESSION
   review_session_reset();
#endif
  }
 }else{
  if(!RS.active)return VR_MISSING;
  if(RS.source!=guard->source||RS.route!=guard->route)return VR_PROTECTED;
  if(r.token!=RS.token)return SG_APPLY_STALE;
  if(r.op==RST_CANCEL)review_stage_reset();
  else if(r.op==RST_WRITE){
   if(RS.sequence==UINT32_MAX)return VR_FULL;
   if(r.sequence!=RS.sequence){if(!r.sequence||r.sequence!=RS.sequence-1||r.slot!=RS.last_slot||r.word!=RS.last_word)return VR_INVALID;}
   else{
    uint8_t *dst=review_stage_slot(r.slot);
    for(unsigned i=0;i<4;i++)dst[i]=(uint8_t)(r.word>>(8*i));RS.mask|=(uint8_t)(1u<<r.slot);RS.last_slot=(uint8_t)r.slot;RS.last_word=r.word;RS.sequence++;
   }
#ifdef X0X_COMPOSITION_SESSION
   review_session_reset(); /* Every accepted WRITE, including an exact retry. */
#endif
  }else if(r.op==RST_BUILD){
   if(RS.sequence==UINT32_MAX)return VR_FULL;
   if(RS.mask!=255)return VR_MISSING;
   if(r.sequence!=RS.sequence)return SG_APPLY_STALE;
   if(!review_stage_project()){review_stage_reset();return SG_APPLY_STALE;}
   if(!recipe||ud_overlap(recipe,sizeof *recipe,&RS,sizeof RS)||ud_overlap(recipe,sizeof *recipe,request,sizeof *request)||ud_overlap(recipe,sizeof *recipe,status_out,sizeof *status_out)||ud_overlap(recipe,sizeof *recipe,guard,sizeof *guard))return VR_INVALID;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
   unsigned fault=cx_admission_fault();int rc=cx_admission_status(fault);if(rc!=VR_OK){if(error){if(!st_error_current(&r,guard)){review_stage_reset();return SG_APPLY_STALE;}*error=(cx_error_info){CX_ERROR_VERSION,rc,CX_ERROR_ADMISSION,(uint16_t)fault};}return rc;}
#else
   int rc=cx_admit();if(rc!=VR_OK)return rc;
#endif
   rc=review_build(RS.config,&RS.origin,recipe);if(rc!=VR_OK)return rc;
   if(!review_stage_route(guard)||!review_stage_epoch()||!review_stage_project()){review_stage_reset();return SG_APPLY_STALE;}
  }else if(r.op==RST_READ){
   if(!(RS.mask&(1u<<r.slot)))return VR_MISSING;
   const uint8_t *src=review_stage_slot(r.slot);for(unsigned i=0;i<4;i++)word|=(uint32_t)src[i]<<(8*i);
  }
 }
 status_out->token=RS.token;status_out->sequence=RS.sequence;status_out->mask=RS.active?RS.mask:0;status_out->request=RS.request;status_out->word=word;return VR_OK;
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
POLY_COLD int ui_composition_stage(const review_stage_request *r,const performance_route_guard *g,cs_recipe *recipe,review_stage_status *status){return st_run(r,g,recipe,status,0);}
/* BUILD-only error metadata: success constructs a recipe, never a capture witness. */
POLY_COLD int ui_composition_stage_build_readback(const review_stage_request *r,const performance_route_guard *g,cs_recipe *recipe,review_stage_status *status,cx_error_info *error){if(!r||r->op!=RST_BUILD||!error)return VR_INVALID;return st_run(r,g,recipe,status,error);}
#endif
#undef RS
