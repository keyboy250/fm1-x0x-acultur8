#if !defined(X0X_ENGINE_PROFILES) || !defined(X0X_EXTENDED_HIERARCHY)
#error Strip profiles require the qualified shared-scope and extended-lock backend
#endif
#include "strip_profile_recipe.h"
static unsigned sp_record(unsigned lane,unsigned field){return 267+lane*9+field;}
static unsigned sp_config_value(const sound_strip_config_t *config,unsigned field){return field<5?(unsigned)variant_field_get(config,(int)field):(config->flags>>(field-5))&1u;}
static int sp_set(sound_strip_config_t *config,unsigned field,unsigned value){
 if(field<5)return variant_field_set(config,(int)field,(int)value);
 if(field>=9||value>1)return 0;unsigned mask=1u<<(field-5);sound_strip_config_t candidate=*config;
 candidate.flags=(uint8_t)((candidate.flags&~mask)|(value?mask:0));if(!sound_strip_config_valid(&candidate))return 0;*config=candidate;return 1;
}
static int sp_owner_valid_from(const ep_source *source,unsigned lane,unsigned field){
 static const uint8_t offsets[9]={0,2,4,5,6,7,7,7,7};
 const mx_node *r=&mx_nodes[sp_record(lane,field)];
 return MX_NODE_KIND(r)==1&&MX_NODE_LANES(r)==(1u<<lane)&&MX_NODE_LANE(r)==lane&&MX_NODE_WIDTH(r)==(field<2?2:1)&&MX_NODE_MASK(r)==(field<5?255:1u<<(field-5))&&MX_NODE_OFFSET(r)==(unsigned)((uint8_t *)&(*source->project).variant.strip[lane]+offsets[field]-(uint8_t *)&(*source->project));
}
static int sp_owner_valid(unsigned lane,unsigned field){ep_source s=ep_live_source();return sp_owner_valid_from(&s,lane,field);}
static uint32_t sp_hash(const sp_recipe *q){uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;}
static pg_witness sp_current(const sp_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,sp_hash(q)};}
static int sp_matches(const sp_recipe *q,const pg_witness *w){pg_witness now=sp_current(q);return !memcmp(&now,w,sizeof now);}
static int sp_active(const sound_strip_config_t *config,unsigned field){
 unsigned flags=config->flags;if(field==5)return 1;if(!(flags&SOUND_STRIP_ENABLED))return 0;
 if(field<2)return !!(flags&(SOUND_STRIP_HIGHPASS<<field));
 if(field==3||field==4)return !!(flags&SOUND_STRIP_LIMITER);return 1;
}
static X0X_CONTROL_SIZE int sp_snapshot_trace(const ep_source *source,const sp_recipe *q,const int8_t owners[24],sr_cell rows[24],pd_trace *trace){
 if(!ep_source_valid(source)||!owners||!ep_source_output(source,rows,24*sizeof *rows)||ud_overlap(owners,24,rows,24*sizeof *rows)||!sp_valid_recipe(q))return VR_INVALID;ep_source view=*source;source=&view;sp_recipe recipe=*q;q=&recipe;if(q->block<192&&q->block>=(*source->project).arr.song.len)return VR_MISSING;
 for(unsigned lane=0;lane<24;lane++){
  if(!sp_owner_valid_from(source,lane,q->field))return VR_INVALID;
  int locked=(q->selected&(1u<<lane))?ep_record_scope_from(source,sp_record(lane,q->field),q->block):0;if(locked<0)return locked==-2?VR_MISSING:VR_INVALID;
  const sound_strip_config_t *saved=&(*source->project).variant.strip[lane];unsigned active=(unsigned)sp_active(saved,q->field);
  rows[lane]=(sr_cell){(uint16_t)sp_config_value(saved,q->field),(uint8_t)(SR_AVAILABLE|(locked?SR_LOCKED:0)|(active?SR_ENABLED:0)),0};
  if((q->selected&(1u<<lane))&&!locked&&sp_policy(q)&&((q->flags&SP_DORMANT)||active)){
   if(owners[lane]!=0){pd_emit(trace,PD_STRIP,lane*9+q->field,PD_BUSY,(uint32_t)(int32_t)owners[lane],65535,q->block);return VR_BUSY;}
  }
 }
 return VR_OK;
}
static int sp_snapshot_from(const ep_source *source,const sp_recipe *q,const int8_t owners[24],sr_cell rows[24]){return sp_snapshot_trace(source,q,owners,rows,0);}
static int sp_snapshot(const sp_recipe *q,sr_cell rows[24],int8_t owners[24]){
 ep_source source=ep_live_source();for(unsigned lane=0;lane<24;lane++){sound_strip_config_t live;owners[lane]=engine_strip_profile_read(lane,&live)&&!memcmp(&live,&proj.variant.strip[lane],sizeof live)?0:-1;}
 return sp_snapshot_from(&source,q,owners,rows);
}
static int sp_admit(const sp_recipe *q){if(!q||!variant_valid(&proj.variant))return VR_INVALID;pg_recipe unused={0};return pg_admit(&unused);}
POLY_COLD int ui_strip_profile_preview(const sp_recipe *recipe,sp_change *out,unsigned capacity,sp_report *report,pg_witness *witness){
 if(!report||!witness)return VR_INVALID;int result=sp_admit(recipe);if(result!=VR_OK)return result;sp_recipe q=*recipe;sp_report checked;
 sr_cell *rows=(sr_cell *)ui_project_stage(24*sizeof(sr_cell)+24);if(!rows)return VR_BUSY;if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 result=sp_snapshot(&q,rows,(int8_t *)(rows+24));if(result!=VR_OK)goto finish;int planned=sp_plan(&q,rows,out,capacity,&checked);result=planned==1?VR_OK:planned==-2?VR_FULL:VR_INVALID;
 if(result==VR_OK){*report=checked;*witness=sp_current(&q);}
finish:ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_strip_profile_apply(const sp_recipe *recipe,const pg_witness *witness,sp_report *report){
 if(!witness||!report)return VR_INVALID;int result=sp_admit(recipe);if(result!=VR_OK)return result;sp_recipe q=*recipe;pg_witness expected=*witness;sp_report checked;
 if(!sp_matches(&q,&expected))return SG_APPLY_STALE;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+24*sizeof(sr_cell)+24*sizeof(sp_change)+24);if(!candidate)return VR_BUSY;
 sr_cell *rows=(sr_cell *)((uint8_t *)candidate+sizeof(project_t));sp_change *changes=(sp_change *)(rows+24);
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}if(!sp_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 result=sp_snapshot(&q,rows,(int8_t *)(changes+24));if(result!=VR_OK)goto finish;int planned=sp_plan(&q,rows,changes,24,&checked);if(planned!=1){result=VR_INVALID;goto finish;}
 if(!checked.changed){*report=checked;result=VR_OK;goto finish;}if(engine_queue_space()<checked.changed*VP_COUNT){result=VR_BUSY;goto finish;}
 *candidate=proj;
 for(unsigned i=0;i<checked.changed;i++){
  unsigned lane=changes[i].lane;
  if(!sp_set(&candidate->variant.strip[lane],q.field,changes[i].after)||!engine_strip_restore_prepare(lane,&candidate->variant.strip[lane])){result=VR_BUSY;goto finish;}
 }
 if(!variant_valid(&candidate->variant)){result=VR_INVALID;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);
 for(unsigned i=0;i<checked.changed;i++){unsigned lane=changes[i].lane;engine_strip_restore_commit(lane,&candidate->variant.strip[lane]);}
 UI_GENERATED_MARK();UI_GENERATED_TOUCH();*report=checked;result=VR_OK;
finish:ui_project_stage_finish(0);return result;
}
