#include "composition_capture.h"
/* Synchronous main-thread review boundary. Borrowed live inputs are stable
 * under the stopped canvas reservation; audio-owned values are read twice.
 * Preview/revalidation never publish. Apply uses an internal finalizer while
 * reservations remain held; revalidation is not an Apply authorization. */
typedef struct {uint32_t version,project,revision,locks,recipe,availability,sample,owners;cx_engine_stamp engine;} cx_witness;
typedef struct {int8_t engine[EP_CONTROLS],strip[24];cx_engine_stamp start;tempo_owner tempo;uint32_t sample,availability;} cx_capture;
#ifdef X0X_COMPOSITION_APPLY
#include "composition_apply.h"
typedef union {cc_work planner;ca_publication publication;} cx_workspace;
#else
typedef union {cc_work planner;} cx_workspace;
#endif
enum {CX_SYNTH_MASK=3,CX_KICK=4,CX_NOTE=8,CX_TIMING=16,CX_TEMPO=32};
#define CX_STAGE_BYTES (sizeof(project_t)+sizeof(cx_workspace)+sizeof(cx_capture)+sizeof(cs_recipe))
typedef char cx_canvas_fit[(CX_STAGE_BYTES<=sizeof cv_px)?1:-1];
static uint32_t cx_hash(uint32_t h,const void *data,unsigned bytes){const uint8_t *p=data;while(bytes--)h=(h^*p++)*16777619u;return h;}
static uint32_t cx_recipe_hash(const cs_recipe *q){return cx_hash(2166136261u,q,sizeof *q);}
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
static POLY_COLD unsigned cx_admission_fault(void){
 if(!wider_lock_ready)return CXA_WIDER;
 if(!HIERARCHY_VALID())return CXA_HIERARCHY;
 if(!synth_project_valid(&proj.synth))return CXA_SYNTH;
 if(!variant_valid(&proj.variant))return CXA_MUSICAL;
 if(!arrangement_song_valid(&proj.arr.song))return CXA_SONG;
 if(project_write_protected())return CXA_PROTECTED;
 if(!undo_ready)return CXA_UNDO;
 if(scoped_lock_revision==UINT32_MAX)return CXA_REVISION;
 if(external_edit)return CXA_EXTERNAL;
 if(ui.rec)return CXA_REC;
 if(ui.btn)return CXA_BUTTONS;
 if(ui.keys)return CXA_KEYS;
 if(ui.overlay==O_ASK)return CXA_CONFIRM;
 if(perf_testing())return CXA_PERFORMANCE;
 if(save_wait)return CXA_SAVE_WAIT;
 if(ui_saves_held())return CXA_SAVE_HOLD;
 if(seq.playing)return CXA_PLAYING;
 if(seq.req_start)return CXA_START;
 if(seq.req_stop)return CXA_STOP;
 if(seq.req_cont)return CXA_CONTINUE;
 if(seq.transport_stage)return CXA_STAGE;
 if(seq.transport_hold)return CXA_HOLD;
 if(engine_queue_read()!=engine_queue_written())return CXA_QUEUE;
 return 0;
}
static int cx_admission_status(unsigned fault){return !fault?VR_OK:fault<CXA_PROTECTED?VR_INVALID:fault==CXA_PROTECTED?VR_PROTECTED:VR_BUSY;}
static int cx_admit(void){return cx_admission_status(cx_admission_fault());}
#else
static int cx_admit(void){
 if(!wider_lock_ready||!HIERARCHY_VALID()||!synth_project_valid(&proj.synth)||!variant_valid(&proj.variant)||!arrangement_song_valid(&proj.arr.song))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||scoped_lock_revision==UINT32_MAX||UI_GENERATED_OWNER_BUSY())return VR_BUSY;
 return VR_OK;
}
#endif
static uint32_t cx_availability(cx_capture *capture,int write){
 uint32_t h=2166136261u;for(unsigned c=0;c<EP_CONTROLS;c++){int8_t v=(int8_t)ep_live(c);if(write)capture->engine[c]=v;h=cx_hash(h,&v,1);}
 for(unsigned lane=0;lane<24;lane++){sound_strip_config_t actual;int8_t v=engine_strip_profile_read(lane,&actual)&&!memcmp(&actual,&proj.variant.strip[lane],sizeof actual)?0:-1;if(write)capture->strip[lane]=v;h=cx_hash(h,&v,1);}
 return h;
}
static cx_witness cx_current(const cs_recipe *q,const cx_capture *c,unsigned owners,const cx_engine_stamp *stamp){
 cx_witness w={0};w.version=1;w.project=project_fingerprint();w.revision=variant_current_revision();w.locks=scoped_lock_revision;w.recipe=cx_recipe_hash(q);w.availability=c->availability;w.sample=c->sample;w.owners=owners;w.engine=*stamp;return w;
}
/* Owner closures derive from actual differences, so an all-locked/no-op
 * recipe does not claim unrelated busy voices or a sample reservation. */
static unsigned cx_changed_owners(const project_t *candidate,const cs_report *r){
 unsigned owners=0;
 for(unsigned part=0;part<2;part++){
  if(vo_phase(&proj,part)!=vo_phase(candidate,part)||proj.synth.fold[part]!=candidate->synth.fold[part]||memcmp(&proj.synth.arp[part],&candidate->synth.arp[part],sizeof(arp_project))||memcmp(&proj.synth.modulation[part],&candidate->synth.modulation[part],sizeof(mod_config)))owners|=1u<<part;
  for(unsigned p=0;p<32;p++)if(memcmp(proj.pat[p].bass[part].step,candidate->pat[p].bass[part].step,sizeof proj.pat[p].bass[part].step))owners|=1u<<part;
 }
 if(memcmp(&proj.kick,&candidate->kick,sizeof proj.kick))owners|=CX_KICK;
 for(unsigned c=0;c<NP_CONTROLS;c++)if(np_get(&proj,c)!=np_get(candidate,c))owners|=CX_NOTE|3u;
 for(unsigned c=0;c<TP_CONTROLS;c++)if(tp_get(&proj,c)!=tp_get(candidate,c)){owners|=CX_TIMING;if(c==96)owners|=3u;else if(c/4>=22)owners|=1u<<(c/4-22);}
 if(memcmp(&proj.variant.arrangement.degree,&candidate->variant.arrangement.degree,sizeof proj.variant.arrangement.degree))owners|=CX_NOTE|3u;
 if(r->candidate.settings.tempo_changed)owners|=CX_TEMPO|3u;
 for(unsigned c=0;c<EP_CONTROLS;c++){EP_METADATA_LOCAL(m,c);if(m->target==T_303&&ep_saved(c)!=*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])))owners|=1u<<m->voice;}
 return owners;
}
/* Keep the successful and refused-plan live checks identical. */
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
static POLY_COLD unsigned cx_live_fault(cx_capture *c,unsigned held,unsigned kick,cx_engine_stamp *end){
 return !engine_composition_stamp(end,held,kick)?1:memcmp(end,&c->start,sizeof *end)?2:cx_availability(c,0)!=c->availability?3:engine_kick_sample_fingerprint()!=c->sample?4:0;
}
static int cx_live_matches(cx_capture *c,unsigned held,unsigned kick,cx_engine_stamp *end){return !cx_live_fault(c,held,kick,end);}
#else
static POLY_COLD int cx_live_matches(cx_capture *c,unsigned held,unsigned kick,cx_engine_stamp *end){
 return engine_composition_stamp(end,held,kick)&&!memcmp(end,&c->start,sizeof *end)&&cx_availability(c,0)==c->availability&&engine_kick_sample_fingerprint()==c->sample;
}
#endif
static int cx_output(const cs_recipe *q,const void *out,unsigned bytes){
 planning_snapshot source={&proj,&specialised_hierarchy_live,wider_lock_plane};return ps_output(&source,out,bytes)&&!ud_overlap(out,bytes,q,sizeof *q)&&!ud_overlap(out,bytes,cv_px,sizeof cv_px)&&!ud_overlap(out,bytes,&undo,sizeof undo)&&!ud_overlap(out,bytes,undo_shadow,sizeof undo_shadow)&&!ud_overlap(out,bytes,wider_lock_shadow,sizeof wider_lock_shadow)&&!ud_overlap(out,bytes,HIER_SHADOW_DATA,HIER_DATA_BYTES);
}
typedef int (*cx_finalizer)(const project_t *,cx_workspace *,const cx_capture *,const cs_report *,const cx_witness *,void *);
typedef struct {pd_trace *trace;int planning_status;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 cx_error_info *error;
#endif
} cx_diagnostic;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
static void cx_error_note(cx_diagnostic *diagnostic,unsigned stage,unsigned detail){if(diagnostic&&diagnostic->error){diagnostic->error->stage=(uint16_t)stage;diagnostic->error->detail=(uint16_t)detail;}}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static void cx_error_set(cx_error_info *error,unsigned stage,unsigned detail){if(error){error->stage=(uint16_t)stage;error->detail=(uint16_t)detail;}}
#define CX_ERROR_NOTE(stage,detail) cx_error_set(error,stage,detail)
#else
#define CX_ERROR_NOTE(stage,detail) cx_error_note(diagnostic,stage,detail)
#endif
#else
#define CX_ERROR_NOTE(stage,detail) ((void)0)
#endif
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
static POLY_COLD int cx_run_error(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,cx_finalizer finalize,void *context,cx_diagnostic *diagnostic,cx_error_info *error){
#else
static POLY_COLD int cx_run_mode(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,cx_finalizer finalize,void *context,cx_diagnostic *diagnostic){
#endif
 if(!recipe||!report||!witness||ud_overlap(recipe,sizeof *recipe,cv_px,sizeof cv_px)||(expected&&ud_overlap(expected,sizeof *expected,cv_px,sizeof cv_px))||!cx_output(recipe,report,sizeof *report)||!cx_output(recipe,witness,sizeof *witness)||ud_overlap(report,sizeof *report,witness,sizeof *witness)||(expected&&(ud_overlap(report,sizeof *report,expected,sizeof *expected)||ud_overlap(witness,sizeof *witness,expected,sizeof *expected))))return VR_INVALID;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 unsigned fault=cx_admission_fault();int rc=cx_admission_status(fault);if(rc!=VR_OK){CX_ERROR_NOTE(CX_ERROR_ADMISSION,fault);return rc;}
#else
 int rc=cx_admit();if(rc!=VR_OK)return rc;
#endif
 uint8_t *stage=ui_project_stage(CX_STAGE_BYTES);if(!stage){CX_ERROR_NOTE(CX_ERROR_STAGE,1);return VR_BUSY;}
 project_t *candidate=(project_t *)stage;cx_workspace *space=(cx_workspace *)(candidate+1);cc_work *work=&space->planner;cx_capture *c=(cx_capture *)(space+1);cs_recipe *q=(cs_recipe *)(c+1);*q=*recipe;
 unsigned held=0,kick=0,admission=0;cx_engine_stamp end;cs_report result;cx_witness initial,final,prior;if(expected)prior=*expected;
 uint32_t project=project_fingerprint(),revision=variant_current_revision(),locks=scoped_lock_revision;
 if(!engine_composition_stamp(&c->start,0,0)){CX_ERROR_NOTE(CX_ERROR_START,1);rc=VR_BUSY;goto finish;}
 c->tempo=c->start.tempo;if(!tempo_owner_valid(&c->tempo)){CX_ERROR_NOTE(CX_ERROR_TEMPO,1);rc=VR_INVALID;goto finish;}
 /* Project/lock fingerprints and all potentially long reads stay outside guards. */
 c->sample=engine_kick_sample_fingerprint();c->availability=cx_availability(c,1);initial=cx_current(q,c,0,&c->start);
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 fault=initial.project!=project?1:initial.revision!=revision?2:initial.locks!=locks?3:0;if(fault){CX_ERROR_NOTE(CX_ERROR_BASELINE,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(initial.project!=project||initial.revision!=revision||initial.locks!=locks){rc=SG_APPLY_STALE;goto finish;}
#endif
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 fault=!engine_composition_stamp(&end,0,0)?1:memcmp(&end,&c->start,sizeof end)?2:cx_availability(c,0)!=c->availability?3:project_fingerprint()!=initial.project?4:scoped_lock_revision!=initial.locks?5:variant_current_revision()!=initial.revision?6:0;if(fault){CX_ERROR_NOTE(CX_ERROR_CAPTURE,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(!engine_composition_stamp(&end,0,0)||memcmp(&end,&c->start,sizeof end)||cx_availability(c,0)!=c->availability||project_fingerprint()!=initial.project||scoped_lock_revision!=initial.locks||variant_current_revision()!=initial.revision){rc=SG_APPLY_STALE;goto finish;}
#endif
 if(expected){cx_witness check=initial;check.owners=prior.owners;if(diagnostic&&prior.version==2)check.version=2;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 fault=(prior.version!=1&&(!diagnostic||prior.version!=2))?1:memcmp(&check,&prior,sizeof check)?2:0;if(fault){CX_ERROR_NOTE(CX_ERROR_EXPECTED,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if((prior.version!=1&&(!diagnostic||prior.version!=2))||memcmp(&check,&prior,sizeof check)){rc=SG_APPLY_STALE;goto finish;}
#endif
 }
 cp_inputs input={{&proj,&specialised_hierarchy_live,wider_lock_plane},c->engine,c->strip,&c->tempo,c->sample,diagnostic?diagnostic->trace:0};
 rc=composition_plan(&input,q,candidate,work,&result);
 if(rc!=VR_OK)goto refused;
 if(diagnostic)diagnostic->planning_status=VR_OK;
 unsigned owners=cx_changed_owners(candidate,&result);held=owners&3u;if(held&&!engine_synth_edit_begin(held,0)){held=0;admission=PD_ADMIT_SYNTH;rc=VR_BUSY;goto refused;}
 if(owners&CX_KICK){if(!engine_kick_preset_reserve()){admission=PD_ADMIT_KICK;rc=VR_BUSY;goto refused;}kick=1;}
 if(held&&!engine_voice_profile_match(held)){admission=PD_ADMIT_VOICE_MATCH;rc=VR_BUSY;goto refused;}
 if(held||kick){uint32_t actual[3];if(!engine_hybrid_mod_snapshot(held,kick,actual)||actual[0]!=(held&1?c->start.word[CX_MOD_A]:0)||actual[1]!=(held&2?c->start.word[CX_MOD_B]:0)||(kick&&actual[2]!=c->sample)){admission=PD_ADMIT_HYBRID;rc=VR_BUSY;goto refused;}}
 if((owners&CX_NOTE)&&!engine_note_domain_ready()){admission=PD_ADMIT_NOTE;rc=VR_BUSY;goto refused;}
 if(owners&CX_TIMING){uint32_t clock[2];if(!engine_timing_profile_snapshot(clock)){admission=PD_ADMIT_TIMING;rc=VR_BUSY;goto refused;}}
 if((owners&CX_TEMPO)&&!engine_composition_tempo_ready(held)){admission=PD_ADMIT_TEMPO;rc=VR_BUSY;goto refused;}
 
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if((fault=cx_live_fault(c,held,kick,&end))){CX_ERROR_NOTE(CX_ERROR_LIVE,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(!cx_live_matches(c,held,kick,&end)){rc=SG_APPLY_STALE;goto finish;}
#endif
 final=cx_current(q,c,owners,&end);initial.owners=owners;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if((fault=memcmp(&initial,&final,sizeof final)?1:(expected&&memcmp(&prior,&final,sizeof final))?2:0)){CX_ERROR_NOTE(CX_ERROR_FINAL,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(memcmp(&initial,&final,sizeof final)||(expected&&memcmp(&prior,&final,sizeof final))){rc=SG_APPLY_STALE;goto finish;}
#endif
 if(finalize){rc=finalize(candidate,space,c,&result,&final,context);if(rc!=VR_OK){
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
#ifdef X0X_COMPOSITION_APPLY_ERRORS
  if(!error||!error->stage)
#endif
  CX_ERROR_NOTE(CX_ERROR_RESULT,1);
#endif
  goto finish;}}
 *report=result;*witness=final;rc=VR_OK;goto finish;
 refused:
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
  if(!diagnostic){CX_ERROR_NOTE(admission?CX_ERROR_OWNER:CX_ERROR_PLAN,admission?admission:1);goto finish;}
#else
  if(!diagnostic)goto finish;
#endif
  diagnostic->planning_status=rc;
  pd_emit(diagnostic->trace,PD_FINAL,admission?PD_FINAL_ADMISSION:65535,rc==VR_BUSY?PD_BUSY:rc==VR_INVALID?PD_INVALID:PD_CONTEXT,admission?admission:(uint32_t)rc,65535,65535);
  /* A refused candidate is never published. Any acquired holds are released
   * at finish. Explanations require the baseline and actual context to match. */
  
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if((fault=cx_live_fault(c,held,kick,&end))){CX_ERROR_NOTE(CX_ERROR_LIVE,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(!cx_live_matches(c,held,kick,&end)){rc=SG_APPLY_STALE;goto finish;}
#endif
  final=cx_current(q,c,0,&end);final.version=2;initial.version=2;
  
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if((fault=memcmp(&initial,&final,sizeof final)?1:(expected&&memcmp(&prior,&final,sizeof final))?2:0)){CX_ERROR_NOTE(CX_ERROR_FINAL,fault);rc=SG_APPLY_STALE;goto finish;}
#else
 if(memcmp(&initial,&final,sizeof final)||(expected&&memcmp(&prior,&final,sizeof final))){rc=SG_APPLY_STALE;goto finish;}
#endif
  memset(&result,0,sizeof result);*report=result;*witness=final;rc=VR_OK;goto finish;
 finish:if(kick)engine_kick_preset_release();if(held)engine_synth_edit_end(held);ui_project_stage_finish(0);return rc;
}
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
/* Compatibility entrypoint: error recording never opts a raw caller into refused-page mode. */
static int cx_run_mode(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,cx_finalizer finalize,void *context,cx_diagnostic *diagnostic){return cx_run_error(recipe,expected,report,witness,finalize,context,diagnostic,diagnostic?diagnostic->error:0);}
#endif
static int cx_run(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness,cx_finalizer finalize,void *context){return cx_run_mode(recipe,expected,report,witness,finalize,context,0);}
POLY_COLD int ui_composition_preview(const cs_recipe *recipe,cs_report *report,cx_witness *witness){return cx_run(recipe,0,report,witness,0,0);}
/* A synchronous read-only check. Apply must reuse the held internal boundary;
 * a successful return here does not authorize a later unguarded publication. */
POLY_COLD int ui_composition_revalidate(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *witness){if(!expected)return VR_INVALID;return cx_run(recipe,expected,report,witness,0,0);}
