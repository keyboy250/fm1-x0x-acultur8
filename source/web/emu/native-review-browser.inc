/* SPDX-License-Identifier: GPL-3.0-only */
/* Private browser/native session ABI1. Full witnesses remain in C. No MIDI
 * address, verified boot identity or production wire authentication is bound. */
enum {WEB_REVIEW_MAGIC=0x57435231u,WEB_REVIEW_WORDS=68};
static uint32_t browser_review_reply[WEB_REVIEW_WORDS],browser_review_schema[32];
static uint32_t browser_review_route_id,browser_review_ready,browser_review_has_witness;
static cx_witness browser_review_witness;
static int browser_review_current(void *ctx,uint32_t source,uint32_t route){
 (void)ctx;return browser_review_ready&&source==2&&route==browser_review_route_id;
}
static void browser_review_summary(const cs_report *r){
 const cp_report *s=&r->candidate.settings;
 browser_review_reply[16]=s->seed;browser_review_reply[17]=s->decisions;browser_review_reply[18]=s->fields;
 browser_review_reply[19]=s->protected_controls;browser_review_reply[20]=s->skipped;browser_review_reply[21]=s->conflicts;browser_review_reply[22]=s->unavailable;
 browser_review_reply[23]=r->candidate.rows;browser_review_reply[24]=r->candidate.steps;browser_review_reply[25]=r->candidate.protected_rows;browser_review_reply[26]=r->candidate.skipped_rows;browser_review_reply[27]=r->local_fields;browser_review_reply[28]=r->shared_fields;
}
__attribute__((used,visibility("default"))) unsigned web_review_version(void){return 0x00010001u;}
__attribute__((used,visibility("default"))) uint32_t web_review_project_fingerprint(void){return project_fingerprint();}
__attribute__((used,visibility("default"))) uint32_t *web_review_schema(void){
 browser_review_schema[0]=1;browser_review_schema[1]=RU_CONFIG;browser_review_schema[2]=7;browser_review_schema[3]=6;
 for(unsigned i=0;i<RU_CONFIG;i++){const x0x_param_t *d=review_desc(i);browser_review_schema[4+i]=(uint32_t)xp_max(d)|((uint32_t)xp_default(d)<<16);}return browser_review_schema;
}
__attribute__((used,visibility("default"))) const char *web_review_label(unsigned index){const x0x_param_t *d=index<RU_CONFIG?review_desc(index):0;return d?xp_name(d):0;}
__attribute__((used,visibility("default"))) int web_review_route(unsigned abi,unsigned route,unsigned ready){
 if(abi!=1)return VR_UNSUPPORTED;if(ready>1||(ready&&!route))return VR_INVALID;
 if(!ready||route!=browser_review_route_id){ui_composition_stage_source_reset(2);browser_review_has_witness=0;}
 browser_review_route_id=route;browser_review_ready=ready;return VR_OK;
}
/* Reply words0..15: magic,ABI,kind,result,route,token,sequence,state/mask,
 * planning,total,returned,next,error-tag/error-status/stage/detail.
 * 16..28 summary;29 stage word;30 BEGIN request;31 bit0 inconsistent native
 * error detail suppressed. Rows start32.
 * kind1 staging,2 session,3 changes(6 words/row),4 reasons(4 words/row). */
__attribute__((used,visibility("default"))) uint32_t *web_review_request(unsigned abi,unsigned kind,unsigned op,unsigned request,unsigned token,unsigned sequence,unsigned slot,unsigned word,unsigned offset,unsigned route){
 memset(browser_review_reply,0,sizeof browser_review_reply);browser_review_reply[0]=WEB_REVIEW_MAGIC;browser_review_reply[1]=1;browser_review_reply[2]=kind;browser_review_reply[4]=browser_review_route_id;
 int rc=VR_INVALID;cx_error_info error={0};performance_route_guard guard={0,browser_review_current,2,route};
 if(abi!=1){rc=VR_UNSUPPORTED;goto done;}
 if(!browser_review_current(0,2,route)){rc=SG_APPLY_STALE;goto done;}
 if(kind==1){
  if(offset)goto done;
  review_stage_request input={op,request,token,sequence,slot,word};review_stage_status status={0};cs_recipe recipe;
  rc=op==RST_BUILD?ui_composition_stage_build_readback(&input,&guard,&recipe,&status,&error):ui_composition_stage(&input,&guard,&recipe,&status);
  if(rc==VR_OK){browser_review_reply[5]=status.token;browser_review_reply[6]=status.sequence;browser_review_reply[7]=status.mask;browser_review_reply[29]=status.word;browser_review_reply[30]=status.request;if(op==RST_BEGIN||op==RST_WRITE||op==RST_CANCEL)browser_review_has_witness=0;}
 }else if(kind>=2&&kind<=4){
  if(request||slot||word||(kind==2&&offset)||op>RSS_STATUS||(kind!=2&&op!=RSS_STATUS))goto done;
  review_session_request input={op,token,sequence};
  if(kind==2){
   cs_report report;cx_witness witness;review_session_status status;
   if(op==RSS_PREVIEW){browser_review_has_witness=0;rc=ui_composition_session_preview_readback(&input,&guard,&report,&witness,&status,&error);}
   else if(op==RSS_APPLY){if(!browser_review_has_witness){rc=VR_MISSING;goto done;}rc=ui_composition_session_apply_readback(&input,&guard,&browser_review_witness,&report,&witness,&status,&error);}
   else rc=ui_composition_session(&input,&guard,0,&report,&witness,&status);
   if(rc==VR_OK){browser_review_reply[5]=status.token;browser_review_reply[6]=status.sequence;browser_review_reply[7]=status.state;browser_review_reply[8]=(uint32_t)status.planning;browser_review_reply[9]=status.changes;browser_review_reply[10]=status.diagnostics;browser_review_summary(&report);if(op!=RSS_STATUS){browser_review_witness=witness;browser_review_has_witness=1;}}
  }else{
   if(!browser_review_has_witness){rc=VR_MISSING;goto done;}
   if(kind==3){
    cr_change rows[6];cr_page page;rc=ui_composition_session_changes_readback(&input,&guard,&browser_review_witness,offset,rows,&page,&error);
    if(rc==VR_OK){browser_review_reply[9]=page.total;browser_review_reply[10]=page.returned;browser_review_reply[11]=page.next;browser_review_summary(&page.summary);if(page.returned)memcpy(browser_review_reply+32,rows,page.returned*sizeof *rows);}
   }else{
    pd_event rows[6];cd_page page;rc=ui_composition_session_reasons_readback(&input,&guard,&browser_review_witness,offset,rows,&page,&error);
    if(rc==VR_OK){browser_review_reply[8]=(uint32_t)page.planning_status;browser_review_reply[9]=page.total;browser_review_reply[10]=page.returned;browser_review_reply[11]=page.next;browser_review_summary(&page.summary);if(page.returned)memcpy(browser_review_reply+32,rows,page.returned*sizeof *rows);}
   }
   if(rc==VR_OK){browser_review_reply[5]=token;browser_review_reply[6]=sequence;}
  }
 }
done:
 browser_review_reply[3]=(uint32_t)rc;
 /* Native error metadata is optional and correlation-scoped. Never invent a
  * cause or relabel missing/stale output as an authenticated failure witness. */
 if(error.version==CX_ERROR_VERSION){
  if(error.status==rc){browser_review_reply[12]=error.version;browser_review_reply[13]=(uint32_t)error.status;browser_review_reply[14]=error.stage;browser_review_reply[15]=error.detail;}
  else browser_review_reply[31]=1;
 }
 return browser_review_reply;
}
