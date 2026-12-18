#if !defined(X0X_808_RESTORE_OWNER) || !defined(X0X_EXTENDED_HIERARCHY)
#error Engine profiles require the qualified extended hierarchy and32-bit Undo owner mask
#endif
#include "engine_profile_metadata.h"
#include "engine_planning_source.inc"
typedef struct {uint32_t version,seed,selected[9];uint8_t amount,flags,block,reserved;} ep_recipe;
typedef struct {uint16_t control;uint8_t before,after;} ep_change;
typedef struct {uint32_t version,seed;uint16_t eligible,changed,protected_controls,skipped,unavailable,conflicts,fields_changed,reserved;} ep_report;
typedef struct {uint16_t record[4];uint8_t value[4],count;} ep_patch;
typedef struct {uint32_t eligible[9];uint8_t after[EP_CONTROLS];} ep_snapshot;
typedef char ep_recipe_size[(sizeof(ep_recipe)==48)?1:-1];
static unsigned ep_record(unsigned control){return control==267?1059:control;}
static unsigned ep_logical(unsigned record){return record==1059?267:record;}
static unsigned ep_saved_from(const ep_source *source,unsigned control){return *((const uint8_t *)&(*source->project)+MX_NODE_OFFSET(&mx_nodes[ep_record(control)]));}
static uint32_t ep_hash(const ep_recipe *q){uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;}
static pg_witness ep_current(const ep_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,ep_hash(q)};}
static int ep_matches(const ep_recipe *q,const pg_witness *w){pg_witness now=ep_current(q);return !memcmp(&now,w,sizeof now);}
static int ep_owner_valid_from(const ep_source *source,unsigned control){
 EP_METADATA_LOCAL(m,control);const mx_node *r=&mx_nodes[ep_record(control)];
 if(control==267)return MX_NODE_KIND(r)==3&&MX_NODE_OFFSET(r)==(unsigned)(&(*source->project).sound.v[T_FX][1][0]-(uint8_t *)&(*source->project));
 const x0x_param_t *p=engine_param(m->target,m->voice,m->index);
 return MX_NODE_KIND(r)==0&&p&&xp_max(p)==m->maximum&&MX_NODE_OFFSET(r)==(unsigned)(&(*source->project).sound.v[m->target][m->voice][m->index]-(uint8_t *)&(*source->project));
}
static void ep_make_patch_from(const ep_source *source,unsigned control,unsigned value,ep_patch *patch){
 unsigned record=ep_record(control);int macro=mx_macro(record);patch->count=1;patch->record[0]=(uint16_t)record;patch->value[0]=(uint8_t)value;
 if(macro<0)return;
 patch->count=(uint8_t)mx_macro_records[macro][0];for(unsigned i=0;i<patch->count;i++)patch->record[i]=mx_macro_records[macro][i+1];
 if(macro==0)master_comp1_pots((int)value,&patch->value[1],&patch->value[2],&patch->value[3]);
 else if(macro==1)master_djf_pots((int)value,&patch->value[1],&patch->value[2]);
 else{patch->value[1]=(uint8_t)(value>=16);patch->value[2]=value>=16?(uint8_t)((value-16)*127/111):(*source->project).sound.v[T_FX][0][FX_DL_WEAR];}
}
static unsigned ep_difference(unsigned a,unsigned b){return a>b?a-b:b-a;}
static int ep_patch_bounded_from(const ep_source *source,unsigned control,unsigned flags,const ep_patch *patch){
 int macro=mx_macro(ep_record(control));unsigned differences=0;
 for(unsigned i=0;i<patch->count;i++){
  unsigned logical=ep_logical(patch->record[i]);if(logical>=EP_CONTROLS||patch->value[i]>EP_METADATA_MAX(logical))return 0;
  unsigned old=ep_saved_from(source,logical),value=patch->value[i];differences+=old!=value;
  if(macro==0&&i>0&&ep_difference(old,value)>(i==2?1u:8u))return 0;
  if(macro==1&&i==2&&ep_difference(old,value)>16)return 0;
  if((macro==1||macro==2)&&i==1&&old!=value&&((flags&(EP_TYPES|EP_ACTIVATE))!=(EP_TYPES|EP_ACTIVATE)))return 0;
  if(macro==2&&i==2&&ep_difference(old,value)>8)return 0;
 }
 return differences!=0;
}
static int ep_propose_from(const ep_source *source,unsigned control,unsigned flags,uint32_t seed,uint8_t *after){
 EP_METADATA_LOCAL(m,control);unsigned before=ep_saved_from(source,control),roles=m->roles;
 if((roles&EP_ROLE_GAIN)&&!(flags&EP_GAIN))return 0;
 if((roles&EP_ROLE_TYPE)&&!(flags&EP_TYPES))return 0;
 if((roles&EP_ROLE_LIMITER)&&((flags&15u)!=15u))return 0;
 if((roles&EP_ROLE_STATE)&&!before&&!(flags&EP_ACTIVATE))return 0;
 if(m->target==T_MST&&(m->index==MST_CUTOFF||m->index==MST_RESO||(roles&EP_FILTER_MACRO))&&!(*source->project).sound.v[T_MST][0][MST_MODE]&&!(flags&EP_ACTIVATE))return 0;
 if(m->target==T_FX&&m->index==FX_DL_WEAR&&!(*source->project).sound.v[T_FX][0][FX_DL_TYPE]&&!(flags&EP_ACTIVATE))return 0;
 uint8_t choices[18];unsigned count=0;
 if(roles&EP_TAPE){
  unsigned type=(*source->project).sound.v[T_FX][0][FX_DL_TYPE],wear=(*source->project).sound.v[T_FX][0][FX_DL_WEAR];
  if(!type&&((flags&(EP_TYPES|EP_ACTIVATE))!=(EP_TYPES|EP_ACTIVATE)))return 0;
  unsigned low=wear>4?wear-4:0,high=wear+4<127?wear+4:127;
  for(unsigned v=low;v<=high;v++){
   unsigned primary=16+(v*111+63)/127;ep_patch patch;ep_make_patch_from(source,control,primary,&patch);if(!ep_patch_bounded_from(source,control,flags,&patch))continue;
   unsigned duplicate=0;for(unsigned i=0;i<count;i++)if(choices[i]==primary)duplicate=1;if(!duplicate)choices[count++]=(uint8_t)primary;
  }
  if(type&&((flags&(EP_TYPES|EP_ACTIVATE))==(EP_TYPES|EP_ACTIVATE))){ep_patch patch;ep_make_patch_from(source,control,0,&patch);if(ep_patch_bounded_from(source,control,flags,&patch))choices[count++]=0;}
 }else{
  unsigned low=before>m->step?before-m->step:0,high=before+m->step;if(high>m->maximum)high=m->maximum;
  if((roles&EP_ROLE_STATE)&&before&&!(flags&EP_ACTIVATE)&&low==0)low=1;
  for(unsigned value=low;value<=high;value++){
   if(value==before)continue;
   if((roles&EP_FILTER_MACRO)&&value>=60&&value<=68&&value!=64)continue;
   ep_patch patch;ep_make_patch_from(source,control,value,&patch);if(ep_patch_bounded_from(source,control,flags,&patch))choices[count++]=(uint8_t)value;
  }
 }
 if(!count)return 0;*after=choices[sr_rank(seed^0x8d6712a3u,control)%count];return 1;
}
static int ep_record_scope_from(const ep_source *source,unsigned record,unsigned block_context){
 if(!ep_source_valid(source)||record>=MX_RECORDS||MX_NODE_KIND(&mx_nodes[record])==2||!source->valid||!arrangement_song_valid(&(*source->project).arr.song)||(block_context>=192&&block_context!=255))return -1;const mx_node *r=&mx_nodes[record];unsigned context=0;
 if(block_context!=255){if(block_context>=(*source->project).arr.song.len)return -2;for(unsigned lane=0;lane<24;lane++)if((MX_NODE_LANES(r)&(1u<<lane))&&(*source->project).arr.song.bar[block_context].pat[lane<22?lane/11:lane-20]<32)context=1;if(!context)return -2;}
 int locked=mx_path(source->hierarchy,record,255);if(locked!=0)return locked;
 for(unsigned lane=0;lane<24;lane++)if(MX_NODE_LANES(r)&(1u<<lane)){
  for(unsigned pattern=0;pattern<32;pattern++)if(mx_raw(source->hierarchy,193+pattern)||mx_raw(source->hierarchy,225+pattern*24+lane))return 1;
  unsigned part=lane<22?lane/11:lane-20;
  for(unsigned block=0;block<(*source->project).arr.song.len;block++)if((*source->project).arr.song.bar[block].pat[part]<32){if(mx_raw(source->hierarchy,1+block))return 1;}
 }
 return 0;
}
static ep_source ep_live_source(void){return (ep_source){&proj,&extended_hierarchy_live,HIER_DATA_BYTES,HIERARCHY_VALID()};}
static unsigned ep_saved(unsigned c){ep_source s={&proj,&extended_hierarchy_live,HIER_DATA_BYTES,1};return ep_saved_from(&s,c);}
static void ep_make_patch(unsigned c,unsigned value,ep_patch *out){ep_source s={&proj,&extended_hierarchy_live,HIER_DATA_BYTES,1};ep_make_patch_from(&s,c,value,out);}
static int ep_propose(unsigned c,unsigned flags,uint32_t seed,uint8_t *after){ep_source s={&proj,&extended_hierarchy_live,HIER_DATA_BYTES,1};return ep_propose_from(&s,c,flags,seed,after);}
static int ep_record_scope(unsigned record,unsigned block){ep_source s=ep_live_source();return ep_record_scope_from(&s,record,block);}
static int ep_owner_valid(unsigned c){ep_source s={&proj,&extended_hierarchy_live,HIER_DATA_BYTES,1};return ep_owner_valid_from(&s,c);}
static int ep_patch_bounded(unsigned c,unsigned flags,const ep_patch *patch){ep_source s={&proj,&extended_hierarchy_live,HIER_DATA_BYTES,1};return ep_patch_bounded_from(&s,c,flags,patch);}
static int ep_live(unsigned control){
 ep_patch patch;ep_make_patch(control,ep_saved(control),&patch);
 for(unsigned i=0;i<patch.count;i++){
  unsigned logical=ep_logical(patch.record[i]);if(logical==267)continue;
  EP_METADATA_LOCAL(m,logical);int value=engine_profile_read(m->target,m->voice,m->index);if(value<0)return value;
  if((unsigned)value!=ep_saved(logical))return -1;
 }
 EP_METADATA_LOCAL(m,control);if(m->target==T_808&&m->voice<11){int selector=drum808_sound_selector(m->voice);if(selector>=0&&engine_profile_read(T_808,m->voice,(unsigned)selector)!=proj.sound.v[T_808][m->voice][selector])return -1;}
 return 0;
}
static X0X_CONTROL_SIZE int ep_snapshot_prepare_trace(const ep_source *source,const ep_recipe *q,const int8_t owners[EP_CONTROLS],ep_snapshot *snapshot,ep_report *report,pd_trace *trace){
 if(!ep_source_valid(source)||!q||!owners||!ep_source_output(source,snapshot,sizeof *snapshot)||!ep_source_output(source,report,sizeof *report)||ud_overlap(snapshot,sizeof *snapshot,report,sizeof *report)||ud_overlap(owners,EP_CONTROLS,snapshot,sizeof *snapshot)||ud_overlap(owners,EP_CONTROLS,report,sizeof *report))return VR_INVALID;
 ep_source view=*source;source=&view;ep_recipe recipe=*q;q=&recipe;
 unsigned selected=0;for(unsigned i=0;i<9;i++)selected|=q->selected[i];
 if(q->version!=1||!selected||(q->selected[8]&~0xfffu)||q->amount>64||q->flags>15||q->reserved||(q->block>=192&&q->block!=255))return VR_INVALID;
 if(q->block<192&&q->block>=(*source->project).arr.song.len)return VR_MISSING;
 for(unsigned i=0;i<9;i++)snapshot->eligible[i]=0;
 ep_report result={1,q->seed,0,0,0,0,0,0,0,0};
 for(unsigned control=0;control<EP_CONTROLS;control++){
  if(!ep_owner_valid_from(source,control)||ep_saved_from(source,control)>EP_METADATA_MAX(control))return VR_INVALID;
  if(!((q->selected[control>>5]>>(control&31))&1u))continue;
  int locked=ep_record_scope_from(source,ep_record(control),q->block);if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;if(locked){pd_emit(trace,PD_ENGINE,control,PD_LOCKED,0,65535,q->block);result.protected_controls++;continue;}
  if(!ep_propose_from(source,control,q->flags,q->seed,&snapshot->after[control])){pd_emit(trace,PD_ENGINE,control,PD_POLICY,0,65535,q->block);result.skipped++;continue;}
  int live=owners[control];if(live>0||live<-2)return VR_INVALID;if(live==-2){pd_emit(trace,PD_ENGINE,control,PD_UNAVAILABLE,0,65535,q->block);result.unavailable++;continue;}if(live<0){pd_emit(trace,PD_ENGINE,control,PD_BUSY,0,65535,q->block);return VR_BUSY;}
  snapshot->eligible[control>>5]|=1u<<(control&31);result.eligible++;
 }
 *report=result;return VR_OK;
}
static int ep_snapshot_prepare_from(const ep_source *source,const ep_recipe *q,const int8_t owners[EP_CONTROLS],ep_snapshot *snapshot,ep_report *report){return ep_snapshot_prepare_trace(source,q,owners,snapshot,report,0);}
static int ep_snapshot_prepare(const ep_recipe *q,ep_snapshot *snapshot,int8_t owners[EP_CONTROLS],ep_report *report){
 ep_source source=ep_live_source();for(unsigned c=0;c<EP_CONTROLS;c++)owners[c]=(int8_t)ep_live(c);
 return ep_snapshot_prepare_from(&source,q,owners,snapshot,report);
}

static X0X_CONTROL_SIZE void ep_ranked_trace(const ep_source *source,const ep_recipe *q,const ep_snapshot *snapshot,ep_change *out,ep_report *report,pd_trace *trace){
 uint32_t remaining[9],used[9]={0};for(unsigned i=0;i<9;i++)remaining[i]=snapshot->eligible[i];
 for(unsigned n=0;n<report->eligible;n++){
  unsigned best=EP_CONTROLS;uint32_t best_rank=0;
  for(unsigned control=0;control<EP_CONTROLS;control++)if((remaining[control>>5]>>(control&31))&1u){uint32_t rank=sr_rank(q->seed,control);if(best==EP_CONTROLS||rank<best_rank||(rank==best_rank&&control<best)){best=control;best_rank=rank;}}
  remaining[best>>5]&=~(1u<<(best&31));ep_patch patch;ep_make_patch_from(source,best,snapshot->after[best],&patch);unsigned conflict=0;
  for(unsigned i=0;i<patch.count;i++){unsigned id=ep_logical(patch.record[i]);if((used[id>>5]>>(id&31))&1u)conflict=1;}
  if(conflict){pd_emit(trace,PD_ENGINE,best,PD_CONFLICT,PD_ALIAS,65535,q->block);report->conflicts++;continue;}if(report->changed>=q->amount){pd_emit(trace,PD_ENGINE,best,PD_BUDGET,q->amount,65535,q->block);continue;}
  for(unsigned i=0;i<patch.count;i++){unsigned id=ep_logical(patch.record[i]);used[id>>5]|=1u<<(id&31);report->fields_changed+=(uint16_t)(ep_saved_from(source,id)!=patch.value[i]);}
  if(out)out[report->changed]=(ep_change){(uint16_t)best,(uint8_t)ep_saved_from(source,best),snapshot->after[best]};report->changed++;pd_emit(trace,PD_ENGINE,best,PD_CHANGED,snapshot->after[best],65535,q->block);
 }
}
static void ep_ranked_from(const ep_source *source,const ep_recipe *q,const ep_snapshot *snapshot,ep_change *out,ep_report *report){ep_ranked_trace(source,q,snapshot,out,report,0);}
static void ep_ranked(const ep_recipe *q,const ep_snapshot *snapshot,ep_change *out,ep_report *report){ep_source s=ep_live_source();ep_ranked_from(&s,q,snapshot,out,report);}
static int ep_admit(const ep_recipe *q){if(!q||!variant_valid(&proj.variant))return VR_INVALID;pg_recipe unused={0};return pg_admit(&unused);}
POLY_COLD int ui_engine_profile_preview(const ep_recipe *recipe,ep_change *out,unsigned capacity,ep_report *report,pg_witness *witness){
 if(!report||!witness)return VR_INVALID;int result=ep_admit(recipe);if(result!=VR_OK)return result;ep_recipe q=*recipe;ep_report checked;
 ep_snapshot *snapshot=(ep_snapshot *)ui_project_stage(sizeof(ep_snapshot)+EP_CONTROLS);if(!snapshot)return VR_BUSY;if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 result=ep_snapshot_prepare(&q,snapshot,(int8_t *)(snapshot+1),&checked);if(result!=VR_OK)goto finish;ep_report initial=checked;ep_ranked(&q,snapshot,0,&checked);
 if(checked.changed>capacity||(checked.changed&&!out)){result=VR_FULL;goto finish;}
 ep_ranked(&q,snapshot,out,&initial);*report=initial;*witness=ep_current(&q);result=VR_OK;
finish:ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_engine_profile_apply(const ep_recipe *recipe,const pg_witness *witness,ep_report *report){
 if(!witness||!report)return VR_INVALID;int result=ep_admit(recipe);if(result!=VR_OK)return result;ep_recipe q=*recipe;pg_witness expected=*witness;ep_report checked;
 if(!ep_matches(&q,&expected))return SG_APPLY_STALE;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+64*sizeof(ep_change)+sizeof(ep_snapshot)+EP_CONTROLS);if(!candidate)return VR_BUSY;
 ep_change *changes=(ep_change *)((uint8_t *)candidate+sizeof(project_t));ep_snapshot *snapshot=(ep_snapshot *)(changes+64);
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}if(!ep_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 result=ep_snapshot_prepare(&q,snapshot,(int8_t *)(snapshot+1),&checked);if(result!=VR_OK)goto finish;ep_ranked(&q,snapshot,changes,&checked);
 if(!checked.changed){*report=checked;goto finish;}*candidate=proj;unsigned selectors=0,words=0;
 for(unsigned i=0;i<checked.changed;i++){
  unsigned control=changes[i].control;EP_METADATA_LOCAL(m,control);ep_patch patch;ep_make_patch(control,changes[i].after,&patch);
  for(unsigned j=0;j<patch.count;j++)*((uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[patch.record[j]]))=patch.value[j];
  if(m->target==T_808&&m->voice<11&&(int)m->index==drum808_sound_selector(m->voice))selectors|=1u<<m->voice;
 }
 for(unsigned voice=0;voice<11;voice++)if(selectors&(1u<<voice))words+=(unsigned)engine_nparams(T_808,(int)voice);
 for(unsigned i=0;i<checked.changed;i++){EP_METADATA_LOCAL(m,changes[i].control);if(m->target==T_808&&(selectors&(1u<<m->voice)))continue;words+=changes[i].control==267?2:1;}
 if(engine_queue_space()<words){result=VR_BUSY;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);proj=*candidate;
 for(unsigned voice=0;voice<11;voice++)if(selectors&(1u<<voice)){int selector=drum808_sound_selector((int)voice);engine_set(T_808,(int)voice,selector,proj.sound.v[T_808][voice][selector]);for(int i=0;i<engine_nparams(T_808,(int)voice);i++)if(i!=selector)engine_set(T_808,(int)voice,i,proj.sound.v[T_808][voice][i]);}
 for(unsigned i=0;i<checked.changed;i++){
  unsigned control=changes[i].control;EP_METADATA_LOCAL(m,control);if(m->target==T_808&&(selectors&(1u<<m->voice)))continue;
  if(control==267){engine_set(T_FX,0,FX_DL_TYPE,proj.sound.v[T_FX][0][FX_DL_TYPE]);engine_set(T_FX,0,FX_DL_WEAR,proj.sound.v[T_FX][0][FX_DL_WEAR]);}
  else engine_set(m->target,m->voice,m->index,changes[i].after);
 }
 UI_GENERATED_MARK();UI_GENERATED_TOUCH();*report=checked;result=VR_OK;
finish:ui_project_stage_finish(0);return result;
}
