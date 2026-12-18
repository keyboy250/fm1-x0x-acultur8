/* Private storage/control qualification API. New operation binding remains
 * explicitly separate; no public wire capability or CC assignment is added. */
#ifdef X0X_ENGINE_PROFILES
static int ep_record_scope(unsigned record,unsigned block_context);
#endif
POLY_COLD int ui_extended_lock_get(unsigned id){return HIERARCHY_VALID()?mx_get(&extended_hierarchy_live,id):-1;}
POLY_COLD int ui_extended_lock_path(unsigned record,unsigned block){
#ifdef X0X_ENGINE_PROFILES
 if(record>=MX_RECORDS)return -1;if(MX_NODE_KIND(&mx_nodes[record])!=2)return ep_record_scope(record,block);
#endif
 return mx_path(&extended_hierarchy_live,record,block);
}
static int ui_extended_sound_path(unsigned lane,unsigned field){
 unsigned id;if(!mh_index(MH_SOUND_PARAMETER,0,lane,field,&id))return -1;
 for(unsigned record=0;record<MX_RECORDS;record++)if(MX_NODE_ID(&mx_nodes[record])==id){
#ifdef X0X_ENGINE_PROFILES
 return ep_record_scope(record,255);
#else
 return mx_path(&extended_hierarchy_live,record,255);
#endif
 }
 return -1;
}
POLY_COLD int ui_extended_lock_set(unsigned id,unsigned value){
 int prior=mx_get(&extended_hierarchy_live,id);if(!HIERARCHY_VALID()||prior<0||value>1||!synth_project_valid(&proj.synth))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||scoped_lock_revision==UINT32_MAX||UI_GENERATED_OWNER_BUSY())return VR_BUSY;
 if((unsigned)prior==value)return VR_OK;
 if(UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
 if(!engine_transport_reserve())return VR_BUSY;
 if(engine_queue_read()!=engine_queue_written()){engine_transport_release();return VR_BUSY;}
 undo_commit(&undo);(void)mx_put(&extended_hierarchy_live,id,value);scoped_locks_changed();undo_commit(&undo);UI_GENERATED_ACTIVITY();engine_transport_release();return VR_OK;
}
