/* Transient main-thread composition editor. No new saved or MIDI IDs.
 * Action dispatch only queues work: input() updates ui.btn after release
 * callbacks. Native admission is evaluated on the next quiet input boundary. */
enum {RU_STYLE,RU_AMOUNT,RU_PATTERNS,RU_LANES,RU_BLOCKS,RU_SHARED,RU_UNUSED,
 RU_DRUMS,RU_BASS,RU_SOUND,RU_STRIP,RU_GENERATOR,RU_PROGRESSION,RU_NOTES,
 RU_TIMING,RU_VOICE,RU_HYBRID,RU_TEMPO,RU_STATE,RU_TYPES,RU_GAIN,RU_DORMANT,
 RU_SEEDS,RU_SEED0,RU_SEED1,RU_SEED2,RU_SEED3,RU_HARMONY,RU_CONFIG};
static struct {
 cs_recipe recipe;cx_witness witness;
 uint32_t revision,total,diagnostics,index,speech_due;
 uint8_t speech_stage,speech_line;
 uint8_t config[RU_CONFIG],pending,ready,mode,cause,part,pattern,voice,block;
 char line[6][64];
} review_ui X0X_POOL;
#define RU review_ui
static const x0x_param_t *review_desc(unsigned field){
 static const char *const style[]={"VARIATION","REGENERATE"},*const patterns[]={"CURRENT","ALL"},*const lanes[]={"SOUND","PART","ALL"},*const blocks[]={"ALL","CURRENT"};
 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{3514,25},{1604,195},{1438,8},{3346,121},{2265,5},{2790,14},{3091,14},{3274,27},{3702,27},{721,14},{3508,14},{968,14},{477,14},{738,14},{3077,14},{3574,14},{661,14},{3544,14},{3496,14},{3562,14},{3797,14},{1636,14},{525,14},{2755,145},{2762,146},{2769,147},{2776,144},{1676,14}};
#else
x0x_param_t p[]={
 {"STYLE",1,0,style},{"CHANGES",65,8,0},{"PATTERNS",1,0,patterns},{"LANES",2,0,lanes},
 {"BLOCKS",1,0,blocks},{"SHARED",1,0,ONOFF_N},{"UNUSED",1,0,ONOFF_N},
 {"DRUMS",1,1,ONOFF_N},{"BASS",1,1,ONOFF_N},{"SOUND",1,0,ONOFF_N},{"STRIP",1,0,ONOFF_N},
 {"GENERATOR",1,0,ONOFF_N},{"PROGRESSION",1,0,ONOFF_N},{"NOTE RULES",1,0,ONOFF_N},
 {"TIMING",1,0,ONOFF_N},{"VOICE",1,0,ONOFF_N},{"HYBRID/MOD",1,0,ONOFF_N},
 {"TEMPO",1,0,ONOFF_N},{"STATE",1,0,ONOFF_N},{"TYPES",1,0,ONOFF_N},{"GAIN",1,0,ONOFF_N},
 {"DORMANT",1,0,ONOFF_N},{"SAVED SEEDS",1,0,ONOFF_N},
 {"SEED 1",255,18,0},{"SEED 2",255,52,0},{"SEED 3",255,86,0},{"SEED 4",255,120,0},{"HARMONY",1,0,ONOFF_N}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t actions[]={{1620,1},{1804,1},{1604,1},{1820,1},{3190,1},{1465,1},{3862,1},{727,1},{3952,1},{3902,1},{3238,1}};
#else
x0x_param_t actions[]={{"COMPOSE",0,0,0},{"PREVIEW",0,0,0},{"CHANGES",0,0,0},{"REASONS",0,0,0},{"APPLY",0,0,0},{"PREVIOUS",0,0,0},{"NEXT",0,0,0},{"NEXT CAUSE",0,0,0},{"UNDO",0,0,0},{"REDO",0,0,0},{"CLOSE",0,0,0}};
#endif

 return field<RU_CONFIG?&p[field]:field>=32&&field<43?&actions[field-32]:0;
}
#ifdef X0X_COMPOSITION_STAGING
static void review_stage_reset(void);
#endif
static void review_feedback_clear(const char *message){
 RU.ready=0;RU.mode=0;RU.index=RU.cause=0;RU.total=RU.diagnostics=0;
 memset(RU.line,0,sizeof RU.line);put_s(RU.line[0],message);RU.revision++;
}
static void review_clear(const char *message){
#ifdef X0X_COMPOSITION_STAGING
 review_stage_reset();
#endif
 review_feedback_clear(message);
}
static void review_reset(void){
 memset(&RU,0,sizeof RU);for(unsigned i=0;i<RU_CONFIG;i++)RU.config[i]=xp_default(review_desc(i));
 review_clear("PREVIEW REQUIRED");
}
static int review_get(unsigned field){return field<RU_CONFIG?RU.config[field]:0;}
static void review_set(unsigned field,int value){
 const x0x_param_t *d=review_desc(field);if(field>=RU_CONFIG||!d)return;
 if(value<0)value=0;if(value>xp_max(d))value=xp_max(d);
 if(RU.config[field]!=(unsigned)value){RU.config[field]=(uint8_t)value;RU.pending=0;review_clear("SETTINGS CHANGED: PREVIEW");}
}
static void review_pages(void){
 /* Compact immutable references retain every title, control and action. */
 static const struct {const char *title;uint8_t ref[4];} pages[]={
  {"COMPOSE",{RU_STYLE,RU_AMOUNT,RU_PATTERNS,RU_LANES}},
  {"SCOPE",{RU_BLOCKS,RU_SHARED,RU_UNUSED,255}},
  {"CONTENT",{RU_DRUMS,RU_BASS,RU_SEEDS,RU_HARMONY}},
  {"SETTINGS",{RU_SOUND,RU_STRIP,RU_GENERATOR,RU_PROGRESSION}},
  {"DOMAINS",{RU_NOTES,RU_TIMING,RU_VOICE,RU_HYBRID}},
  {"PERMISSIONS",{RU_STATE,RU_TYPES,RU_GAIN,RU_DORMANT}},
  {"TEMPO",{RU_TEMPO,255,255,255}},
  {"SEED BYTES",{RU_SEED0,RU_SEED1,RU_SEED2,RU_SEED3}},
  {"REVIEW",{ACT_REVIEW_PREVIEW,ACT_REVIEW_CHANGES,ACT_REVIEW_REASONS,ACT_REVIEW_APPLY}},
  {"BROWSE",{ACT_REVIEW_PREV,ACT_REVIEW_NEXT,ACT_REVIEW_CAUSE,ACT_REVIEW_CHANGES}},
  {"HISTORY",{ACT_REVIEW_UNDO,ACT_REVIEW_REDO,ACT_REVIEW_CLOSE,255}}};
 for(unsigned i=0;i<sizeof pages/sizeof *pages;i++){
  pref_t ref[4];for(unsigned k=0;k<4;k++){unsigned id=pages[i].ref[k];ref[k]=id==255?NONE:PR(id<128?R_REVIEW:R_ACT,id,0,0);}
  add_page(pages[i].title,ref[0],ref[1],ref[2],ref[3]);
 }
}
static void review_origin(void){RU.part=ui.part;RU.pattern=seq.ppat[ui.part];RU.voice=ui.part<NKIT?ui.sel[ui.part]:0;RU.block=ui.song_sel;}
static int review_origin_changed(void){return RU.part!=ui.part||RU.pattern!=seq.ppat[ui.part]||RU.voice!=(ui.part<NKIT?ui.sel[ui.part]:0)||RU.block!=ui.song_sel;}
static int review_action(int act){
 if(act<ACT_REVIEW||act>ACT_REVIEW_CLOSE)return 0;
 if(act==ACT_REVIEW){if(ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0||ui.brk_held>=0){say("RELEASE KEYS / REC OFF",0);return 1;}review_clear("PREVIEW REQUIRED");review_origin();set_view(V_REVIEW);}
 else if(act==ACT_REVIEW_CLOSE){RU.pending=0;set_view(V_GEN);}
 else if(ui.view==V_REVIEW){ui.overlay=O_NONE;RU.pending=(uint8_t)act;}
 return 1;
}
static uint32_t review_revision(void){return RU.revision;}
static void review_error(int rc){
 review_clear(rc==SG_APPLY_STALE?"STALE: PREVIEW AGAIN":rc==VR_BUSY?"STOP / RELEASE INPUTS":rc==VR_PROTECTED?"PROJECT WRITE PROTECTED":rc==VR_FULL?"PROPOSAL CAPACITY EXCEEDED":rc==VR_UNSUPPORTED?"INCOMPATIBLE SCOPE / CONTEXT":"INVALID PROPOSAL / CONTEXT");
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static void review_capture_error(int rc,const cx_error_info *error){const char *message=error&&error->status==rc?composition_capture_error_text(error):0;if(message)review_clear(message);else review_error(rc);}
static int review_admission(void){unsigned fault=cx_admission_fault();int rc=cx_admission_status(fault);if(rc!=VR_OK){cx_error_info error={CX_ERROR_VERSION,rc,CX_ERROR_ADMISSION,(uint16_t)fault};review_capture_error(rc,&error);}return rc;}
#endif
static void review_select(uint32_t *bits,unsigned n){bits[n>>5]|=1u<<(n&31);}
static uint32_t review_any(const uint32_t *bits,unsigned n){uint32_t any=0;while(n--)any|=*bits++;return any;}
typedef struct {uint8_t part,pattern,voice,block;} review_context;
/* Main-thread builder: explicit inputs; never retargets live panel state. */
static POLY_COLD int review_build(const uint8_t *f,const review_context *origin,cs_recipe *out){
 if(!f||!origin||!out||ud_overlap(out,sizeof *out,f,RU_CONFIG)||ud_overlap(out,sizeof *out,origin,sizeof *origin))return VR_INVALID;
 if(origin->part>=4||origin->pattern>=32||(origin->part<NKIT?origin->voice>=11:origin->voice!=0)||(origin->block>=192&&origin->block!=255))return VR_INVALID;
 for(unsigned i=0;i<RU_CONFIG;i++)if(f[i]>xp_max(review_desc(i)))return VR_INVALID;
 cs_scope scope={0};uint32_t seed=0;for(unsigned i=0;i<4;i++)seed=(seed<<8)|f[RU_SEED0+i];
 scope.patterns=f[RU_PATTERNS]?0xffffffffu:1u<<origin->pattern;
 scope.lanes=f[RU_LANES]==2?0xffffffu:origin->part<NKIT?(f[RU_LANES]==1?0x7ffu:1u<<origin->voice)<<(origin->part*11):1u<<(22+origin->part-PART_303A);
 scope.flags=(f[RU_BLOCKS]?0:CC_ALL_BLOCKS)|(f[RU_UNUSED]?CC_UNUSED:0)|(f[RU_DORMANT]?CC_DORMANT:0);
 if(f[RU_BLOCKS]){if(origin->block>=proj.arr.song.len)return VR_UNSUPPORTED;review_select(scope.blocks,origin->block);}
 scope.rights=f[RU_SHARED]?CS_SHARED:0;
 cp_inputs in={{&proj,&specialised_hierarchy_live,wider_lock_plane},0,0,0,0,0};
 int rc=composition_defaults(&in,&scope,f[RU_STYLE],seed,f[RU_AMOUNT]==65?4096:f[RU_AMOUNT],out);if(rc!=VR_OK)return rc;
 cs_recipe *q=out;cp_recipe *s=&q->content.settings;unsigned block=f[RU_BLOCKS]?origin->block:255;
 q->content_domains=(f[RU_DRUMS]?CS_DRUMS:0)|(f[RU_BASS]?CS_BASS:0);
 static const uint16_t setting_domains[]={CP_ENGINE,CP_STRIP,CP_GENERATOR,CP_PROGRESSION,CP_NOTE,CP_TIMING,CP_VOICE,CP_HYBRID,CP_TEMPO};
 s->domains=0;for(unsigned d=0;d<9;d++)if(f[RU_SOUND+d])s->domains|=setting_domains[d];
 s->engine.version=s->note.version=s->timing.version=s->voice.version=s->hybrid.version=s->tempo.version=1;
 s->engine.seed=s->note.seed=s->timing.seed=s->voice.seed=s->hybrid.seed=s->tempo.seed=seed;
 s->engine.block=s->note.block=s->timing.block=s->voice.block=s->hybrid.block=s->tempo.block=(uint8_t)block;
 s->engine.amount=64;s->note.amount=NP_CONTROLS;s->timing.amount=TP_CONTROLS;s->voice.amount=24;s->hybrid.amount=HM_CONTROLS;
 s->engine.flags=(f[RU_GAIN]?(EP_GAIN|EP_LIMITER):0)|(f[RU_TYPES]?EP_TYPES:0)|(f[RU_STATE]?EP_ACTIVATE:0);
 s->note.flags=NP_RANGE|NP_TRANSPOSE|NP_TIMING|(f[RU_STATE]?NP_STATE:0)|(f[RU_TYPES]?NP_TYPES:0)|(f[RU_HARMONY]?NP_HARMONY:0)|(f[RU_SEEDS]?NP_SEED:0)|(f[RU_DORMANT]?NP_DORMANT:0);
 s->timing.flags=TP_FAMILY|TP_BOUNDARY|TP_HYSTERESIS|TP_OVERRIDE|TP_GLOBAL|(f[RU_DORMANT]?TP_DORMANT:0);
 s->voice.flags=VO_NOTES|(f[RU_STATE]?VO_STATE:0)|(f[RU_TYPES]?VO_TYPES:0)|(f[RU_DORMANT]?VO_DORMANT:0);
 s->hybrid.flags=HM_DEPTH|HM_TIMING|(f[RU_STATE]?HM_STATE:0)|(f[RU_TYPES]?(HM_TYPES|HM_ROUTES|HM_HIDDEN):0)|(f[RU_GAIN]?HM_GAIN:0)|(f[RU_DORMANT]?HM_DORMANT:0);
 s->tempo.flags=TE_TEMPO;s->tempo.amount_x10=10;
 for(unsigned c=0;c<SX_RECORDS;c++)if(c!=353&&cs_owner_allowed(&proj,q,SX_NODE_PATTERN(&sx_nodes[c]),LOCK_NODE_LANES(&sx_nodes[c]))){
  if(c<24)review_select(&s->voice.selected,c);else if(c<179)review_select(s->hybrid.selected,c-24);else if(c<353)review_select(s->note.selected,c-179);else review_select(s->timing.selected,c-354);
 }
 for(unsigned c=0;c<EP_CONTROLS;c++){const mx_node *n=&mx_nodes[ep_record(c)];if(cs_owner_allowed(&proj,q,MX_NODE_PATTERN(n),MX_NODE_LANES(n)))review_select(s->engine.selected,c);}
 s->strip_fields=f[RU_STRIP]?511:0;s->generator_fields=f[RU_GENERATOR]?511:0;s->progression_fields=f[RU_PROGRESSION]?3:0;
 for(unsigned field=0;field<9;field++){
  sp_recipe *sp=&s->strip[field];gs_recipe *gs=&s->generator[field];
  sp->version=gs->version=1;sp->seed=gs->seed=seed;sp->field=gs->field=(uint8_t)field;sp->amount=24;gs->amount=64;sp->block=gs->block=(uint8_t)block;
  sp->flags=(f[RU_GAIN]?(SP_GAIN|SP_LIMITER):0)|(f[RU_STATE]?SP_STATE:0)|(f[RU_DORMANT]?SP_DORMANT:0);
  gs->flags=(f[RU_HARMONY]?GS_HARMONY:0)|(f[RU_STATE]?GS_AUTO:0)|(f[RU_SEEDS]?GS_SEED:0);
  for(unsigned lane=0;lane<24;lane++)if(cs_owner_allowed(&proj,q,65535,1u<<lane))sp->selected|=1u<<lane;
  for(unsigned slot=0;slot<64;slot++)if(cs_owner_allowed(&proj,q,slot/2,1u<<(22+slot%2)))review_select(gs->selected,slot);
 }
 for(unsigned field=0;field<2;field++){
  pg_recipe *pg=&s->progression[field];pg->version=1;pg->seed=seed;pg->amount=192;pg->field=(uint8_t)field;pg->include_empty=f[RU_UNUSED];
  for(unsigned b=0;b<proj.arr.song.len;b++)if(cs_block_allowed(&proj,q,b,field?0xffffffu:0xc00000u))review_select(pg->selected,b);
 }
 /* A requested domain with no owner in scope must not quietly disappear. */
 uint32_t owners[8]={s->voice.selected,review_any(s->hybrid.selected,5),review_any(s->note.selected,6),review_any(s->timing.selected,4),review_any(s->engine.selected,9),s->strip[0].selected,review_any(s->generator[0].selected,2),review_any(s->progression[0].selected,6)|review_any(s->progression[1].selected,6)};
 const unsigned domains[]={CP_VOICE,CP_HYBRID,CP_NOTE,CP_TIMING,CP_ENGINE,CP_STRIP,CP_GENERATOR,CP_PROGRESSION};
 for(unsigned i=0;i<8;i++)if((s->domains&domains[i])&&!owners[i])return VR_UNSUPPORTED;
 if(f[RU_TEMPO]&&!cs_owner_allowed(&proj,q,65535,0xffffffu))return VR_UNSUPPORTED;
 return VR_OK;
}
static POLY_COLD int review_recipe(void){
 review_context origin={RU.part,RU.pattern,RU.voice,RU.block};return review_build(RU.config,&origin,&RU.recipe);
}

static void review_location(const review_label *l){
 char *name=put_s(put_s(put_s(RU.line[1],l->group),": "),l->name);if(l->ordinal)put_i(put_s(name," "),l->ordinal);
 const char *owner=composition_owner_label(l->lanes);char *p=put_s(RU.line[2],owner?owner:l->group);
 if(l->pattern!=65535)p=put_i(put_s(p," P"),l->pattern+1);
 if(l->block!=65535)p=put_i(put_s(p," B"),l->block+1);
 if(l->step!=65535)put_i(put_s(p," S"),l->step+1);
}
static POLY_COLD void review_row(void){
 int rc;review_label label;memset(RU.line,0,sizeof RU.line);RU.revision++;
 unsigned total=RU.mode==2?RU.diagnostics:RU.total;
 if(!total){put_s(RU.line[0],RU.mode==2?"NO DIAGNOSTICS":"NO CHANGES");return;}
 char *p=put_i(put_s(RU.line[0],RU.mode==2?"REASON ":"CHANGE "),RU.index+1);put_i(put_s(p," / "),total);
 if(RU.mode==2){
  pd_event event;cd_page page;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
  cx_error_info error={0};rc=ui_composition_diagnostic_readback(&RU.recipe,&RU.witness,RU.index,&event,1,&page,&error);if(rc!=VR_OK){review_capture_error(rc,&error);return;}
#else
  rc=ui_composition_diagnostic_page(&RU.recipe,&RU.witness,RU.index,&event,1,&page);if(rc!=VR_OK){review_error(rc);return;}
#endif
  if(composition_diagnostic_label(&event,&label)==VR_OK)review_location(&label);else put_s(RU.line[1],"Proposal diagnostic");
  const char *reason;unsigned causes;
  rc=composition_reason_part(&event,RU.cause,&reason,&causes);if(rc!=VR_OK){RU.cause=0;rc=composition_reason_part(&event,0,&reason,&causes);}
  if(rc==VR_OK){put_s(RU.line[3],reason);p=put_i(put_s(RU.line[4],"CAUSE "),RU.cause+1);put_i(put_s(p," / "),causes);}else put_s(RU.line[3],"Unclassified diagnostic");
 }else{
  cr_change change;cr_page page;cs_report report;cx_witness token;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
  cx_error_info error={0};rc=ui_composition_result_readback(&RU.recipe,&RU.witness,&report,&token,RU.index,&change,1,&page,&error);if(rc!=VR_OK){review_capture_error(rc,&error);return;}
#else
  rc=ui_composition_result_page(&RU.recipe,&RU.witness,&report,&token,RU.index,&change,1,&page);if(rc!=VR_OK){review_error(rc);return;}
#endif
  if(composition_change_label(&change,&label)!=VR_OK){review_error(VR_INVALID);return;}review_location(&label);
  char value[48];if(composition_review_value(&label,change.before,value,sizeof value)!=VR_OK){review_error(VR_INVALID);return;}put_s(put_s(RU.line[3],"From: "),value);
  if(composition_review_value(&label,change.after,value,sizeof value)!=VR_OK){review_error(VR_INVALID);return;}put_s(put_s(RU.line[4],"To: "),value);
 }
 put_s(RU.line[5],RU.ready==1?"PREVIEW ONLY - APPLY EXPLICIT":"REFUSED - APPLY DISABLED");
}
static POLY_COLD void review_summary(const cd_page *page){
 const cp_report *s=&page->summary.candidate.settings;memset(RU.line,0,sizeof RU.line);RU.mode=0;
 put_s(RU.line[0],RU.ready==1?"PREVIEW READY":"PROPOSAL REFUSED");
 char *p=put_i(put_s(RU.line[1],"Changes "),RU.total);put_i(put_s(p,"  reasons "),RU.diagnostics);
 p=put_i(put_s(RU.line[2],"Protected "),s->protected_controls+page->summary.candidate.protected_rows);put_i(put_s(p,"  skipped "),s->skipped+page->summary.candidate.skipped_rows);
 p=put_i(put_s(RU.line[3],"Conflicts "),s->conflicts);put_i(put_s(p,"  unavailable "),s->unavailable);
 put_s(RU.line[4],"REVIEW > CHANGES / REASONS");put_s(RU.line[5],RU.ready==1?"APPLY IS EXPLICIT; UNDO RETAINED":"APPLY DISABLED");RU.revision++;
}
static POLY_COLD void review_tick(void){
 if(ui.view!=V_REVIEW){RU.pending=0;return;}
 if(review_origin_changed()){RU.pending=0;review_origin();review_clear("SCOPE CHANGED: PREVIEW");}
 if(RU.ready&&(RU.witness.revision!=variant_current_revision()||RU.witness.locks!=scoped_lock_revision)){RU.pending=0;review_clear("PROJECT CHANGED: PREVIEW");}
 if(!RU.pending||ui.btn||ui.keys)return;unsigned action=RU.pending;RU.pending=0;
 if(ui.held_step>=0||ui.hold_step>=0||ui.brk_held>=0){review_error(VR_BUSY);return;}
 if(action==ACT_REVIEW_UNDO||action==ACT_REVIEW_REDO){
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
 int rc=review_admission();if(rc!=VR_OK)return;
#else
 int rc=cx_admit();if(rc!=VR_OK){review_error(rc);return;}
#endif
 int prior=undo.cur;rc=ui_external_undo(action==ACT_REVIEW_REDO);if(rc!=VR_OK)review_error(rc);else review_clear(prior!=undo.cur?"HISTORY RESTORED: PREVIEW":"NO HISTORY AVAILABLE");return;}
 if(action==ACT_REVIEW_PREVIEW){
  review_clear("PREPARING PREVIEW");review_origin();
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
  int rc=review_admission();if(rc!=VR_OK)return;rc=review_recipe();if(rc!=VR_OK){review_error(rc);return;}
  cd_page diagnostic;cx_error_info error={0};rc=ui_composition_diagnostic_readback(&RU.recipe,0,0,0,0,&diagnostic,&error);if(rc!=VR_OK){review_capture_error(rc,&error);return;}
#else
  int rc=cx_admit();if(rc==VR_OK)rc=review_recipe();if(rc!=VR_OK){review_error(rc);return;}
  cd_page diagnostic;rc=ui_composition_diagnostic_page(&RU.recipe,0,0,0,0,&diagnostic);if(rc!=VR_OK){review_error(rc);return;}
#endif
  RU.witness=diagnostic.witness;RU.diagnostics=diagnostic.total;RU.ready=diagnostic.planning_status==VR_OK?1:2;
  if(RU.ready==1){cr_page page;cs_report report;cx_witness token;
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
   cx_error_info result_error={0};rc=ui_composition_result_readback(&RU.recipe,&RU.witness,&report,&token,0,0,0,&page,&result_error);if(rc!=VR_OK){review_capture_error(rc,&result_error);return;}
#else
   rc=ui_composition_result_page(&RU.recipe,&RU.witness,&report,&token,0,0,0,&page);if(rc!=VR_OK){review_error(rc);return;}
#endif
   RU.total=page.total;}
  review_summary(&diagnostic);return;
 }
 if(!RU.ready){review_clear("PREVIEW REQUIRED");return;}
 if(action==ACT_REVIEW_APPLY){if(RU.ready!=1){put_s(RU.line[5],"REFUSED - APPLY DISABLED");RU.revision++;return;}cs_report report;cx_witness token;
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 cx_error_info error={0};int rc=ui_composition_apply_readback(&RU.recipe,&RU.witness,&report,&token,&error);if(rc!=VR_OK)review_capture_error(rc,&error);
#else
 int rc=ui_composition_apply(&RU.recipe,&RU.witness,&report,&token);if(rc!=VR_OK)review_error(rc);
#endif
 else review_clear("APPLIED - UNDO AVAILABLE");return;}
 if(action==ACT_REVIEW_CHANGES||action==ACT_REVIEW_REASONS){if(action==ACT_REVIEW_CHANGES&&RU.ready!=1)return;RU.mode=action==ACT_REVIEW_REASONS?2:1;RU.index=RU.cause=0;}
 else if(action==ACT_REVIEW_CAUSE){if(RU.mode==2)RU.cause++;}
 else {if(!RU.mode)RU.mode=RU.ready==1?1:2;unsigned total=RU.mode==2?RU.diagnostics:RU.total;if(total){if(action==ACT_REVIEW_NEXT)RU.index=RU.index+1<total?RU.index+1:0;else if(action==ACT_REVIEW_PREV)RU.index=RU.index?RU.index-1:total-1;}RU.cause=0;}
 review_row();
}
static void review_draw(int band){for(unsigned i=0;i<3;i++)cv_text(4,5+21*i,&FONT_XS,RU.line[band*3+i],i?C_GRAY:C_HI);}
static unsigned review_speak(unsigned first){
 unsigned i=first;for(;i<6;i++)if(RU.line[i][0]){
  unsigned n=0;while(RU.line[i][n])n++;
  if(sp_n+n+(sp_n?2u:0u)>ANN_MAX)break;
  if(sp_n)sp_cat(". ");sp_cat(RU.line[i]);
 }return i;
}
#ifndef REVIEW_ANNOUNCE_SEND
#define REVIEW_ANNOUNCE_SEND ann_try_say
#endif
static POLY_COLD int review_announce(int where,uint32_t now){
 if(!ann_on()||ui.view!=V_REVIEW||ui.overlay!=O_NONE||ui.help){RU.speech_stage=0;return 0;}
 uint32_t context=sp_ctx_sig();
 if(where||!sp.started||context!=sp.ctx){
  unsigned immediate=where||!sp.started;sp.started=1;sp.ctx=context;
  sp_readout();put_s(sp.knob,sp_buf);sp.list_sel=ui.list_sel;
  sp.playing=(int8_t)seq.playing;sp.pat=(int8_t)seq.ppat[part_view()?ui.part:PART_909];
  ann.later_set=0;RU.speech_stage=1;RU.speech_line=0;RU.speech_due=now+(immediate?0:200);
 }
 if(!RU.speech_stage)return 0;
 if((int32_t)(now-RU.speech_due)<0)return 1;
 if(RU.speech_stage==1){
  sp_front(0);if(REVIEW_ANNOUNCE_SEND(sp_buf,ANN_NOW))RU.speech_stage=2;return 1;
 }
 sp_n=0;sp_buf[0]=0;unsigned next=review_speak(RU.speech_line);
 if(sp_n&&!REVIEW_ANNOUNCE_SEND(sp_buf,0))return 1;
 RU.speech_line=(uint8_t)next;if(next==6)RU.speech_stage=0;
 return 1;
}
#undef RU
