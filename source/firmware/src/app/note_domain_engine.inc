/* Main-loop owner, after transport and both synth admissions are reserved. */
POLY_COLD int engine_note_domain_ready(void){
 uint32_t saved=plat_control_enter();
 int ok=seq.transport_hold&&synth_edit_mask==3&&cq_w==cq_r&&!seq_pad_pending(&seq)&&seq.pad_channel_out==255&&seq.pad_constraints==&pad_constraints&&
  !memcmp(&pad_constraints,&proj.synth.constraints,sizeof pad_constraints)&&seq.arrangement.intent==&proj.variant.arrangement&&
  seq.arrangement.flags==(proj.arr.song.len?proj.variant.arrangement.flags:0)&&seq.send_notes==!!(proj.variant.arrangement.flags&ARR_NOTES_OUT)&&proj.set.notes_out==seq.send_notes;
 plat_control_leave(saved);return ok;
}
POLY_COLD void engine_note_domain_commit(const void *data,unsigned constraints,unsigned harmony,uint32_t patterns){
 const project_t *candidate=(const project_t *)data;uint32_t saved=plat_control_enter();
 if(constraints){proj.synth.constraints=candidate->synth.constraints;pad_constraints=candidate->synth.constraints;}
 if(harmony){
  arrangement_settings_t *a=&proj.variant.arrangement;const arrangement_settings_t *b=&candidate->variant.arrangement;
  a->key=b->key;a->mode=b->mode;a->flags=b->flags;
  for(unsigned part=0;part<2;part++){a->bass_low[part]=b->bass_low[part];a->bass_high[part]=b->bass_high[part];}
  cq_put(C_ARR,0,0,0);
 }
 for(unsigned p=0;p<32;p++)if(patterns&(1u<<p)){
  proj.pat[p].swing=candidate->pat[p].swing;
  for(unsigned part=0;part<2;part++){proj.pat[p].bass[part].dir=candidate->pat[p].bass[part].dir;proj.pat[p].bass[part].transpose=candidate->pat[p].bass[part].transpose;}
 }
 plat_control_leave(saved);
}
