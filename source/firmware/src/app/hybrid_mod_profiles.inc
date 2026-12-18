#if !defined(X0X_SPECIALISED_HIERARCHY) || !defined(X0X_MODULATION_PROJECT)
#error Hybrid/modulation profiles require complete saved specialised owners
#endif
#include "modulation_fields.h"
enum {HM_STATE=1,HM_TYPES=2,HM_GAIN=4,HM_DEPTH=8,HM_DORMANT=16,HM_HIDDEN=32,HM_TIMING=64,HM_ROUTES=128,HM_CONTROLS=155};
typedef struct {uint32_t version,seed,selected[5];uint8_t amount,flags,block,reserved;} hm_recipe;
typedef struct {int16_t before,after;uint16_t control,reserved;} hm_change;
typedef struct {uint16_t changed,protected_controls,skipped,conflicts;} hm_report;
typedef struct {pg_witness base;uint32_t owner[3];} hm_witness;
typedef char hm_recipe_size[(sizeof(hm_recipe)==32)?1:-1];
static unsigned hm_part(unsigned c){return (c-39)/MOD_FIELDS;}
static unsigned hm_field(unsigned c){return c<39?c:(c-39)%MOD_FIELDS;}
static int hm_get(const project_t *p,unsigned c){return c<39?p->kick.cfg[c]:mod_field_get(&p->synth.modulation[hm_part(c)],hm_field(c));}
static int hm_valid_recipe(const hm_recipe *q){return q&&q->version==1&&(q->selected[0]|q->selected[1]|q->selected[2]|q->selected[3]|q->selected[4])&&!(q->selected[4]&0xf8000000u)&&q->amount<=HM_CONTROLS&&!q->reserved&&(q->block<192||q->block==255);}
static unsigned hm_selected(const hm_recipe *q,unsigned c){return (q->selected[c>>5]>>(c&31))&1u;}
static unsigned hm_mask(const hm_recipe *q){unsigned mask=0;for(unsigned c=39;c<HM_CONTROLS;c++)if(hm_selected(q,c))mask|=1u<<hm_part(c);return mask;}
static int hm_kick(const hm_recipe *q){return q->selected[0]||(q->selected[1]&127u);}
static int hm_put(project_t *p,unsigned c,int value,uint32_t sample){
 if(c<39){const x0x_param_t *param=engine_kick_param(c);if(value<0||value>xp_max(param))return 0;p->kick.cfg[c]=(uint8_t)value;p->kick.active=1;
  if(p->kick.cfg[HK_SOURCE]==4){if(!sample)return 0;p->kick.sample_fingerprint=sample;}else p->kick.sample_fingerprint=0;
  return kick_settings_valid(&p->kick);
 }
 if(!mod_field_valid(hm_field(c),value))return 0;mod_field_put(&p->synth.modulation[hm_part(c)],hm_field(c),value);return 1;
}
static int hm_gain_field(unsigned f){return f==HK_BLEND||f==HK_VBLEND||(f>=HK_LOW&&f<=HK_HIGH)||f==HK_LEVEL||f==HK_VPUNCH;}
static int hm_policy_from(const planning_snapshot *snapshot,const hm_recipe *q,unsigned c){
 unsigned f=hm_field(c),flags=q->flags;
 if(c<39){
  const uint8_t *v=(*snapshot->project).kick.cfg;unsigned required=0;
  if(f==HK_ENABLE)required=HM_STATE|HM_GAIN;
  else if(f==HK_SOURCE)required=HM_TYPES;
  else if(f==HK_FILTER||f==HK_TIERS||f==HK_SENV||f==HK_WENV)required=HM_STATE;
  if(hm_gain_field(f))required|=HM_GAIN;
  if(!v[f]&&(f==HK_CHANCE||f==HK_ATTACK||f==HK_TAIL||f==HK_SA||f==HK_SH||f==HK_WA||f==HK_WH||f==HK_CLICK||f==HK_CRUNCH||f==HK_SMOOTH))required|=HM_DEPTH;
  if((flags&required)!=required)return 0;
  if(f!=HK_ENABLE&&!v[HK_ENABLE]&&!(flags&HM_DORMANT))return 0;
  if(f==HK_CUTOFF&&!v[HK_FILTER]&&!(flags&HM_DORMANT))return 0;
  if(f>=HK_SA&&f<=HK_SC&&!v[HK_SENV]&&!(flags&HM_DORMANT))return 0;
  if(f>=HK_WA&&f<=HK_WC&&!v[HK_WENV]&&!(flags&HM_DORMANT))return 0;
  return 1;
 }
 const mod_config *m=&(*snapshot->project).synth.modulation[hm_part(c)];unsigned required=0;
 if(f==0||f==18)required|=HM_STATE;
 if(f>0&&f<9){unsigned k=(f-1)%4;if(k==0)required|=HM_TYPES;else if(k==1||k==2)required|=HM_TIMING;else required|=HM_STATE;
  if(k==1&&m->lfo[(f-1)/4].sync&&!(flags&HM_DORMANT))return 0;
 }
 if(f>=9&&f<18){const mod_route *r=&m->route[(f-9)/3];if((f-9)%3!=2)required|=HM_ROUTES;else if(!r->depth)required|=HM_DEPTH;}
 if(f==19)required|=HM_TYPES;if(f==20)required|=HM_TYPES|HM_TIMING;
 if(f==25&&!m->pattern.depth)required|=HM_DEPTH;
 if((flags&required)!=required)return 0;
 if(f&&!m->enabled&&!(flags&HM_DORMANT))return 0;
 if(f>18&&!m->pattern.enabled&&!(flags&HM_DORMANT))return 0;
 if(f>=26&&f-26>=m->pattern.length&&!(flags&HM_HIDDEN))return 0;
 return 1;
}
static void hm_bounds(unsigned c,int before,int *low,int *high){
 unsigned f=hm_field(c);int minimum=0,maximum=127,step=2;
 if(c<39){maximum=xp_max(engine_kick_param(f));if(maximum<=4)step=maximum;}
 else if(f==0||f==18||f==19)maximum=1;
 else if(f<9){unsigned k=(f-1)%4;maximum=k==0?2:k==1?20000:k==2?8:1;if(k==1){minimum=20;step=50;}else step=maximum;}
 else if(f<18){unsigned k=(f-9)%3;maximum=k==0?2:k==1?MOD_DESTS-1:127;if(k==2)minimum=-127;else step=maximum;}
 else if(f==20){minimum=16;maximum=32;step=16;}
 else if(f==21){minimum=30;maximum=10000;step=50;}
 else if(f==23){minimum=1;maximum=2000;step=5;}
 else if(f==24){minimum=5;maximum=8000;step=20;}
 else if(f==25)maximum=6;
 *low=before-step>minimum?before-step:minimum;*high=before+step<maximum?before+step:maximum;
}
static unsigned hm_choices(unsigned c,int before){if(c>=39&&hm_field(c)==20)return 2;int low,high;hm_bounds(c,before,&low,&high);return (unsigned)(high-low+1);}
static int hm_choice(unsigned c,int before,uint32_t seed,unsigned attempt){unsigned count=hm_choices(c,before),index=(sr_rank(seed^0x591c7u,c)%count+attempt)%count;if(c>=39&&hm_field(c)==20)return 16+(int)index*16;int low,high;hm_bounds(c,before,&low,&high);return low+(int)index;}
/* Preserve effective level-route policy, including activating or retargeting an
 * existing nonzero route. Dormant zero-depth routing remains a stored choice. */
static int hm_level_guard(const hm_recipe *q,const mod_config *old,const mod_config *now){
 if(q->flags&HM_GAIN)return 1;
 for(unsigned i=0;i<3;i++){
  const mod_route *a=&old->route[i],*b=&now->route[i];
  if((old->enabled&&a->destination==MOD_LEVEL&&a->depth)||(now->enabled&&b->destination==MOD_LEVEL&&b->depth)){
   if(old->enabled!=now->enabled||memcmp(a,b,sizeof *a))return 0;
   unsigned source=b->source;
   if(source<2){if(memcmp(&old->lfo[source],&now->lfo[source],sizeof(mod_lfo)))return 0;}
   else if(memcmp(&old->pattern,&now->pattern,sizeof(mod_pattern)))return 0;
  }
 }return 1;
}
static int hm_pitch_changed(const mod_config *a,const mod_config *b){
 for(unsigned i=0;i<3;i++)if((a->enabled&&a->route[i].destination==MOD_PITCH&&a->route[i].depth)||(b->enabled&&b->route[i].destination==MOD_PITCH&&b->route[i].depth)){
  if(a->enabled!=b->enabled||memcmp(&a->route[i],&b->route[i],sizeof(mod_route)))return 1;
  unsigned source=b->route[i].source;if(source<2){if(memcmp(&a->lfo[source],&b->lfo[source],sizeof(mod_lfo)))return 1;}else if(memcmp(&a->pattern,&b->pattern,sizeof(mod_pattern)))return 1;
 }return 0;
}
static int hm_note_guard_from(const planning_snapshot *snapshot,const project_t *candidate,unsigned part){
 if(!hm_pitch_changed(&(*snapshot->project).synth.modulation[part],&candidate->synth.modulation[part]))return 1;
 /* Continuous pitch modulation cannot promise an exact scale/range or locked
  * note. Do not reinterpret note/seed lock fields as unrelated FX controls. */
 if((*snapshot->project).synth.locks.key_scale_lock||candidate->synth.constraints.enabled)return 0;
 for(unsigned p=0;p<32;p++){
  uint32_t bits[2];unsigned all;if(!vo_legacy_notes_from(snapshot,p,part,bits,&all)||all||bits[0]||bits[1]||ps_modern(snapshot,p,22+part,MH_PARAMETER,MH_NOTE)||ps_modern(snapshot,p,22+part,MH_MODULE,MH_NOTES))return 0;
  for(unsigned s=0;s<64;s++)if(ps_step(snapshot,ML_NOTE,p,22+part,s)>0)return 0;
 }return 1;
}
static X0X_CONTROL_SIZE int hm_build_mode(const planning_snapshot *snapshot,const hm_recipe *q,uint32_t sample,project_t *candidate,hm_change changes[HM_CONTROLS],hm_report *out,int initialize,pd_trace *trace){
 if(!ps_candidate_outputs(snapshot,candidate,changes,HM_CONTROLS*sizeof *changes,out,sizeof *out)||!hm_valid_recipe(q))return VR_INVALID;planning_snapshot view=*snapshot;snapshot=&view;hm_recipe recipe=*q;q=&recipe;if(q->block<192&&q->block>=(*snapshot->project).arr.song.len)return VR_MISSING;
 if(initialize)*candidate=(*snapshot->project);hm_report report={0};uint32_t remaining[5];memcpy(remaining,q->selected,sizeof remaining);
 for(unsigned round=0;round<HM_CONTROLS;round++){
  unsigned best=HM_CONTROLS;uint32_t rank=0;for(unsigned c=0;c<HM_CONTROLS;c++)if((remaining[c>>5]>>(c&31))&1u){uint32_t r=sr_rank(q->seed,c);if(best==HM_CONTROLS||r<rank){best=c;rank=r;}}
  if(best==HM_CONTROLS)break;remaining[best>>5]&=~(1u<<(best&31));int locked=ps_lock_path(snapshot,24+best,q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_HYBRID,best,PD_LOCKED,0,65535,q->block);report.protected_controls++;continue;}if(!hm_policy_from(snapshot,q,best)){pd_emit(trace,PD_HYBRID,best,PD_POLICY,0,65535,q->block);report.skipped++;continue;}if(report.changed>=q->amount){pd_emit(trace,PD_HYBRID,best,PD_BUDGET,q->amount,65535,q->block);continue;}
  int before=hm_get(&(*snapshot->project),best);kick_settings_t old_kick=candidate->kick;mod_config old_mod;if(best>=39)old_mod=candidate->synth.modulation[hm_part(best)];unsigned accepted=0,rejected=0,count=hm_choices(best,before);
  for(unsigned attempt=0;attempt<count;attempt++){
   int value=hm_choice(best,before,q->seed,attempt);if(value==before)continue;
   if(best<39)candidate->kick=old_kick;else candidate->synth.modulation[hm_part(best)]=old_mod;
   if(!hm_put(candidate,best,value,sample)){rejected|=PD_VALUE;if(best<39&&candidate->kick.cfg[HK_SOURCE]==4&&!sample)rejected|=PD_SAMPLE;continue;}
   unsigned blocked=0;for(unsigned c=0;c<HM_CONTROLS;c++)if(hm_get(candidate,c)!=hm_get(&(*snapshot->project),c)){int path=ps_lock_path(snapshot,24+c,255);if(path<0)return VR_INVALID;if(path)blocked=1;}
   if(blocked){rejected|=PD_COMPANION_LOCK;continue;}
   if(best>=39){unsigned part=hm_part(best);if(!mod_config_valid(&candidate->synth.modulation[part])){rejected|=PD_VALUE;continue;}if(!hm_level_guard(q,&(*snapshot->project).synth.modulation[part],&candidate->synth.modulation[part])){rejected|=PD_LEVEL;continue;}if(!hm_note_guard_from(snapshot,candidate,part)){rejected|=PD_PROTECTED_NOTE;continue;}}
   changes[report.changed++]=(hm_change){(int16_t)before,(int16_t)value,(uint16_t)best,0};pd_emit(trace,PD_HYBRID,best,PD_CHANGED,value,65535,q->block);accepted=1;break;
  }
  if(!accepted){if(best<39)candidate->kick=old_kick;else candidate->synth.modulation[hm_part(best)]=old_mod;pd_emit(trace,PD_HYBRID,best,PD_CONFLICT,rejected?rejected:PD_NO_ALTERNATIVE,65535,q->block);report.conflicts++;}
 }
 if(!kick_settings_valid(&candidate->kick)||!synth_project_valid(&candidate->synth))return VR_INVALID;*out=report;return VR_OK;
}
static int hm_build_from(const planning_snapshot *snapshot,const hm_recipe *q,uint32_t sample,project_t *candidate,hm_change changes[HM_CONTROLS],hm_report *out){return hm_build_mode(snapshot,q,sample,candidate,changes,out,1,0);}
static int hm_plan_trace(const planning_snapshot *snapshot,const hm_recipe *q,uint32_t sample,project_t *candidate,hm_change changes[HM_CONTROLS],hm_report *out,pd_trace *trace){return hm_build_mode(snapshot,q,sample,candidate,changes,out,0,trace);}
static int hm_plan_into(const planning_snapshot *snapshot,const hm_recipe *q,uint32_t sample,project_t *candidate,hm_change changes[HM_CONTROLS],hm_report *out){return hm_build_mode(snapshot,q,sample,candidate,changes,out,0,0);}
static int hm_build(const hm_recipe *q,uint32_t sample,project_t *candidate,hm_change changes[HM_CONTROLS],hm_report *out){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return hm_build_from(&s,q,sample,candidate,changes,out);}
static uint32_t hm_hash(const hm_recipe *q){uint32_t h=2166136261u;const uint8_t *b=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^b[i])*16777619u;return h;}
static pg_witness hm_current(const hm_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,hm_hash(q)};}
static int hm_matches(const hm_recipe *q,const hm_witness *w){pg_witness now=hm_current(q);return !memcmp(&now,&w->base,sizeof now);}
static int hm_run(const hm_recipe *recipe,hm_change *out,unsigned capacity,hm_report *report,hm_witness *witness,int apply){
 if(!hm_valid_recipe(recipe)||!report||!witness)return VR_INVALID;int result=vo_admit();if(result!=VR_OK)return result;hm_recipe q=*recipe;hm_witness expected;if(apply)expected=*witness;
 if(apply&&!hm_matches(&q,&expected))return SG_APPLY_STALE;
 unsigned mask=hm_mask(&q),synth_held=0,kick_held=0;int kick=hm_kick(&q);uint32_t owner[3];hm_report checked;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+HM_CONTROLS*sizeof(hm_change));if(!candidate)return VR_BUSY;hm_change *changes=(hm_change *)((uint8_t *)candidate+sizeof(project_t));
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 if(mask){if(!engine_synth_edit_begin(mask,0)){result=VR_BUSY;goto finish;}synth_held=1;}
 if(kick){if(!engine_kick_preset_reserve()){result=VR_BUSY;goto finish;}kick_held=1;}
 if(!engine_hybrid_mod_snapshot(mask,kick,owner)){result=VR_BUSY;goto finish;}
 if(apply&&(!hm_matches(&q,&expected)||memcmp(owner,expected.owner,sizeof owner))){result=SG_APPLY_STALE;goto finish;}
 result=hm_build(&q,owner[2],candidate,changes,&checked);if(result!=VR_OK)goto finish;
 if(!apply){if(checked.changed>capacity||(checked.changed&&!out)){result=VR_FULL;goto finish;}if(checked.changed)memcpy(out,changes,checked.changed*sizeof(hm_change));*report=checked;witness->base=hm_current(&q);memcpy(witness->owner,owner,sizeof owner);goto finish;}
 if(!checked.changed){*report=checked;goto finish;}
 unsigned changed_mask=0;for(unsigned part=0;part<2;part++)if(memcmp(&proj.synth.modulation[part],&candidate->synth.modulation[part],sizeof(mod_config)))changed_mask|=1u<<part;
 int changed_kick=memcmp(&proj.kick,&candidate->kick,sizeof proj.kick)!=0;uint32_t fresh[3];
 if(!engine_hybrid_mod_snapshot(mask,kick,fresh)||memcmp(fresh,owner,sizeof fresh)){result=VR_BUSY;goto finish;}
 if(engine_queue_space()<(unsigned)changed_kick){result=VR_BUSY;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);engine_hybrid_mod_commit(candidate,changed_mask,changed_kick,owner[2]);UI_GENERATED_MARK();UI_GENERATED_ACTIVITY();*report=checked;
finish:if(kick_held)engine_kick_preset_release();if(synth_held)engine_synth_edit_end(mask);ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_hybrid_mod_preview(const hm_recipe *q,hm_change *out,unsigned capacity,hm_report *report,hm_witness *witness){return hm_run(q,out,capacity,report,witness,0);}
POLY_COLD int ui_hybrid_mod_apply(const hm_recipe *q,const hm_witness *witness,hm_report *report){if(!witness)return VR_INVALID;hm_witness copy=*witness;return hm_run(q,0,0,report,&copy,1);}
