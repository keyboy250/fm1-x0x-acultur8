#include "generator_setting_recipe.h"
/* Stopped saved configuration edits only. Stored notes, timing and the live
 * mutation stream remain unchanged; ordinary manual controls stay independent. */
static uint32_t gs_hash(const gs_recipe *q){uint32_t hash=2166136261u;const uint8_t *p=(const uint8_t *)q;for(unsigned i=0;i<sizeof *q;i++)hash=(hash^p[i])*16777619u;return hash;}
static pg_witness gs_current(const gs_recipe *q){return (pg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,scoped_lock_revision,gs_hash(q)};}
static int gs_matches(const gs_recipe *q,const pg_witness *w){pg_witness now=gs_current(q);return !memcmp(&now,w,sizeof now);}
static int gs_cfg_valid(const tb3po_cfg_t *g){return g->density<=100&&g->accent<=100&&g->slide<=100&&g->oct_range>=1&&g->oct_range<=3&&g->root<=11&&g->scale<TB3PO_NSCALES&&g->base_oct<=4&&g->mutate_bars<=16;}
static unsigned gs_record(unsigned slot,unsigned field){return 267u+24u*9u+slot*9u+field;}
static uint32_t gs_value_from(const project_t *source,const mx_table *locks,unsigned slot,unsigned field){const tb3po_cfg_t *g=&(*source).pat[slot/2].bass[slot%2].gen;return field<8?((const uint8_t *)g)[field]:g->seed;}
static int gs_context_locked_from(const project_t *source,const mx_table *locks,unsigned record,unsigned slot,unsigned field,unsigned block){
 int locked=mx_path(locks,record,block);if(locked!=0)return locked;
 if(field==8){
  sg_lock path[6];if(!sl_runtime_path(&(*source).synth.locks,block,slot/2,slot%2,path))return -1;
  for(unsigned i=0;i<6;i++)if(path[i].fields&(SG_SCOPE|SG_SEED))return 1;
 }
 return 0;
}
static int gs_locked_from(const project_t *source,const mx_table *locks,const gs_recipe *q,unsigned slot){
 unsigned record=gs_record(slot,q->field),pattern=slot/2,bass=slot%2;
 if(record>=MX_RECORDS)return -1;
 const mx_node *node=&mx_nodes[record];
 const uint8_t *cell=q->field<8?(const uint8_t *)&(*source).pat[pattern].bass[bass].gen+q->field:(const uint8_t *)&(*source).pat[pattern].bass[bass].gen.seed;
 if(MX_NODE_KIND(node)!=2||MX_NODE_PATTERN(node)!=pattern||MX_NODE_LANE(node)!=22+bass||MX_NODE_WIDTH(node)!=(q->field<8?1:4)||MX_NODE_OFFSET(node)!=(unsigned)(cell-(uint8_t *)&(*source)))return -1;
 if((q->field==4||q->field==5)&&(*source).synth.locks.key_scale_lock)return 1;
 int locked=gs_context_locked_from(source,locks,record,slot,q->field,q->block);if(locked!=0)return locked;
 /* A stored pattern is shared by every referencing arrangement block. */
 for(unsigned block=0;block<(*source).arr.song.len;block++)if((*source).arr.song.bar[block].pat[PART_303A+bass]==pattern){locked=gs_context_locked_from(source,locks,record,slot,q->field,block);if(locked!=0)return locked;}
 return 0;
}
static X0X_CONTROL_SIZE int gs_plan_trace(const project_t *source,const mx_table *locks,const gs_recipe *q,gs_change *out,unsigned capacity,gs_report *report,pd_trace *trace){
 if(!source||!locks||!q||!planning_output_ranges(source,locks,sizeof *locks,out,capacity<64?capacity*sizeof *out:64*sizeof *out,report,sizeof *report)||!mx_valid(locks)||!arrangement_song_valid(&source->arr.song))return VR_INVALID;
 gs_recipe recipe=*q;q=&recipe;
 if(q->version!=1||!(q->selected[0]|q->selected[1])||q->field>8||q->amount>64||(q->block>=192&&q->block!=255)||q->flags>7)return VR_INVALID;
 if(q->block<192&&q->block>=(*source).arr.song.len)return VR_MISSING;
 uint32_t eligible[2]={0,0};gs_report result={1,q->seed,0,0,0,0};
 for(unsigned slot=0;slot<64;slot++)if((q->selected[slot>>5]>>(slot&31))&1u){
  if(!gs_cfg_valid(&(*source).pat[slot/2].bass[slot%2].gen))return VR_INVALID;
  if(q->block<192&&(*source).arr.song.bar[q->block].pat[PART_303A+slot%2]!=slot/2)return VR_MISSING;
  int locked=gs_locked_from(source,locks,q,slot);if(locked<0)return VR_INVALID;if(locked){pd_emit(trace,PD_GENERATOR,slot*9+q->field,PD_LOCKED,0,slot/2,q->block);result.protected_settings++;continue;}
  uint32_t value;int proposed=gs_proposal(q->field,gs_value_from(source,locks,slot,q->field),q->seed,slot,q->flags,&value);if(proposed<0)return VR_INVALID;
  if(!proposed){pd_emit(trace,PD_GENERATOR,slot*9+q->field,PD_POLICY,0,slot/2,q->block);result.skipped++;continue;}eligible[slot>>5]|=1u<<(slot&31);result.eligible++;
 }
 result.changed=result.eligible<q->amount?result.eligible:q->amount;
 if(result.changed>capacity||(result.changed&&!out))return VR_FULL;
 for(unsigned slot=0;slot<64;slot++)if((eligible[slot>>5]>>(slot&31))&1u){
  uint32_t rank=sr_rank(q->seed,slot);unsigned position=0;
  for(unsigned other=0;other<64;other++)if(other!=slot&&((eligible[other>>5]>>(other&31))&1u)){uint32_t competing=sr_rank(q->seed,other);if(competing<rank||(competing==rank&&other<slot))position++;}
  if(position<result.changed){uint32_t value;(void)gs_proposal(q->field,gs_value_from(source,locks,slot,q->field),q->seed,slot,q->flags,&value);out[position]=(gs_change){gs_value_from(source,locks,slot,q->field),value,(uint8_t)slot,{0,0,0}};pd_emit(trace,PD_GENERATOR,slot*9+q->field,PD_CHANGED,value,slot/2,q->block);}else pd_emit(trace,PD_GENERATOR,slot*9+q->field,PD_BUDGET,q->amount,slot/2,q->block);
 }
 *report=result;return VR_OK;
}
static int gs_plan_from(const project_t *source,const mx_table *locks,const gs_recipe *q,gs_change *out,unsigned capacity,gs_report *report){return gs_plan_trace(source,locks,q,out,capacity,report,0);}
static uint32_t gs_value(unsigned slot,unsigned field){return gs_value_from(&proj,&extended_hierarchy_live,slot,field);}
static int gs_plan(const gs_recipe *q,gs_change *out,unsigned capacity,gs_report *report){return gs_plan_from(&proj,&extended_hierarchy_live,q,out,capacity,report);}
static int gs_admit(const gs_recipe *q){if(!q||!variant_valid(&proj.variant))return VR_INVALID;pg_recipe unused={0};return pg_admit(&unused);}
POLY_COLD int ui_generator_settings_preview(const gs_recipe *recipe,gs_change *out,unsigned capacity,gs_report *report,pg_witness *witness){
 if(!report||!witness)return VR_INVALID;int result=gs_admit(recipe);if(result!=VR_OK)return result;gs_recipe q=*recipe;gs_report checked;
 if(!engine_transport_reserve())return VR_BUSY;
 if(pg_reserved_busy()){engine_transport_release();return VR_BUSY;}
 result=gs_plan(&q,out,capacity,&checked);if(result==VR_OK){*report=checked;*witness=gs_current(&q);}engine_transport_release();return result;
}
POLY_COLD int ui_generator_settings_apply(const gs_recipe *recipe,const pg_witness *witness,gs_report *report){
 if(!witness||!report)return VR_INVALID;int result=gs_admit(recipe);if(result!=VR_OK)return result;gs_recipe q=*recipe;pg_witness expected=*witness;gs_report checked;
 if(!gs_matches(&q,&expected))return SG_APPLY_STALE;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t)+64*sizeof(gs_change));if(!candidate)return VR_BUSY;
 if(pg_reserved_busy()){result=VR_BUSY;goto finish;}if(!gs_matches(&q,&expected)){result=SG_APPLY_STALE;goto finish;}
 gs_change *changes=(gs_change *)((uint8_t *)candidate+sizeof(project_t));result=gs_plan(&q,changes,64,&checked);if(result!=VR_OK)goto finish;
 if(!checked.changed){*report=checked;goto finish;}
 *candidate=proj;
 for(unsigned i=0;i<checked.changed;i++){
  unsigned slot=changes[i].slot;tb3po_cfg_t *g=&candidate->pat[slot/2].bass[slot%2].gen;
  if(q.field<8)((uint8_t *)g)[q.field]=(uint8_t)changes[i].after;else g->seed=changes[i].after;
  if(!gs_cfg_valid(g)){result=VR_INVALID;goto finish;}
 }
 if(UI_GENERATED_FULL(candidate)){result=VR_FULL;goto finish;}
 UI_GENERATED_COMMIT(candidate);
 for(unsigned i=0;i<checked.changed;i++){unsigned slot=changes[i].slot;if(q.field!=G_MUT&&slot/2==seq.ppat[PART_303A+slot%2])ui.gen_stale[slot%2]=1;}
 UI_GENERATED_TOUCH();*report=checked;result=VR_OK;
finish:ui_project_stage_finish(0);return result;
}
