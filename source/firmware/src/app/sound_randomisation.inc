#include "sound_recipe.h"
/* Offsets are checked against the real native descriptor, never UI labels only. */
typedef struct {uint16_t offset;uint8_t target,voice,index,selector;} sr_owner;
typedef char sr_project_offsets_fit[(sizeof(project_t)<=65535u)?1:-1];
static int sr_name_equal(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int sr_resolve(unsigned lane,unsigned field,sr_owner *out){
 if(!out||lane>=24||field>5)return -1;
 if(field>=4&&(lane>=22||(field==5&&lane==5)))return 0;
 sr_owner owner={0,255,(uint8_t)lane,(uint8_t)field,255};
 if(field<2){owner.offset=(uint16_t)((uint8_t *)&proj.variant.strip[lane]+(field?__builtin_offsetof(sound_strip_config_t,lowpass_hz):__builtin_offsetof(sound_strip_config_t,highpass_hz))-(uint8_t *)&proj);}
 else{
  owner.target=(uint8_t)(lane<11?T_909:lane<22?T_808:T_MIX);owner.voice=(uint8_t)(lane<22?lane%11:lane-20);owner.index=255;
  const char *name=field==2?(lane<22?"Rev":"REV"):field==3?(lane<22?"Dly":"DLY"):field==4?"Tune":lane==6?"Tail":"Decay";
  for(int i=0;i<engine_nparams(owner.target,owner.voice);i++){
   const x0x_param_t *p=engine_param(owner.target,owner.voice,i);if(!p||!xp_name(p))return -1;
   if(sr_name_equal(xp_name(p),name)){if(owner.index!=255||xp_max(p)!=127)return -1;owner.index=(uint8_t)i;}
  }
  if(owner.index==255)return -1;
  if(owner.target==T_808){int selector=drum808_sound_selector(owner.voice);if(selector>=0)owner.selector=(uint8_t)selector;}
  owner.offset=(uint16_t)(&proj.sound.v[owner.target][owner.voice][owner.index]-(uint8_t *)&proj);
 }
 *out=owner;return 1;
}
static uint32_t sr_recipe_hash(const sr_recipe *q){uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;return h;}
static pg_witness sr_current(const sr_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,sr_recipe_hash(q)};}
static int sr_matches(const sr_recipe *q,const pg_witness *w){pg_witness now=sr_current(q);return !memcmp(&now,w,sizeof now);}
static int sr_snapshot(const sr_recipe *q,sr_cell rows[24]){
 if(q->version!=1||!q->selected||(q->selected&0xff000000u)||q->field>5||q->amount>24||q->include>1||q->reserved||
    (q->field>=4&&((q->selected&0xc00000u)||q->amount>22)))return VR_INVALID;
 for(unsigned lane=0;lane<24;lane++){
  sr_owner owner;int supported=sr_resolve(lane,q->field,&owner);if(supported<0)return VR_INVALID;
  rows[lane]=(sr_cell){0,0,0};if(!supported)continue;
  int locked=
#ifdef X0X_EXTENDED_HIERARCHY
 ui_extended_sound_path(lane,q->field);
#else
 mh_sound_path(&hierarchy_live,lane,q->field);
#endif
if(locked<0)return VR_INVALID;
  unsigned value=q->field<2?(unsigned)variant_field_get(&proj.variant.strip[lane],q->field):*((uint8_t *)&proj+owner.offset);
  unsigned enabled=q->field<2?(proj.variant.strip[lane].flags&(1u|(2u<<q->field)))==(1u|(2u<<q->field)):q->field<4?value!=0:1;
  rows[lane]=(sr_cell){(uint16_t)value,(uint8_t)(SR_AVAILABLE|(locked?SR_LOCKED:0)|(enabled?SR_ENABLED:0)),0};
  if((q->selected&(1u<<lane))&&!locked&&(q->include||enabled)){
   if(engine_sound_edit_read(lane,q->field,owner.index)!=(int)value)return VR_BUSY;
#ifdef X0X_STRIP_PROFILES
   /* Cutoff Apply publishes the complete strip owner. A different desired
    * flag/limiter pot must not be overwritten from a stale saved mirror. */
   if(q->field<2){sound_strip_config_t live;if(!engine_strip_profile_read(lane,&live)||memcmp(&live,&proj.variant.strip[lane],sizeof live))return VR_BUSY;}
#endif
   if(owner.selector!=255&&engine_sound_edit_read(lane,q->field,owner.selector)!=proj.sound.v[owner.target][owner.voice][owner.selector])return VR_BUSY;
  }
 }
 return VR_OK;
}
static int sr_admit(const sr_recipe *q){
 if(!q||!variant_valid(&proj.variant))return VR_INVALID;
 pg_recipe dummy={0};return pg_admit(&dummy);
}
POLY_COLD int ui_sound_preview(const sr_recipe *recipe,sr_change *out,unsigned capacity,sr_report *report,pg_witness *witness){
 if(!report||!witness)return VR_INVALID;int result=sr_admit(recipe);if(result!=VR_OK)return result;
 sr_recipe q=*recipe;sr_report checked;sr_cell *rows=(sr_cell *)ui_project_stage(24*sizeof(sr_cell));if(!rows)return VR_BUSY;
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 result=sr_snapshot(&q,rows);if(result!=VR_OK)goto finish;
 int planned=sr_plan(&q,rows,out,capacity,&checked);result=planned==1?VR_OK:planned==-2?VR_FULL:VR_INVALID;
 if(result==VR_OK){*report=checked;*witness=sr_current(&q);}
finish:ui_project_stage_finish(0);return result;
}
POLY_COLD int ui_sound_apply(const sr_recipe *recipe,const pg_witness *witness,sr_report *report){
 if(!witness||!report)return VR_INVALID;int result=sr_admit(recipe);if(result!=VR_OK)return result;
 sr_recipe q=*recipe;pg_witness expected=*witness;sr_report checked;
 if(!sr_matches(&q,&expected))return SG_APPLY_STALE;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+24*sizeof(sr_cell)+24*sizeof(sr_change));if(!candidate)return VR_BUSY;
 sr_cell *rows=(sr_cell *)((uint8_t *)candidate+sizeof(project_t));sr_change *changes=(sr_change *)(rows+24);
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}
 if(!sr_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 result=sr_snapshot(&q,rows);if(result!=VR_OK)goto finish;
 int planned=sr_plan(&q,rows,changes,24,&checked);if(planned!=1){result=VR_INVALID;goto finish;}
 if(!checked.changed){*report=checked;result=VR_OK;goto finish;}
 unsigned queue_words=checked.changed*(q.field<2?VP_COUNT:1u);if(engine_queue_space()<queue_words){result=VR_BUSY;goto finish;}
 *candidate=proj;
 for(unsigned i=0;i<checked.changed;i++){
  sr_owner owner;if(sr_resolve(changes[i].lane,q.field,&owner)!=1){result=VR_INVALID;goto finish;}
  if(q.field<2){if(!variant_field_set(&candidate->variant.strip[changes[i].lane],q.field,changes[i].after)||!engine_strip_restore_prepare(changes[i].lane,&candidate->variant.strip[changes[i].lane])){result=VR_BUSY;goto finish;}}
  else *((uint8_t *)candidate+owner.offset)=(uint8_t)changes[i].after;
 }
 if(!variant_valid(&candidate->variant)){result=VR_INVALID;goto finish;}
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 undo_commit(&undo);
 /* Main is the only queue producer; the audio consumer can only add space.
  * Every refusal happened above, before any journal or project publication. */
 for(unsigned i=0;i<checked.changed;i++){
  unsigned lane=changes[i].lane;sr_owner owner;(void)sr_resolve(lane,q.field,&owner);
  if(q.field<2)engine_strip_restore_commit(lane,&candidate->variant.strip[lane]);
  else{*((uint8_t *)&proj+owner.offset)=(uint8_t)changes[i].after;engine_set(owner.target,owner.voice,owner.index,changes[i].after);}
 }
 UI_GENERATED_MARK();
 UI_GENERATED_TOUCH();*report=checked;result=VR_OK;
finish:ui_project_stage_finish(0);return result;
}
