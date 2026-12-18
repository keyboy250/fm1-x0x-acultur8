#ifndef X0X_SPECIALISED_HIERARCHY
#error Timing profiles require the complete specialised hierarchy
#endif
#include "timing_profile_cells.h"
enum {TP_FAMILY=1,TP_BOUNDARY=2,TP_HYSTERESIS=4,TP_OVERRIDE=8,TP_GLOBAL=16,TP_DORMANT=32,TP_CONTROLS=97};
typedef struct {uint32_t version,seed,selected[4];uint8_t amount,flags,block,reserved;} tp_recipe;
typedef struct {uint8_t before,after;uint16_t control;} tp_change;
typedef struct {uint16_t changed,protected_controls,skipped,conflicts,decisions,reserved;} tp_report;
typedef struct {pg_witness base;uint32_t clock[2];} tp_witness;
typedef char tp_recipe_size[(sizeof(tp_recipe)==28)?1:-1];
static unsigned tp_get(const project_t *p,unsigned c){return c==96?(unsigned)poly_sync_mode(p->pat,(const uint8_t *)&p->sound):c%4==3?(unsigned)poly_sync_override(p->pat,(const uint8_t *)&p->sound,(int)(c/4)):(unsigned)poly_rate_config(p->pat,(const uint8_t *)&p->sound,(int)(c/4),(int)(c%4));}
static unsigned tp_max(unsigned c){return c==96||c%4==1?1:c%4==2?2:3;}
static int tp_put(project_t *p,unsigned c,unsigned value){
 if(c>=TP_CONTROLS||value>tp_max(c))return 0;
 if(c==96)poly_sync_set(p->pat,(uint8_t *)&p->sound,-1,(int)value);
 else if(c%4==3)poly_sync_set(p->pat,(uint8_t *)&p->sound,(int)(c/4),(int)value);
 else poly_rate_config_set(p->pat,(uint8_t *)&p->sound,(int)(c/4),(int)(c%4),(int)value);
 return poly_valid(p->pat,(const uint8_t *)&p->sound);
}
static int tp_valid_recipe(const tp_recipe *q){return q&&q->version==1&&(q->selected[0]|q->selected[1]|q->selected[2]|q->selected[3])&&!(q->selected[3]&0xfffffffeu)&&q->amount<=TP_CONTROLS&&q->flags<=63&&!q->reserved&&(q->block<192||q->block==255);}
static int tp_admit(void){int rc=vo_admit();if(rc!=VR_OK)return rc;return !(proj.variant.arrangement.flags&POLY_FLAG)||!poly_sync_enabled((const uint8_t *)&proj.sound)?VR_UNSUPPORTED:poly_valid(proj.pat,(const uint8_t *)&proj.sound)?VR_OK:VR_INVALID;}
static unsigned tp_choices(unsigned c){return tp_max(c)+1;}
static unsigned tp_choice(unsigned c,uint32_t seed,unsigned attempt){unsigned count=tp_choices(c);return (sr_rank(seed^0x2d537u,c)%count+attempt)%count;}
static int tp_policy_from(const planning_snapshot *snapshot,const tp_recipe *q,unsigned c){unsigned flag=c==96?TP_GLOBAL:1u<<(c%4);return (q->flags&flag)&&((q->flags&TP_DORMANT)||poly_mode((const uint8_t *)&(*snapshot->project).sound));}
static void tp_restore(project_t *p,const uint8_t bytes[TP_CELLS]){for(unsigned i=0;i<TP_CELLS;i++)((uint8_t *)p)[tp_cells[i].offset]=bytes[i];}
/* This adapter owns the complete write closure; older callers retain the
 * conservative public specialised-path alias guard. */
static int tp_path_from(const planning_snapshot *snapshot,unsigned c,unsigned block){sx_context context={&(*snapshot->project).arr.song.bar[0].pat[0],(*snapshot->project).arr.song.len,sizeof(song_bar_t)};return sx_path(snapshot->hierarchy,354+c,&context,block);}
static X0X_CONTROL_SIZE int tp_build_mode(const planning_snapshot *snapshot,const tp_recipe *q,project_t *candidate,tp_change changes[TP_CONTROLS],tp_report *out,int initialize,pd_trace *trace){
 if(!ps_candidate_outputs(snapshot,candidate,changes,TP_CONTROLS*sizeof *changes,out,sizeof *out)||!tp_valid_recipe(q))return VR_INVALID;planning_snapshot view=*snapshot;snapshot=&view;tp_recipe recipe=*q;q=&recipe;if(q->block<192&&q->block>=(*snapshot->project).arr.song.len)return VR_MISSING;
 if(initialize)*candidate=(*snapshot->project);tp_report report={0};uint32_t remaining[4];memcpy(remaining,q->selected,sizeof remaining);
 for(unsigned round=0;round<TP_CONTROLS;round++){
  unsigned best=TP_CONTROLS;uint32_t rank=0;for(unsigned c=0;c<TP_CONTROLS;c++)if((remaining[c>>5]>>(c&31))&1u){uint32_t r=sr_rank(q->seed,c);if(best==TP_CONTROLS||r<rank){best=c;rank=r;}}
  if(best==TP_CONTROLS)break;remaining[best>>5]&=~(1u<<(best&31));int locked=tp_path_from(snapshot,best,q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_TIMING,best,PD_LOCKED,0,65535,q->block);report.protected_controls++;continue;}if(!tp_policy_from(snapshot,q,best)){pd_emit(trace,PD_TIMING,best,PD_POLICY,0,65535,q->block);report.skipped++;continue;}if(report.decisions>=q->amount){pd_emit(trace,PD_TIMING,best,PD_BUDGET,q->amount,65535,q->block);continue;}
  uint8_t saved[TP_CELLS];for(unsigned i=0;i<TP_CELLS;i++)saved[i]=((const uint8_t *)candidate)[tp_cells[i].offset];unsigned before=tp_get(candidate,best),accepted=0,rejected=0;
  for(unsigned attempt=0;attempt<tp_choices(best);attempt++){
   unsigned value=tp_choice(best,q->seed,attempt);if(value==before)continue;tp_restore(candidate,saved);if(!tp_put(candidate,best,value)){rejected|=PD_VALUE;continue;}
   unsigned blocked=0;for(unsigned c=0;c<TP_CONTROLS;c++)if(tp_get(&(*snapshot->project),c)!=tp_get(candidate,c)){int path=tp_path_from(snapshot,c,255);if(path<0)return VR_INVALID;if(path)blocked=1;}
   if(blocked){rejected|=PD_COMPANION_LOCK;continue;}report.decisions++;pd_emit(trace,PD_TIMING,best,PD_CHANGED,value,65535,q->block);accepted=1;break;
  }
  if(!accepted){tp_restore(candidate,saved);pd_emit(trace,PD_TIMING,best,PD_CONFLICT,rejected?rejected:PD_NO_ALTERNATIVE,65535,q->block);report.conflicts++;}
 }
 if(!poly_valid(candidate->pat,(const uint8_t *)&candidate->sound))return VR_INVALID;
 for(unsigned c=0;c<TP_CONTROLS;c++){unsigned before=tp_get(&(*snapshot->project),c),after=tp_get(candidate,c);if(before!=after)changes[report.changed++]=(tp_change){(uint8_t)before,(uint8_t)after,(uint16_t)c};}
 *out=report;return VR_OK;
}
static int tp_build_from(const planning_snapshot *snapshot,const tp_recipe *q,project_t *candidate,tp_change changes[TP_CONTROLS],tp_report *out){return tp_build_mode(snapshot,q,candidate,changes,out,1,0);}
static int tp_plan_trace(const planning_snapshot *snapshot,const tp_recipe *q,project_t *candidate,tp_change changes[TP_CONTROLS],tp_report *out,pd_trace *trace){return tp_build_mode(snapshot,q,candidate,changes,out,0,trace);}
static int tp_plan_into(const planning_snapshot *snapshot,const tp_recipe *q,project_t *candidate,tp_change changes[TP_CONTROLS],tp_report *out){return tp_build_mode(snapshot,q,candidate,changes,out,0,0);}
static int tp_build(const tp_recipe *q,project_t *candidate,tp_change changes[TP_CONTROLS],tp_report *out){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return tp_build_from(&s,q,candidate,changes,out);}
static uint32_t tp_hash(const tp_recipe *q){uint32_t h=2166136261u;const uint8_t *b=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^b[i])*16777619u;return h;}
static pg_witness tp_current(const tp_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,tp_hash(q)};}
static int tp_matches(const tp_recipe *q,const tp_witness *w){pg_witness now=tp_current(q);return !memcmp(&now,&w->base,sizeof now);}
static int tp_run(const tp_recipe *recipe,tp_change *out,unsigned capacity,tp_report *report,tp_witness *witness,int apply){
 if(!tp_valid_recipe(recipe)||!report||!witness)return VR_INVALID;int result=tp_admit();if(result!=VR_OK)return result;tp_recipe q=*recipe;tp_witness expected;if(apply){expected=*witness;if(!tp_matches(&q,&expected))return SG_APPLY_STALE;}
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+TP_CONTROLS*sizeof(tp_change));if(!candidate)return VR_BUSY;tp_change *changes=(tp_change *)((uint8_t *)candidate+sizeof(project_t));tp_report checked;uint32_t clock[2];
 if(pg_reserved_busy()||!engine_timing_profile_snapshot(clock)){result=VR_BUSY;goto finish;}
 if(apply&&(!tp_matches(&q,&expected)||memcmp(clock,expected.clock,sizeof clock))){result=SG_APPLY_STALE;goto finish;}
 result=tp_build(&q,candidate,changes,&checked);if(result!=VR_OK)goto finish;
 if(!apply){if(checked.changed>capacity||(checked.changed&&!out)){result=VR_FULL;goto finish;}if(checked.changed)memcpy(out,changes,checked.changed*sizeof(tp_change));*report=checked;witness->base=tp_current(&q);memcpy(witness->clock,clock,sizeof clock);goto finish;}
 if(!checked.changed){*report=checked;goto finish;}
 uint32_t fresh[2];if(!engine_timing_profile_snapshot(fresh)||memcmp(fresh,clock,sizeof fresh)||!engine_queue_space()){result=VR_BUSY;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);engine_timing_profile_commit(candidate);UI_GENERATED_MARK();UI_GENERATED_ACTIVITY();*report=checked;
finish:ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_timing_profile_preview(const tp_recipe *q,tp_change *out,unsigned capacity,tp_report *report,tp_witness *witness){return tp_run(q,out,capacity,report,witness,0);}
POLY_COLD int ui_timing_profile_apply(const tp_recipe *q,const tp_witness *witness,tp_report *report){if(!witness)return VR_INVALID;tp_witness copy=*witness;return tp_run(q,0,0,report,&copy,1);}
