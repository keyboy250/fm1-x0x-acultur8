#include "planning_trace.h"
/* Private main-loop API. No wire registration, CC IDs or new saved fields. */
#include "progression_plan.h"
#include "planning_output_ranges.inc"
typedef struct {uint32_t project,revision,epoch,locks,recipe;} pg_witness;
static uint32_t pg_recipe_hash(const pg_recipe *q){
 uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;
 for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;
}
static int pg_admit(const pg_recipe *q){
 if(!q||!wider_lock_ready||!HIERARCHY_VALID()||!synth_project_valid(&proj.synth)||
    !arrangement_valid(&proj.variant.arrangement)||!arrangement_song_valid(&proj.arr.song))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||UI_GENERATED_OWNER_BUSY()||engine_synth_busy(0)||engine_synth_busy(1))return VR_BUSY;
 return VR_OK;
}
static int pg_reserved_busy(void){return engine_queue_read()!=engine_queue_written()||engine_synth_busy(0)||engine_synth_busy(1);}
static pg_witness pg_current(const pg_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,pg_recipe_hash(q)};}
static int pg_matches(const pg_recipe *q,const pg_witness *w){pg_witness now=pg_current(q);return !memcmp(w,&now,sizeof now);}
static unsigned pg_degree_mask_from(const project_t *source){
 const arrangement_settings_t *a=&(*source).variant.arrangement;unsigned mask=1;
 for(unsigned degree=1;degree<=7;degree++){harmony_spec_t spec={a->key,a->mode,degree,a->parent};harmony_triad_t chord;if(harmony_resolve(&spec,60,0,127,&chord))mask|=1u<<degree;}
 return mask;
}
static X0X_CONTROL_SIZE int pg_native_plan_trace(const project_t *source,const mh_table *locks,const pg_recipe *q,pg_change *out,unsigned capacity,pg_report *report,pd_trace *trace){
 if(!source||!locks||!q||!planning_output_ranges(source,locks,sizeof *locks,out,capacity<192?capacity*sizeof *out:192*sizeof *out,report,sizeof *report)||!arrangement_valid(&source->variant.arrangement)||!arrangement_song_valid(&source->arr.song))return VR_INVALID;
 pg_recipe recipe=*q;q=&recipe;
 int result=pg_plan_strided_trace((*source).variant.arrangement.degree,&(*source).arr.song.bar[0].mute,(*source).arr.song.len,pg_degree_mask_from(source),sizeof(song_bar_t),locks,q,out,capacity,report,trace);
 return result==1?VR_OK:result==-2?VR_FULL:VR_INVALID;
}
static int pg_native_plan_from(const project_t *source,const mh_table *locks,const pg_recipe *q,pg_change *out,unsigned capacity,pg_report *report){return pg_native_plan_trace(source,locks,q,out,capacity,report,0);}
static unsigned pg_degree_mask(void){return pg_degree_mask_from(&proj);}
static int pg_native_plan(const pg_recipe *q,pg_change *out,unsigned capacity,pg_report *report){return pg_native_plan_from(&proj,&hierarchy_live,q,out,capacity,report);}
POLY_COLD int ui_progression_preview(const pg_recipe *recipe,pg_change *out,unsigned capacity,pg_report *report,pg_witness *witness){
 if(!report||!witness)return VR_INVALID;int result=pg_admit(recipe);if(result!=VR_OK)return result;
 pg_recipe q=*recipe;pg_report checked;
 if(!engine_transport_reserve())return VR_BUSY;
 if(pg_reserved_busy()){engine_transport_release();return VR_BUSY;}
 result=pg_native_plan(&q,out,capacity,&checked);
 if(result==VR_OK){*report=checked;*witness=pg_current(&q);}
 engine_transport_release();return result;
}
POLY_COLD int ui_progression_apply(const pg_recipe *recipe,const pg_witness *witness,pg_report *report){
 if(!witness||!report)return VR_INVALID;int result=pg_admit(recipe);if(result!=VR_OK)return result;
 pg_recipe q=*recipe;pg_witness expected=*witness;pg_report checked;
 if(!pg_matches(&q,&expected))return SG_APPLY_STALE;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+192*sizeof(pg_change));if(!candidate)return VR_BUSY;
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 if(!pg_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 pg_change *changes=(pg_change *)((uint8_t *)candidate+sizeof(project_t));
 result=pg_native_plan(&q,changes,192,&checked);if(result!=VR_OK)goto finish;
 if(!checked.changed){*report=checked;goto finish;}
 *candidate=proj;
 for(unsigned i=0;i<checked.changed;i++){
  unsigned block=changes[i].block;
  pg_pack_change(&candidate->variant.arrangement.degree[block],&candidate->arr.song.bar[block].mute,&candidate->variant.arrangement.flags,q.field,changes[i].after);
 }
 if(!variant_valid(&candidate->variant)||!arrangement_song_valid(&candidate->arr.song)){result=VR_INVALID;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 UI_GENERATED_COMMIT(candidate);
 engine_arrangement_refresh(&proj.variant.arrangement);UI_GENERATED_TOUCH();*report=checked;
finish:
 ui_project_stage_finish(0);return result;
}
