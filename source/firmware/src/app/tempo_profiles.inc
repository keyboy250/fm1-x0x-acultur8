#ifndef X0X_SPECIALISED_HIERARCHY
#error Tempo profiles require complete specialised locks
#endif
enum {TE_TEMPO=1};
typedef struct {uint32_t version,seed;uint16_t amount_x10;uint8_t flags,block;uint32_t reserved;} te_recipe;
typedef struct {tempo_owner before,after;uint16_t changed,protected_controls,skipped,conflicts;} te_report;
typedef struct {pg_witness base;tempo_owner owner;uint32_t clock[2];} te_witness;
typedef char te_recipe_size[(sizeof(te_recipe)==16)?1:-1];
static int te_valid_recipe(const te_recipe *q){return q&&q->version==1&&q->amount_x10<=50&&q->flags<=TE_TEMPO&&!q->reserved&&(q->block<192||q->block==255);}
static unsigned te_bounds(const tempo_owner *before,unsigned amount,unsigned *low,unsigned *high){
 float a=before->live*10.0f-(float)amount,b=before->live*10.0f+(float)amount;unsigned lo=(unsigned)a,hi=(unsigned)b;if((float)lo<a)lo++;if(lo<200)lo=200;if(hi>2750)hi=2750;*low=lo;*high=hi;return hi>=lo?hi-lo+1:0;
}
static X0X_CONTROL_SIZE int te_plan_trace(const planning_snapshot *snapshot,const te_recipe *q,const tempo_owner *before,te_report *out,pd_trace *trace){
 if(!ps_valid(snapshot)||!te_valid_recipe(q)||!before||!tempo_owner_valid(before)||!ps_output(snapshot,out,sizeof *out)||ud_overlap(out,sizeof *out,before,sizeof *before))return VR_INVALID;
 te_report report={*before,*before,0,0,0,0};if(q->block<192&&q->block>=(*snapshot->project).arr.song.len)return VR_MISSING;
 int locked=ps_lock_path(snapshot,353,q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_TEMPO,0,PD_LOCKED,0,65535,q->block);report.protected_controls=1;*out=report;return VR_OK;}
 if(!(q->flags&TE_TEMPO)){pd_emit(trace,PD_TEMPO,0,PD_POLICY,0,65535,q->block);report.skipped=1;*out=report;return VR_OK;}if(!q->amount_x10){pd_emit(trace,PD_TEMPO,0,PD_BUDGET,0,65535,q->block);*out=report;return VR_OK;}
 unsigned low,high,count=te_bounds(before,q->amount_x10,&low,&high);
 for(unsigned attempt=0;attempt<count;attempt++){
  unsigned value=low+(sr_rank(q->seed^0x639b1u,353)%count+attempt)%count;float bpm=(float)value/10.0f;if(bpm==before->live)continue;
  /* Check the interval in BPM float precision after tenths conversion. */
  float limit=(float)q->amount_x10/10.0f;if(bpm<before->live-limit||bpm>before->live+limit)continue;
  report.after=(tempo_owner){bpm,(uint16_t)value,0};report.changed=1;pd_emit(trace,PD_TEMPO,0,PD_CHANGED,value,65535,q->block);*out=report;return VR_OK;
 }
 report.conflicts=1;pd_emit(trace,PD_TEMPO,0,PD_CONFLICT,PD_NO_ALTERNATIVE,65535,q->block);*out=report;return VR_OK;
}
static int te_plan_from(const planning_snapshot *snapshot,const te_recipe *q,const tempo_owner *before,te_report *out){return te_plan_trace(snapshot,q,before,out,0);}
static int te_plan(const te_recipe *q,const tempo_owner *before,te_report *out){planning_snapshot s={&proj,&specialised_hierarchy_live,wider_lock_plane};return te_plan_from(&s,q,before,out);}
static uint32_t te_hash(const te_recipe *q){uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;}
static pg_witness te_current(const te_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,te_hash(q)};}
static int te_matches(const te_recipe *q,const te_witness *w){pg_witness now=te_current(q);return !memcmp(&now,&w->base,sizeof now);}
static int te_run(const te_recipe *recipe,te_report *report,te_witness *witness,int apply){
 if(!te_valid_recipe(recipe)||!report||!witness)return VR_INVALID;int result=vo_admit();if(result!=VR_OK)return result;te_recipe q=*recipe;te_witness expected;if(apply){expected=*witness;if(!te_matches(&q,&expected))return SG_APPLY_STALE;}
 if(!engine_transport_reserve())return VR_BUSY;tempo_owner before;uint32_t clock[2];te_report checked;
 if(!engine_tempo_profile_read(&before,clock,1)){result=VR_BUSY;goto finish;}
 if(apply&&(!te_matches(&q,&expected)||memcmp(&before,&expected.owner,sizeof before)||memcmp(clock,expected.clock,sizeof clock))){result=SG_APPLY_STALE;goto finish;}
 result=te_plan(&q,&before,&checked);if(result!=VR_OK)goto finish;
 if(!apply){*report=checked;witness->base=te_current(&q);witness->owner=before;memcpy(witness->clock,clock,sizeof clock);goto finish;}
 if(!checked.changed){*report=checked;goto finish;}
 tempo_owner fresh;uint32_t current_clock[2];if(!engine_tempo_profile_read(&fresh,current_clock,1)||memcmp(&fresh,&before,sizeof fresh)||memcmp(clock,current_clock,sizeof clock)){result=VR_BUSY;goto finish;}
 if(UI_PENDING_BYTES(&undo)>UNDO_POOL){result=VR_FULL;goto finish;}
 undo_commit(&undo);tempo_history_append(&before);engine_tempo_profile_commit(&checked.after);UI_GENERATED_ACTIVITY();*report=checked;
finish:engine_transport_release();return result;
}
POLY_COLD int ui_tempo_profile_preview(const te_recipe *q,te_report *report,te_witness *witness){return te_run(q,report,witness,0);}
POLY_COLD int ui_tempo_profile_apply(const te_recipe *q,const te_witness *witness,te_report *report){if(!witness)return VR_INVALID;te_witness copy=*witness;return te_run(q,report,&copy,1);}
