#if !defined(X0X_SPECIALISED_HIERARCHY) || !defined(X0X_ARP_PROTOTYPE)
#error Voice profiles require the specialised hierarchy and indexed synth owners
#endif
#include "octave_fold.h"
#include "planning_snapshot.inc"
enum {VO_STATE=1,VO_TYPES=2,VO_DORMANT=4,VO_NOTES=8};
typedef struct {uint32_t version,seed,selected;uint8_t amount,flags,block,reserved;} vo_recipe;
typedef struct {uint16_t before,after;uint8_t control,reserved;} vo_change;
typedef struct {uint16_t changed,protected_controls,skipped,conflicts;} vo_report;
typedef char vo_recipe_size[(sizeof(vo_recipe)==16)?1:-1];
static unsigned vo_part(unsigned c){return c/12;}
static unsigned vo_kind(unsigned c){unsigned n=c%12;return n<4?0:n<7?1:2;}
static unsigned vo_field(unsigned c){unsigned n=c%12;return n<4?n:n<7?n-4:n-7;}
static unsigned vo_phase(const project_t *p,unsigned part){return part?(p->variant.schema==6?((unsigned)p->arr.song.rsv[1]<<8)|p->arr.song.rsv[0]:0):p->synth.phase_a;}
static unsigned vo_get(const project_t *p,unsigned c){
 unsigned part=vo_part(c),kind=vo_kind(c),field=vo_field(c),word;
 if(kind==0){word=vo_phase(p,part);return field==0?!!(word&128u):field==1?word&7u:field==2?word?(word>>8)&127u:64:word?(word>>3)&15u:8;}
 if(kind==1){word=p->synth.fold[part];return field==0?(word>>14)&1u:field==1?word?word&127u:48:word?(word>>7)&127u:71;}
 return field?p->synth.arp[part].note[field-1]:p->synth.arp[part].enabled;
}
static int vo_put(project_t *p,unsigned c,unsigned value){
 unsigned part=vo_part(c),kind=vo_kind(c),field=vo_field(c);
 if(kind==0){unsigned word=vo_phase(p,part);if(!word)word=0xc040u;
  if(field==0){if(value>1)return 0;word=(word&~128u)|(value<<7);}else if(field==1){if(value>7)return 0;word=(word&~7u)|value;}else if(field==2){if(value>127)return 0;word=(word&~0x7f00u)|(value<<8);}else{if(value>15)return 0;word=(word&~120u)|(value<<3);}
  if(!part)p->synth.phase_a=(uint16_t)(word==0xc040u?0:word);else{p->variant.schema=6;p->arr.song.rsv[0]=(uint8_t)word;p->arr.song.rsv[1]=(uint8_t)(word>>8);}return 1;
 }
 if(kind==1){unsigned base=part*12+4,on=vo_get(p,base),low=vo_get(p,base+1),high=vo_get(p,base+2);if(field==0)on=value;else if(field==1)low=value;else high=value;
  if(on>1||low>high||high>127)return 0;p->synth.fold[part]=(uint16_t)((!on&&low==48&&high==71)?0:0x8000u|(on<<14)|(high<<7)|low);return 1;}
 if(value>(field?127u:1u))return 0;if(field)p->synth.arp[part].note[field-1]=(uint8_t)value;else p->synth.arp[part].enabled=(uint8_t)value;return 1;
}
static void vo_bounds(unsigned c,unsigned before,unsigned *low,unsigned *high){
 unsigned kind=vo_kind(c),field=vo_field(c),maximum=kind==0?(field==0?1:field==1?7:field==2?127:15):field?127:1,step=kind==0&&field==2?4:kind==2&&field?4:1;
 *low=before>step?before-step:0;*high=before+step<maximum?before+step:maximum;if(!field){*low=0;*high=1;}if(kind==0&&field==1){*low=0;*high=7;}
}
static unsigned vo_choices(unsigned c,unsigned before){unsigned low,high;vo_bounds(c,before,&low,&high);return high-low+1;}
static unsigned vo_choice(unsigned c,unsigned before,uint32_t seed,unsigned attempt){unsigned low,high;vo_bounds(c,before,&low,&high);unsigned count=high-low+1;return low+(sr_rank(seed^0x31b79u,c)%count+attempt)%count;}
static int vo_valid_recipe(const vo_recipe *q){return q&&q->version==1&&q->selected&&!(q->selected&0xff000000u)&&q->amount<=24&&q->flags<=15&&!q->reserved&&(q->block<192||q->block==255);}
static int vo_policy_from(const planning_snapshot *snapshot,const vo_recipe *q,unsigned c){
 unsigned kind=vo_kind(c),field=vo_field(c),required=kind==0?(field==0?VO_STATE|VO_TYPES:field==1?VO_TYPES:0):(field==0?VO_STATE|VO_NOTES:VO_NOTES);
 if((q->flags&required)!=required)return 0;if(!field)return 1;
 return (q->flags&VO_DORMANT)||vo_get(snapshot->project,vo_part(c)*12+(kind==0?0:kind==1?4:7));
}
static int vo_legacy_notes_from(const planning_snapshot *snapshot,unsigned pattern,unsigned part,uint32_t bits[2],unsigned *all){
 bits[0]=bits[1]=0;*all=0;
 for(unsigned context=0;context<=snapshot->project->arr.song.len;context++){
  unsigned block=context?context-1:255;if(block<192&&snapshot->project->arr.song.bar[block].pat[PART_303A+part]!=pattern)continue;
  sg_lock path[6];if(!sl_runtime_path(&snapshot->project->synth.locks,block,pattern,part,path))return 0;
  for(unsigned i=0;i<6;i++){*all|=path[i].fields&(SG_SCOPE|SG_NOTES);bits[0]|=path[i].steps[0];bits[1]|=path[i].steps[1];}
 }return 1;
}
static unsigned vo_modern(unsigned pattern,unsigned lane,unsigned kind,unsigned field){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return ps_modern(&s,pattern,lane,kind,field);}
static int vo_legacy_notes(unsigned pattern,unsigned part,uint32_t bits[2],unsigned *all){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return vo_legacy_notes_from(&s,pattern,part,bits,all);}
/* Same projection order as sequencer bass_source_resolve: generated sources
 * omit stored transpose and then use octave-fold; ordinary notes do not. */
static int vo_project_note(const project_t *p,unsigned part,unsigned pattern,unsigned step,unsigned block,uint8_t *out){
 const arrangement_settings_t *a=&p->variant.arrangement;int generated=p->synth.arp[part].enabled;
 int source=generated?p->synth.arp[part].note[step&3]:p->pat[pattern].bass[part].step[step].note;
 int transpose=generated?0:(int)p->pat[pattern].bass[part].transpose-24;unsigned mode=arrangement_bass_mode(a->flags,(int)part),degree=block<192?a->degree[block]&7u:0;int ok=1;
 if(mode==BASS_FOLLOW_SCALE)ok=harmony_scale_note(a->key,a->mode,source,transpose,a->bass_low[part],a->bass_high[part],out);
 else if((a->flags&ARR_ENABLED)&&mode&&degree){harmony_spec_t spec={a->key,a->mode,(uint8_t)degree,a->parent};ok=harmony_resolve_note(&spec,source,transpose,a->bass_low[part],a->bass_high[part],mode==BASS_FOLLOW_ROOT?HARMONY_ROOT_ONLY:HARMONY_CHORD_TONES,out);}
 else{int n=source+transpose;*out=(uint8_t)(n<0?0:n>127?127:n);}
 if(ok&&generated&&vo_get(p,part*12+4))ok=octave_fold_note(*out,(int)vo_get(p,part*12+5),(int)vo_get(p,part*12+6),1,out)==1;return ok;
}
static unsigned vo_flags(const project_t *p,unsigned part,unsigned pattern,unsigned step){return p->synth.arp[part].enabled?(unsigned)(G_NOTE|((step&3)?0:BS_ACCENT)):p->pat[pattern].bass[part].step[step].flags;}
static int vo_note_guard_from(const planning_snapshot *snapshot,const project_t *candidate,unsigned part){
 if(candidate->synth.fold[part]==snapshot->project->synth.fold[part]&&!memcmp(&candidate->synth.arp[part],&snapshot->project->synth.arp[part],sizeof(arp_project)))return 1;
 unsigned lane=22+part;
 for(unsigned pattern=0;pattern<32;pattern++){
  uint32_t locked_steps[2];unsigned all;if(!vo_legacy_notes_from(snapshot,pattern,part,locked_steps,&all))return -1;
  unsigned rhythm=ps_modern(snapshot,pattern,lane,MH_MODULE,MH_RHYTHM),note=ps_modern(snapshot,pattern,lane,MH_PARAMETER,MH_NOTE),gate=rhythm||ps_modern(snapshot,pattern,lane,MH_PARAMETER,MH_GATE),accent=rhythm||ps_modern(snapshot,pattern,lane,MH_PARAMETER,MH_ACCENT),slide=rhythm||ps_modern(snapshot,pattern,lane,MH_PARAMETER,MH_SLIDE);
  for(unsigned step=0;step<64;step++){
   unsigned before=vo_flags(snapshot->project,part,pattern,step),after=vo_flags(candidate,part,pattern,step),mask=0;
   if(gate||ps_step(snapshot,ML_GATE,pattern,lane,step)>0)mask|=BS_GATE_MASK;
   if(accent||ps_step(snapshot,ML_ACCENT,pattern,lane,step)>0)mask|=BS_ACCENT;
   if(slide||ps_step(snapshot,ML_SLIDE,pattern,lane,step)>0)mask|=BS_SLIDE;
   if((before&mask)!=(after&mask))return 0;
   if(!(note||all||((locked_steps[step>>5]>>(step&31))&1u)||ps_step(snapshot,ML_NOTE,pattern,lane,step)>0))continue;
   for(unsigned context=0;context<=snapshot->project->arr.song.len;context++){
    unsigned block=context?context-1:255;if(block<192&&snapshot->project->arr.song.bar[block].pat[PART_303A+part]!=pattern)continue;
    uint8_t a=0,b=0;int old=vo_project_note(snapshot->project,part,pattern,step,block,&a),now=vo_project_note(candidate,part,pattern,step,block,&b);if(old!=now||(old&&a!=b))return 0;
   }
  }
 }return 1;
}
static int vo_admit(void){if(!variant_valid(&proj.variant))return VR_INVALID;pg_recipe unused={0};return pg_admit(&unused);}
static uint32_t vo_hash(const vo_recipe *q){uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;}
static pg_witness vo_current(const vo_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,vo_hash(q)};}
static int vo_matches(const vo_recipe *q,const pg_witness *w){pg_witness now=vo_current(q);return !memcmp(&now,w,sizeof now);}
static unsigned vo_mask(const vo_recipe *q){return (q->selected&0xfffu?1u:0)|(q->selected&0xfff000u?2u:0);}
static int vo_value_allowed_from(const planning_snapshot *snapshot,const project_t *candidate,unsigned c){
 unsigned kind=vo_kind(c),field=vo_field(c),part=vo_part(c),value=vo_get(candidate,c);
 if(kind==2&&!field&&value){for(unsigned i=0;i<4;i++){unsigned n=candidate->synth.arp[part].note[i];if(candidate->synth.locks.key_scale_lock&&!(harmony_scale_mask(candidate->variant.arrangement.key,candidate->variant.arrangement.mode)&(1u<<(n%12))))return 0;const note_constraint_config *nc=&candidate->synth.constraints;if(nc->enabled&&(n<nc->low||n>nc->high))return 0;}}
 if(kind==2&&field){if(candidate->synth.locks.key_scale_lock&&!(harmony_scale_mask(candidate->variant.arrangement.key,candidate->variant.arrangement.mode)&(1u<<(value%12))))return 0;const note_constraint_config *nc=&candidate->synth.constraints;if(nc->enabled&&(value<nc->low||value>nc->high))return 0;}
 if(kind==1&&candidate->synth.constraints.enabled){const note_constraint_config *nc=&candidate->synth.constraints;if(vo_get(candidate,part*12+5)<nc->low||vo_get(candidate,part*12+6)>nc->high)return 0;}
 return 1;
}
static X0X_CONTROL_SIZE int vo_build_mode(const planning_snapshot *snapshot,const vo_recipe *q,project_t *candidate,vo_change changes[24],vo_report *report,int initialize,pd_trace *trace){
 if(!ps_candidate_outputs(snapshot,candidate,changes,24*sizeof *changes,report,sizeof *report)||!vo_valid_recipe(q))return VR_INVALID;
 planning_snapshot view=*snapshot;snapshot=&view;vo_recipe recipe=*q;q=&recipe;
 if(q->block<192&&q->block>=snapshot->project->arr.song.len)return VR_MISSING;
 if(initialize)*candidate=*snapshot->project;vo_report checked={0};uint32_t remaining=q->selected;
 while(remaining){unsigned best=24;uint32_t best_rank=0;
  for(unsigned c=0;c<24;c++)if(remaining&(1u<<c)){uint32_t rank=sr_rank(q->seed,c);if(best==24||rank<best_rank||(rank==best_rank&&c<best)){best=c;best_rank=rank;}}
  remaining&=~(1u<<best);int locked=ps_lock_path(snapshot,best,q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_VOICE,best,PD_LOCKED,0,65535,q->block);checked.protected_controls++;continue;}if(!vo_policy_from(snapshot,q,best)){pd_emit(trace,PD_VOICE,best,PD_POLICY,0,65535,q->block);checked.skipped++;continue;}if(checked.changed>=q->amount){pd_emit(trace,PD_VOICE,best,PD_BUDGET,q->amount,65535,q->block);continue;}
  unsigned before=vo_get(snapshot->project,best),choices=vo_choices(best,before),accepted=0,rejected=0;uint16_t old_phase=candidate->synth.phase_a,old_fold[2]={candidate->synth.fold[0],candidate->synth.fold[1]},old_schema=candidate->variant.schema;uint8_t old_b[2]={candidate->arr.song.rsv[0],candidate->arr.song.rsv[1]};arp_project old_arp[2]={candidate->synth.arp[0],candidate->synth.arp[1]};
  for(unsigned attempt=0;attempt<choices;attempt++){
   unsigned value=vo_choice(best,before,q->seed,attempt);if(value==before)continue;
   candidate->synth.phase_a=old_phase;candidate->synth.fold[0]=old_fold[0];candidate->synth.fold[1]=old_fold[1];candidate->variant.schema=old_schema;candidate->arr.song.rsv[0]=old_b[0];candidate->arr.song.rsv[1]=old_b[1];candidate->synth.arp[0]=old_arp[0];candidate->synth.arp[1]=old_arp[1];
   if(!vo_put(candidate,best,value)){rejected|=PD_VALUE;continue;}if(!vo_value_allowed_from(snapshot,candidate,best)){rejected|=PD_PITCH_CONTEXT;continue;}
   unsigned blocked=0;for(unsigned other=0;other<24;other++)if(vo_get(snapshot->project,other)!=vo_get(candidate,other)){int protection=ps_lock_path(snapshot,other,255);if(protection<0)return VR_INVALID;if(protection)blocked=1;}
   if(blocked){rejected|=PD_COMPANION_LOCK;continue;}if(vo_note_guard_from(snapshot,candidate,vo_part(best))!=1){rejected|=PD_PROTECTED_NOTE;continue;}
   changes[checked.changed++]=(vo_change){(uint16_t)before,(uint16_t)value,(uint8_t)best,0};pd_emit(trace,PD_VOICE,best,PD_CHANGED,value,65535,q->block);accepted=1;break;
  }
  if(!accepted){candidate->synth.phase_a=old_phase;candidate->synth.fold[0]=old_fold[0];candidate->synth.fold[1]=old_fold[1];candidate->variant.schema=old_schema;candidate->arr.song.rsv[0]=old_b[0];candidate->arr.song.rsv[1]=old_b[1];candidate->synth.arp[0]=old_arp[0];candidate->synth.arp[1]=old_arp[1];pd_emit(trace,PD_VOICE,best,PD_CONFLICT,rejected?rejected:PD_NO_ALTERNATIVE,65535,q->block);checked.conflicts++;}
 }
 if(!synth_project_valid(&candidate->synth)||!variant_valid(&candidate->variant)||!phase_saved_valid(&candidate->variant,&candidate->arr.song))return VR_INVALID;*report=checked;return VR_OK;
}
static int vo_build_from(const planning_snapshot *snapshot,const vo_recipe *q,project_t *candidate,vo_change changes[24],vo_report *out){return vo_build_mode(snapshot,q,candidate,changes,out,1,0);}
static int vo_plan_trace(const planning_snapshot *snapshot,const vo_recipe *q,project_t *candidate,vo_change changes[24],vo_report *out,pd_trace *trace){return vo_build_mode(snapshot,q,candidate,changes,out,0,trace);}
static int vo_plan_into(const planning_snapshot *snapshot,const vo_recipe *q,project_t *candidate,vo_change changes[24],vo_report *out){return vo_build_mode(snapshot,q,candidate,changes,out,0,0);}
static int vo_build(const vo_recipe *q,project_t *candidate,vo_change changes[24],vo_report *report){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return vo_build_from(&s,q,candidate,changes,report);}
POLY_COLD int ui_voice_profile_preview(const vo_recipe *recipe,vo_change *out,unsigned capacity,vo_report *report,pg_witness *witness){
 if(!vo_valid_recipe(recipe)||!report||!witness)return VR_INVALID;int result=vo_admit();if(result!=VR_OK)return result;vo_recipe q=*recipe;unsigned mask=vo_mask(&q),held=0;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+24*sizeof(vo_change));if(!candidate)return VR_BUSY;vo_change *changes=(vo_change *)((uint8_t *)candidate+sizeof(project_t));vo_report checked;
 if(pg_reserved_busy()||!engine_synth_edit_begin(mask,0)){result=VR_BUSY;goto finish;}held=1;if(!engine_voice_profile_match(mask)){result=VR_BUSY;goto finish;}
 result=vo_build(&q,candidate,changes,&checked);if(result!=VR_OK)goto finish;if(checked.changed>capacity||(checked.changed&&!out)){result=VR_FULL;goto finish;}
 if(checked.changed)memcpy(out,changes,checked.changed*sizeof(vo_change));*report=checked;*witness=vo_current(&q);
finish:if(held)engine_synth_edit_end(mask);ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_voice_profile_apply(const vo_recipe *recipe,const pg_witness *witness,vo_report *report){
 if(!vo_valid_recipe(recipe)||!witness||!report)return VR_INVALID;int result=vo_admit();if(result!=VR_OK)return result;vo_recipe q=*recipe;pg_witness expected=*witness;unsigned mask=vo_mask(&q),held=0;vo_report checked;
 if(!vo_matches(&q,&expected))return SG_APPLY_STALE;project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+24*sizeof(vo_change));if(!candidate)return VR_BUSY;vo_change *changes=(vo_change *)((uint8_t *)candidate+sizeof(project_t));
 if(pg_reserved_busy()||!engine_synth_edit_begin(mask,0)){result=VR_BUSY;goto finish;}held=1;if(!engine_voice_profile_match(mask)){result=VR_BUSY;goto finish;}if(!vo_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 result=vo_build(&q,candidate,changes,&checked);if(result!=VR_OK)goto finish;if(!checked.changed){*report=checked;goto finish;}
 unsigned phase=0,fold=0,arp=0;for(unsigned c=0;c<24;c++)if(vo_get(&proj,c)!=vo_get(candidate,c)){unsigned bit=1u<<vo_part(c),kind=vo_kind(c);if(!kind)phase|=bit;else if(kind==1)fold|=bit;else arp|=bit;}
 if(engine_queue_space()<(unsigned)((phase&1)!=0)+(unsigned)((phase&2)!=0)){result=VR_BUSY;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);engine_voice_profile_commit(candidate,phase,fold,arp);UI_GENERATED_MARK();UI_GENERATED_ACTIVITY();*report=checked;
finish:if(held)engine_synth_edit_end(mask);ui_project_stage_finish(0);return result;
}
