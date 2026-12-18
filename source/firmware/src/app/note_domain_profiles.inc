#if !defined(X0X_SPECIALISED_HIERARCHY) || !defined(X0X_NOTE_CONSTRAINTS_PROJECT)
#error Note domain profiles require complete specialised owners
#endif
#include "constraint_fields.h"
enum {NP_STATE=1,NP_TYPES=2,NP_RANGE=4,NP_SEED=8,NP_DORMANT=16,NP_HARMONY=32,NP_TRANSPOSE=64,NP_TIMING=128,NP_CONTROLS=174};
typedef struct {uint32_t version,seed,selected[6];uint8_t amount,flags,block,reserved;} np_recipe;
typedef struct {uint32_t before,after;uint16_t control,reserved;} np_change;
typedef struct {uint16_t changed,protected_controls,skipped,conflicts;} np_report;
typedef char np_recipe_size[(sizeof(np_recipe)==36)?1:-1];
static unsigned np_nc_field(unsigned c){return c==5?6:c;}
static uint32_t np_get(const project_t *p,unsigned c){
 if(c<6){uint32_t value=0;nc_field_get(&p->synth.constraints,np_nc_field(c),&value);return value;}
 if(c<14){const arrangement_settings_t *a=&p->variant.arrangement;if(c==6)return a->key;if(c==7)return a->mode;unsigned part=(c-8)/3,field=(c-8)%3;return field==0?arrangement_bass_mode(a->flags,part):field==1?a->bass_low[part]:a->bass_high[part];}
 unsigned pattern=(c-14)/5,field=(c-14)%5;if(!field)return p->pat[pattern].swing;unsigned part=(field-1)/2;return field&1u?p->pat[pattern].bass[part].dir:p->pat[pattern].bass[part].transpose;
}
static int np_put(project_t *p,unsigned c,uint32_t value){
 if(c<6)return nc_field_put(&p->synth.constraints,np_nc_field(c),value);
 if(c<14){arrangement_settings_t *a=&p->variant.arrangement;if(c==6){if(value>11)return 0;a->key=(uint8_t)value;}else if(c==7){if(value>9)return 0;a->mode=(uint8_t)value;}else{unsigned part=(c-8)/3,field=(c-8)%3;if(!field){if(value>3)return 0;unsigned shift=1+2*part;a->flags=(uint8_t)((a->flags&~(3u<<shift))|(value<<shift));}else{if(value>127)return 0;if(field==1)a->bass_low[part]=(uint8_t)value;else a->bass_high[part]=(uint8_t)value;}}return arrangement_valid(a);}
 unsigned pattern=(c-14)/5,field=(c-14)%5;if(!field){if(value>100)return 0;p->pat[pattern].swing=(uint8_t)value;}else{unsigned part=(field-1)/2;if(field&1u){if(value>3)return 0;p->pat[pattern].bass[part].dir=(uint8_t)value;}else{if(value>48)return 0;p->pat[pattern].bass[part].transpose=(uint8_t)value;}}return 1;
}
static int np_valid_recipe(const np_recipe *q){return q&&q->version==1&&(q->selected[0]|q->selected[1]|q->selected[2]|q->selected[3]|q->selected[4]|q->selected[5])&&!(q->selected[5]&0xffffc000u)&&q->amount<=NP_CONTROLS&&!q->reserved&&(q->block<192||q->block==255);}
static int np_legacy_seed_locked_from(const planning_snapshot *snapshot){
 for(unsigned part=0;part<2;part++)for(unsigned pattern=0;pattern<32;pattern++)for(unsigned context=0;context<=(*snapshot->project).arr.song.len;context++){
  unsigned block=context?context-1:255;if(block<192&&(*snapshot->project).arr.song.bar[block].pat[PART_303A+part]!=pattern)continue;sg_lock path[6];if(!sl_runtime_path(&(*snapshot->project).synth.locks,block,pattern,part,path))return -1;for(unsigned i=0;i<6;i++)if(path[i].fields&(SG_SEED|SG_SCOPE))return 1;
 }return 0;
}
static int np_lock_from(const planning_snapshot *snapshot,unsigned c,unsigned block){
 int path=ps_lock_path(snapshot,179+c,block);if(path)return path;
 if(c<6){unsigned bit=c==5?NC_LOCK_SEED:1u<<c;if((*snapshot->project).synth.constraints.locks&bit)return 1;if(c==5)return np_legacy_seed_locked_from(snapshot);}
 if((c==6||c==7)&&(*snapshot->project).synth.locks.key_scale_lock)return 1;return 0;
}
static int np_policy_from(const planning_snapshot *snapshot,const np_recipe *q,unsigned c){
 unsigned required=0;if(c<6){required=c==0?NP_STATE:c==1||c==2?NP_RANGE:c==5?NP_SEED:NP_TYPES;
  if(c&&!(*snapshot->project).synth.constraints.enabled&&!(q->flags&NP_DORMANT))return 0;if(c==5&&(*snapshot->project).synth.constraints.policy!=NC_SEEDED&&!(q->flags&NP_DORMANT))return 0;
 }else if(c<14){required=c<8?NP_HARMONY|NP_TYPES:(c-8)%3==0?NP_STATE|NP_HARMONY|NP_TYPES:NP_RANGE;
  if(c>=8&&(c-8)%3&&!arrangement_bass_mode((*snapshot->project).variant.arrangement.flags,(c-8)/3)&&!(q->flags&NP_DORMANT))return 0;
 }else{unsigned field=(c-14)%5;required=!field?NP_TIMING:field&1u?NP_TYPES:NP_TRANSPOSE;if(field&&!(field&1u)&&(*snapshot->project).synth.arp[(field-1)/2].enabled&&!(q->flags&NP_DORMANT))return 0;}
 return (q->flags&required)==required;
}
static void np_bounds(unsigned c,uint32_t before,uint32_t *low,uint32_t *high){
 unsigned maximum=127,minimum=0,step=2;if(c==0){maximum=1;step=1;}else if(c==3){minimum=1;maximum=3;step=1;}else if(c==4){maximum=2;step=2;}else if(c==6)maximum=11;else if(c==7){maximum=9;step=9;}else if(c>=8&&c<14&&(c-8)%3==0){maximum=3;step=3;}else if(c>=14){unsigned field=(c-14)%5;if(!field){maximum=100;step=3;}else if(field&1u){maximum=3;step=3;}else maximum=48;}
 *low=before>minimum+step?before-step:minimum;*high=before+step<maximum?before+step:maximum;
}
static unsigned np_choices(unsigned c,uint32_t before){if(c==5)return 1;uint32_t low,high;np_bounds(c,before,&low,&high);return high-low+1;}
static uint32_t np_choice(unsigned c,uint32_t before,uint32_t seed,unsigned attempt){if(c==5){uint32_t value=sr_rank(seed^before^0x71d35u,c);return value==before?value^0x9e3779b9u:value;}uint32_t low,high;np_bounds(c,before,&low,&high);return low+(sr_rank(seed^0x71d35u,c)%(high-low+1)+attempt)%(high-low+1);}
/* Compare resolved pitches for every protected stored step and all active song
 * references. A silent/unresolvable protected note must remain that way too. */
static int np_note_guard_from(const planning_snapshot *snapshot,const project_t *candidate){
 for(unsigned part=0;part<2;part++)for(unsigned pattern=0;pattern<32;pattern++){
  if(!memcmp(&(*snapshot->project).variant.arrangement,&candidate->variant.arrangement,sizeof(arrangement_settings_t))&&(*snapshot->project).pat[pattern].bass[part].transpose==candidate->pat[pattern].bass[part].transpose)continue;
  uint32_t bits[2];unsigned all;if(!vo_legacy_notes_from(snapshot,pattern,part,bits,&all))return -1;
  unsigned lane=22+part,modern=ps_modern(snapshot,pattern,lane,MH_PARAMETER,MH_NOTE)||ps_modern(snapshot,pattern,lane,MH_MODULE,MH_NOTES);
  for(unsigned step=0;step<64;step++)if(all||modern||((bits[step>>5]>>(step&31))&1u)||ps_step(snapshot,ML_NOTE,pattern,lane,step)>0){
   for(unsigned context=0;context<=(*snapshot->project).arr.song.len;context++){
    unsigned block=context?context-1:255;if(block<192&&(*snapshot->project).arr.song.bar[block].pat[PART_303A+part]!=pattern)continue;
    uint8_t before=0,after=0;int old=vo_project_note(&(*snapshot->project),part,pattern,step,block,&before),now=vo_project_note(candidate,part,pattern,step,block,&after);if(old!=now||(old&&before!=after))return 0;
   }
  }
 }return 1;
}
static X0X_CONTROL_SIZE int np_build_mode(const planning_snapshot *snapshot,const np_recipe *q,project_t *candidate,np_change changes[NP_CONTROLS],np_report *out,int initialize,pd_trace *trace){
 if(!ps_candidate_outputs(snapshot,candidate,changes,NP_CONTROLS*sizeof *changes,out,sizeof *out)||!np_valid_recipe(q))return VR_INVALID;planning_snapshot view=*snapshot;snapshot=&view;np_recipe recipe=*q;q=&recipe;if(q->block<192&&q->block>=(*snapshot->project).arr.song.len)return VR_MISSING;
 if(initialize)*candidate=(*snapshot->project);np_report report={0};uint32_t remaining[6];memcpy(remaining,q->selected,sizeof remaining);
 for(unsigned round=0;round<NP_CONTROLS;round++){
  unsigned best=NP_CONTROLS;uint32_t rank=0;for(unsigned c=0;c<NP_CONTROLS;c++)if((remaining[c>>5]>>(c&31))&1u){uint32_t r=sr_rank(q->seed,c);if(best==NP_CONTROLS||r<rank){best=c;rank=r;}}
  if(best==NP_CONTROLS)break;remaining[best>>5]&=~(1u<<(best&31));int locked=np_lock_from(snapshot,best,q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_NOTE,best,PD_LOCKED,0,65535,q->block);report.protected_controls++;continue;}if(!np_policy_from(snapshot,q,best)){pd_emit(trace,PD_NOTE,best,PD_POLICY,0,65535,q->block);report.skipped++;continue;}if(report.changed>=q->amount){pd_emit(trace,PD_NOTE,best,PD_BUDGET,q->amount,65535,q->block);continue;}
  uint32_t before=np_get(&(*snapshot->project),best);unsigned count=np_choices(best,before),accepted=0,rejected=0;note_constraint_config old_nc=candidate->synth.constraints;arrangement_settings_t old_arr=candidate->variant.arrangement;
  unsigned pattern=best>=14?(best-14)/5:0;uint8_t old_swing=candidate->pat[pattern].swing,old_dir[2]={candidate->pat[pattern].bass[0].dir,candidate->pat[pattern].bass[1].dir},old_transpose[2]={candidate->pat[pattern].bass[0].transpose,candidate->pat[pattern].bass[1].transpose};
  for(unsigned attempt=0;attempt<count;attempt++){
   uint32_t value=np_choice(best,before,q->seed,attempt);if(value==before)continue;candidate->synth.constraints=old_nc;candidate->variant.arrangement=old_arr;candidate->pat[pattern].swing=old_swing;for(unsigned p=0;p<2;p++){candidate->pat[pattern].bass[p].dir=old_dir[p];candidate->pat[pattern].bass[p].transpose=old_transpose[p];}
   if(!np_put(candidate,best,value)){rejected|=PD_VALUE;continue;}unsigned blocked=0;for(unsigned c=0;c<NP_CONTROLS;c++)if(np_get(candidate,c)!=np_get(&(*snapshot->project),c)){int path=np_lock_from(snapshot,c,255);if(path<0)return VR_INVALID;if(path)blocked=1;}
   if(blocked){rejected|=PD_COMPANION_LOCK;continue;}if(np_note_guard_from(snapshot,candidate)!=1){rejected|=PD_PROTECTED_NOTE;continue;}
   changes[report.changed++]=(np_change){before,value,(uint16_t)best,0};pd_emit(trace,PD_NOTE,best,PD_CHANGED,value,65535,q->block);accepted=1;break;
  }
  if(!accepted){candidate->synth.constraints=old_nc;candidate->variant.arrangement=old_arr;candidate->pat[pattern].swing=old_swing;for(unsigned p=0;p<2;p++){candidate->pat[pattern].bass[p].dir=old_dir[p];candidate->pat[pattern].bass[p].transpose=old_transpose[p];}pd_emit(trace,PD_NOTE,best,PD_CONFLICT,rejected?rejected:PD_NO_ALTERNATIVE,65535,q->block);report.conflicts++;}
 }
 if(!synth_project_valid(&candidate->synth)||!variant_valid(&candidate->variant))return VR_INVALID;*out=report;return VR_OK;
}
static int np_build_from(const planning_snapshot *snapshot,const np_recipe *q,project_t *candidate,np_change changes[NP_CONTROLS],np_report *out){return np_build_mode(snapshot,q,candidate,changes,out,1,0);}
static int np_plan_trace(const planning_snapshot *snapshot,const np_recipe *q,project_t *candidate,np_change changes[NP_CONTROLS],np_report *out,pd_trace *trace){return np_build_mode(snapshot,q,candidate,changes,out,0,trace);}
static int np_plan_into(const planning_snapshot *snapshot,const np_recipe *q,project_t *candidate,np_change changes[NP_CONTROLS],np_report *out){return np_build_mode(snapshot,q,candidate,changes,out,0,0);}
static int np_build(const np_recipe *q,project_t *candidate,np_change changes[NP_CONTROLS],np_report *out){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return np_build_from(&s,q,candidate,changes,out);}
static uint32_t np_hash(const np_recipe *q){uint32_t h=2166136261u;const uint8_t *b=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^b[i])*16777619u;return h;}
static pg_witness np_current(const np_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,np_hash(q)};}
static int np_matches(const np_recipe *q,const pg_witness *w){pg_witness now=np_current(q);return !memcmp(&now,w,sizeof now);}
static int np_run(const np_recipe *recipe,np_change *out,unsigned capacity,np_report *report,pg_witness *witness,int apply){
 if(!np_valid_recipe(recipe)||!report||!witness)return VR_INVALID;int result=vo_admit();if(result!=VR_OK)return result;np_recipe q=*recipe;pg_witness expected;if(apply){expected=*witness;if(!np_matches(&q,&expected))return SG_APPLY_STALE;}
 unsigned held=0;project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+NP_CONTROLS*sizeof(np_change));if(!candidate)return VR_BUSY;np_change *changes=(np_change *)((uint8_t *)candidate+sizeof(project_t));np_report checked;
 if(pg_reserved_busy()||!engine_synth_edit_begin(3,0)){result=VR_BUSY;goto finish;}held=1;
 if(!engine_note_domain_ready()){result=VR_BUSY;goto finish;}if(apply&&!np_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 result=np_build(&q,candidate,changes,&checked);if(result!=VR_OK)goto finish;
 if(!apply){if(checked.changed>capacity||(checked.changed&&!out)){result=VR_FULL;goto finish;}if(checked.changed)memcpy(out,changes,checked.changed*sizeof(np_change));*report=checked;*witness=np_current(&q);goto finish;}
 if(!checked.changed){*report=checked;goto finish;}
 unsigned constraints=memcmp(&proj.synth.constraints,&candidate->synth.constraints,sizeof(note_constraint_config))!=0,harmony=memcmp(&proj.variant.arrangement,&candidate->variant.arrangement,sizeof(arrangement_settings_t))!=0;uint32_t patterns=0;
 for(unsigned i=0;i<checked.changed;i++)if(changes[i].control>=14)patterns|=1u<<((changes[i].control-14)/5);
 if(!engine_note_domain_ready()||engine_queue_space()<harmony){result=VR_BUSY;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);engine_note_domain_commit(candidate,constraints,harmony,patterns);UI_GENERATED_MARK();UI_GENERATED_ACTIVITY();*report=checked;
finish:if(held)engine_synth_edit_end(3);ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_note_domain_preview(const np_recipe *q,np_change *out,unsigned capacity,np_report *report,pg_witness *witness){return np_run(q,out,capacity,report,witness,0);}
POLY_COLD int ui_note_domain_apply(const np_recipe *q,const pg_witness *witness,np_report *report){if(!witness)return VR_INVALID;pg_witness copy=*witness;return np_run(q,0,0,report,&copy,1);}
