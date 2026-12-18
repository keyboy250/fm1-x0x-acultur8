/* Private complete-table qualification API. No CC or public wire binding. */
POLY_COLD int ui_specialised_lock_get(unsigned id){return sx_get(&specialised_hierarchy_live,id);}
POLY_COLD int ui_specialised_lock_path(unsigned record,unsigned block){
 if(!arrangement_song_valid(&proj.arr.song))return -1;
 sx_context context={&proj.arr.song.bar[0].pat[0],proj.arr.song.len,sizeof(song_bar_t)};
 return sx_alias_path(&specialised_hierarchy_live,record,&context,block);
}
POLY_COLD int ui_specialised_lock_set(unsigned id,unsigned value){
 int prior=sx_get(&specialised_hierarchy_live,id);
 if(prior<0||value>1||!synth_project_valid(&proj.synth))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||scoped_lock_revision==UINT32_MAX||UI_GENERATED_OWNER_BUSY())return VR_BUSY;
 if((unsigned)prior==value)return VR_OK;
 if(UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
 if(!engine_transport_reserve())return VR_BUSY;
 if(engine_queue_read()!=engine_queue_written()){engine_transport_release();return VR_BUSY;}
 undo_commit(&undo);(void)sx_put(&specialised_hierarchy_live,id,value);scoped_locks_changed();undo_commit(&undo);UI_GENERATED_ACTIVITY();engine_transport_release();return VR_OK;
}
