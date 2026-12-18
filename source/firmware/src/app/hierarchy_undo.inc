/* Private stopped hierarchy edits; no public wire/UI or save-format binding. */
POLY_COLD int ui_hierarchy_get(unsigned kind,unsigned pattern,unsigned lane,unsigned field){return mh_get(&hierarchy_live,kind,pattern,lane,field);}
POLY_COLD int ui_hierarchy_set(unsigned kind,unsigned pattern,unsigned lane,unsigned field,unsigned value){
 int prior=mh_get(&hierarchy_live,kind,pattern,lane,field);
 if(!HIERARCHY_VALID()||prior<0||value>1||!synth_project_valid(&proj.synth))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||scoped_lock_revision==UINT32_MAX||UI_GENERATED_OWNER_BUSY())return VR_BUSY;
 if((unsigned)prior==value)return VR_OK;
 if(UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
 if(!engine_transport_reserve())return VR_BUSY;
 if(engine_queue_read()!=engine_queue_written()){engine_transport_release();return VR_BUSY;}
 (void)undo_commit(&undo);(void)mh_put(&hierarchy_live,kind,pattern,lane,field,value);scoped_locks_changed();
 (void)undo_commit(&undo);UI_GENERATED_ACTIVITY();engine_transport_release();return VR_OK;
}
