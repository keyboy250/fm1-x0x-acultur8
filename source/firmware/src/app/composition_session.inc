/* Private synchronous main-thread session. No transport/boot authorization. */
enum {RSS_PREVIEW,RSS_APPLY,RSS_STATUS};
enum {RSS_EMPTY,RSS_READY,RSS_REFUSED,RSS_APPLIED};
typedef struct {uint32_t op,token,sequence;} review_session_request;
typedef struct {uint32_t token,sequence,state;int32_t planning;uint32_t changes,diagnostics;} review_session_status;
static struct {cs_recipe recipe;cx_witness witness;cs_report report;review_session_status status;} review_session X0X_POOL;
#define SS review_session
#define RS review_stage
static void review_session_reset(void){SS.status.state=RSS_EMPTY;}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static int review_session_error_disjoint(const void *out,unsigned bytes){return !ud_overlap(out,bytes,&SS,sizeof SS);}
#ifdef X0X_COMPOSITION_APPLY_ERRORS
static int review_client_output_disjoint(const void *out,unsigned bytes){return review_session_error_disjoint(out,bytes)&&!ud_overlap(out,bytes,&review_stage,sizeof review_stage)&&!ud_overlap(out,bytes,&review_ui,sizeof review_ui);}
#endif
/* Failure metadata is correlated with this still-current draft, not cached authority. */
static int ss_error_current(const review_session_request *r,const performance_route_guard *g){return review_stage_route(g)&&RS.active&&RS.source==g->source&&RS.route==g->route&&RS.token==r->token&&RS.sequence==r->sequence&&review_stage_epoch()&&review_stage_project()&&!review_ui.pending&&!ui.btn&&!ui.keys&&!ui.rec&&ui.held_step<0&&ui.hold_step<0&&ui.brk_held<0;}
#endif
static POLY_COLD int ss_output(const void *out,unsigned bytes,const review_session_request *r,const performance_route_guard *g,const cx_witness *expected){
 return out&&cx_output(&SS.recipe,out,bytes)&&!ud_overlap(out,bytes,&SS,sizeof SS)&&!ud_overlap(out,bytes,&RS,sizeof RS)&&!ud_overlap(out,bytes,r,sizeof *r)&&!ud_overlap(out,bytes,g,sizeof *g)&&(!expected||!ud_overlap(out,bytes,expected,sizeof *expected));
}
static POLY_COLD int ss_key(const review_session_request *r,const performance_route_guard *g){
 if(!r||r->op>RSS_STATUS||!g||!g->current||g->source>=3)return VR_INVALID;
 if(!review_stage_route(g)){if(RS.active&&RS.source==g->source&&RS.route==g->route)review_stage_reset();return SG_APPLY_STALE;}
 if(!RS.active)return VR_MISSING;
 if(RS.source!=g->source)return VR_PROTECTED;
 if(RS.route!=g->route){review_stage_reset();return SG_APPLY_STALE;}
 if(r->token!=RS.token||r->sequence!=RS.sequence)return SG_APPLY_STALE;
 if(!review_stage_epoch()||!review_stage_project()){review_stage_reset();return SG_APPLY_STALE;}
 if(review_ui.pending||ui.btn||ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0||ui.brk_held>=0){review_stage_reset();return VR_BUSY;}
 return VR_OK;
}
/* Bounded final guard: main-owned project fingerprinting remains outside IRQ.
 * The native planner independently revalidates its full witness before this. */
static int ss_current(void *opaque,uint32_t source,uint32_t route){
 const performance_route_guard *g=opaque;
 return SS.status.state==RSS_READY&&RS.active&&source==RS.source&&route==RS.route&&SS.status.token==RS.token&&SS.status.sequence==RS.sequence&&review_stage_epoch()&&!review_ui.pending&&!ui.btn&&!ui.keys&&!ui.rec&&ui.held_step<0&&ui.hold_step<0&&ui.brk_held<0&&g->current(g->ctx,source,route)==1;
}
/* Invoke the route provider before observing state it may retire/change. */
static POLY_COLD int ss_post(const performance_route_guard *g){
 if(!review_stage_route(g)||!RS.active||RS.source!=g->source||RS.route!=g->route||SS.status.token!=RS.token||SS.status.sequence!=RS.sequence||review_ui.pending||ui.btn||ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0||ui.brk_held>=0||!review_stage_epoch()||!review_stage_project()){review_stage_reset();return SG_APPLY_STALE;}return VR_OK;
}
/* PREVIEW returns coherent diagnostics even for a refused proposal: inspect
 * status.state/planning. STATUS is cached metadata, not revalidation/authority.
 * APPLY requires the full exact Preview witness. An exact retry of APPLIED
 * returns its cached receipt, never a second publication. Accepted WRITE,
 * cancel, local input/reset and a fresh Preview retire that receipt. */
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static POLY_COLD int ss_run(const review_session_request *request,const performance_route_guard *guard,const cx_witness *expected,cs_report *report,cx_witness *witness,review_session_status *status,cx_error_info *error){
#else
POLY_COLD int ui_composition_session(const review_session_request *request,const performance_route_guard *guard,const cx_witness *expected,cs_report *report,cx_witness *witness,review_session_status *status){
#endif
 if(!request||!guard||((request->op==RSS_APPLY)!=!!expected)||!ss_output(report,sizeof *report,request,guard,expected)||!ss_output(witness,sizeof *witness,request,guard,expected)||!ss_output(status,sizeof *status,request,guard,expected)||ud_overlap(report,sizeof *report,witness,sizeof *witness)||ud_overlap(report,sizeof *report,status,sizeof *status)||ud_overlap(witness,sizeof *witness,status,sizeof *status))return VR_INVALID;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error&&(!ss_output(error,sizeof *error,request,guard,expected)||ud_overlap(error,sizeof *error,report,sizeof *report)||ud_overlap(error,sizeof *error,witness,sizeof *witness)||ud_overlap(error,sizeof *error,status,sizeof *status)))return VR_INVALID;
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 cx_error_info failure={CX_ERROR_VERSION,VR_OK,0,0};
#else
 cx_error_info failure={0};
#endif
#endif
 review_session_request r=*request;performance_route_guard g=*guard;int rc=ss_key(&r,&g);if(rc!=VR_OK)return rc;
 if(r.op==RSS_PREVIEW){
  review_session_reset();review_stage_request build={RST_BUILD,0,r.token,r.sequence};review_stage_status staged;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
  rc=error?ui_composition_stage_build_readback(&build,&g,&SS.recipe,&staged,&failure):ui_composition_stage(&build,&g,&SS.recipe,&staged);if(rc!=VR_OK)goto capture_failure;
  cd_page diagnostic;rc=error?ui_composition_diagnostic_readback(&SS.recipe,0,0,0,0,&diagnostic,&failure):ui_composition_diagnostic_page(&SS.recipe,0,0,0,0,&diagnostic);if(rc!=VR_OK)goto capture_failure;
#else
  rc=ui_composition_stage(&build,&g,&SS.recipe,&staged);if(rc!=VR_OK)return rc;
  cd_page diagnostic;rc=ui_composition_diagnostic_page(&SS.recipe,0,0,0,0,&diagnostic);if(rc!=VR_OK)return rc;
#endif
  SS.report=diagnostic.summary;SS.witness=diagnostic.witness;
  SS.status=(review_session_status){r.token,r.sequence,RSS_REFUSED,diagnostic.planning_status,0,diagnostic.total};
  if(diagnostic.planning_status==VR_OK){
   cr_page page;cs_report actual;cx_witness check;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
   rc=error?ui_composition_result_readback(&SS.recipe,&SS.witness,&actual,&check,0,0,0,&page,&failure):ui_composition_result_page(&SS.recipe,&SS.witness,&actual,&check,0,0,0,&page);if(rc!=VR_OK){review_session_reset();goto capture_failure;}
#else
   rc=ui_composition_result_page(&SS.recipe,&SS.witness,&actual,&check,0,0,0,&page);if(rc!=VR_OK){review_session_reset();return rc;}
#endif
   SS.report=actual;SS.witness=check;SS.status.changes=page.total;SS.status.state=RSS_READY;
  }
  rc=ss_post(&g);if(rc!=VR_OK)return rc;
 }else{
  if(SS.status.state==RSS_EMPTY||SS.status.token!=r.token||SS.status.sequence!=r.sequence)return VR_MISSING;
  if(r.op==RSS_APPLY){
   if(memcmp(expected,&SS.witness,sizeof *expected))return SG_APPLY_STALE;
   if(SS.status.state==RSS_REFUSED)return SS.status.planning;
   if(SS.status.state!=RSS_APPLIED){
    performance_route_guard routed={&g,ss_current,g.source,g.route};cs_report actual;cx_witness accepted;
    #ifdef X0X_COMPOSITION_APPLY_ERRORS
    rc=error?ui_composition_apply_routed_readback(&SS.recipe,&SS.witness,&actual,&accepted,&routed,&failure):ui_composition_apply_routed(&SS.recipe,&SS.witness,&actual,&accepted,&routed);if(rc!=VR_OK){review_session_reset();goto capture_failure;}
#else
    rc=ui_composition_apply_routed(&SS.recipe,&SS.witness,&actual,&accepted,&routed);if(rc!=VR_OK){review_session_reset();return rc;} 
#endif
    SS.report=actual;SS.witness=accepted;SS.status.state=RSS_APPLIED;
    /* Retire obsolete panel review feedback without retiring this receipt. */
    if(review_ui.ready&&RS.project!=variant_current_revision())review_feedback_clear("PROJECT CHANGED: PREVIEW");
    /* Only this accepted transaction advances the replay receipt baseline. */
    RS.project=variant_current_revision();RS.input=review_revision();RS.fingerprint=project_fingerprint();RS.locks=scoped_lock_revision;
   }
  }
 }
 *report=SS.report;*witness=SS.witness;*status=SS.status;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error)*error=failure;return VR_OK;
 capture_failure:
 if(error&&failure.version==CX_ERROR_VERSION){if(!ss_error_current(&r,&g)){review_stage_reset();return SG_APPLY_STALE;}failure.status=rc;*error=failure;}return rc;
#else
 return VR_OK;
#endif
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
POLY_COLD int ui_composition_session(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,cs_report *report,cx_witness *witness,review_session_status *status){return ss_run(r,g,expected,report,witness,status,0);}
/* Preview-only extension: other operations retain their original API and receipts. */
POLY_COLD int ui_composition_session_preview_readback(const review_session_request *r,const performance_route_guard *g,cs_report *report,cx_witness *witness,review_session_status *status,cx_error_info *error){if(!r||r->op!=RSS_PREVIEW||!error)return VR_INVALID;return ss_run(r,g,0,report,witness,status,error);}
#endif
static POLY_COLD int ss_read_key(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected){
 if(!expected||!r||r->op!=RSS_STATUS)return VR_INVALID;int rc=ss_key(r,g);if(rc!=VR_OK)return rc;
 if(SS.status.state==RSS_EMPTY)return VR_MISSING;
 if(SS.status.token!=r->token||SS.status.sequence!=r->sequence)return SG_APPLY_STALE;
 if(SS.status.state==RSS_APPLIED)return SG_APPLY_STALE;
 return memcmp(expected,&SS.witness,sizeof *expected)?SG_APPLY_STALE:VR_OK;
}
static int ss_read_error(int rc){if(rc==SG_APPLY_STALE||rc==VR_BUSY)review_session_reset();return rc;}
/* Bounded six-row pages stage output until source/context postvalidation. */
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static POLY_COLD int ss_changes(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,cr_change *rows,cr_page *page,cx_error_info *error){
#else
POLY_COLD int ui_composition_session_changes(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,cr_change *rows,cr_page *page){
#endif
 if(!r||!g||!ss_output(rows,6*sizeof *rows,r,g,expected)||!ss_output(page,sizeof *page,r,g,expected)||ud_overlap(rows,6*sizeof *rows,page,sizeof *page))return VR_INVALID;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error&&(!ss_output(error,sizeof *error,r,g,expected)||ud_overlap(error,sizeof *error,rows,6*sizeof *rows)||ud_overlap(error,sizeof *error,page,sizeof *page)))return VR_INVALID;
 cx_error_info failure={0};
#endif
 int rc=ss_read_key(r,g,expected);if(rc!=VR_OK)return rc;if(SS.status.state!=RSS_READY)return VR_UNSUPPORTED;
 cr_change staged[6];cr_page result;cs_report report;cx_witness witness;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 rc=error?ui_composition_result_readback(&SS.recipe,&SS.witness,&report,&witness,index,staged,6,&result,&failure):ui_composition_result_page(&SS.recipe,&SS.witness,&report,&witness,index,staged,6,&result);if(rc!=VR_OK){ss_read_error(rc);if(error&&failure.version==CX_ERROR_VERSION){if(!ss_error_current(r,g)){review_stage_reset();return SG_APPLY_STALE;}*error=failure;}return rc;}
#else
 rc=ui_composition_result_page(&SS.recipe,&SS.witness,&report,&witness,index,staged,6,&result);if(rc!=VR_OK)return ss_read_error(rc);
#endif
 rc=ss_post(g);if(rc!=VR_OK)return rc;if(result.returned)memcpy(rows,staged,result.returned*sizeof *rows);*page=result;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error)*error=failure;
#endif
 return VR_OK;
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static POLY_COLD int ss_reasons(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,pd_event *rows,cd_page *page,cx_error_info *error){
#else
POLY_COLD int ui_composition_session_reasons(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,pd_event *rows,cd_page *page){
#endif
 if(!r||!g||!ss_output(rows,6*sizeof *rows,r,g,expected)||!ss_output(page,sizeof *page,r,g,expected)||ud_overlap(rows,6*sizeof *rows,page,sizeof *page))return VR_INVALID;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error&&(!ss_output(error,sizeof *error,r,g,expected)||ud_overlap(error,sizeof *error,rows,6*sizeof *rows)||ud_overlap(error,sizeof *error,page,sizeof *page)))return VR_INVALID;
 cx_error_info failure={0};
#endif
 int rc=ss_read_key(r,g,expected);if(rc!=VR_OK)return rc;
 pd_event staged[6];cd_page result;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 rc=error?ui_composition_diagnostic_readback(&SS.recipe,&SS.witness,index,staged,6,&result,&failure):ui_composition_diagnostic_page(&SS.recipe,&SS.witness,index,staged,6,&result);if(rc!=VR_OK){ss_read_error(rc);if(error&&failure.version==CX_ERROR_VERSION){if(!ss_error_current(r,g)){review_stage_reset();return SG_APPLY_STALE;}*error=failure;}return rc;}
#else
 rc=ui_composition_diagnostic_page(&SS.recipe,&SS.witness,index,staged,6,&result);if(rc!=VR_OK)return ss_read_error(rc);
#endif
 rc=ss_post(g);if(rc!=VR_OK)return rc;if(result.returned)memcpy(rows,staged,result.returned*sizeof *rows);*page=result;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 if(error)*error=failure;
#endif
 return VR_OK;
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
POLY_COLD int ui_composition_session_changes(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,cr_change *rows,cr_page *page){return ss_changes(r,g,expected,index,rows,page,0);}
POLY_COLD int ui_composition_session_changes_readback(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,cr_change *rows,cr_page *page,cx_error_info *error){if(!error)return VR_INVALID;return ss_changes(r,g,expected,index,rows,page,error);}
#endif

#ifdef X0X_COMPOSITION_ERROR_CLIENTS
POLY_COLD int ui_composition_session_reasons(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,pd_event *rows,cd_page *page){return ss_reasons(r,g,expected,index,rows,page,0);}
POLY_COLD int ui_composition_session_reasons_readback(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,uint32_t index,pd_event *rows,cd_page *page,cx_error_info *error){if(!error)return VR_INVALID;return ss_reasons(r,g,expected,index,rows,page,error);}
#endif

#undef SS
#undef RS

#ifdef X0X_COMPOSITION_APPLY_ERRORS
POLY_COLD int ui_composition_session_apply_readback(const review_session_request *r,const performance_route_guard *g,const cx_witness *expected,cs_report *report,cx_witness *accepted,review_session_status *status,cx_error_info *error){if(!r||r->op!=RSS_APPLY||!expected||!error)return VR_INVALID;return ss_run(r,g,expected,report,accepted,status,error);}
#endif
