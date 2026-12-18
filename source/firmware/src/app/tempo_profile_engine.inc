POLY_COLD int engine_tempo_profile_read(tempo_owner *out,uint32_t clock[2],int reserved){
 if(!out||!clock||reserved<0||reserved>1)return 0;uint32_t saved=plat_control_enter();
 tempo_owner value={seq.bpm,proj.set.bpm_x10,0};
 int ok=!synth_edit_mask&&seq.transport_hold==reserved&&!seq.playing&&!seq.req_start&&!seq.req_stop&&!seq.req_cont&&cq_w==cq_r&&!seq_pad_pending(&seq)&&seq.pad_channel_out==255;
 for(unsigned note=0;note<3;note++)if(seq.pad_notes_out[note]!=255)ok=0;
 for(unsigned part=0;part<2;part++)if(b303[part].gate||(!b303[part].idle&&b303[part].amp_y>0.00001f)||seq.bass_notes_out[part]!=255||bass_held[part]!=255||voice_owner[part]!=VOICE_NONE)ok=0;
 if(ok&&tempo_owner_valid(&value)){*out=value;clock[0]=seq.clock.generation;clock[1]=seq.clock.role_source|((uint32_t)seq.ext<<8)|((uint32_t)seq.clock.state<<16);}else ok=0;
 plat_control_leave(saved);return ok;
}
POLY_COLD void engine_tempo_profile_commit(const tempo_owner *value){uint32_t saved=plat_control_enter();seq.bpm=value->live;proj.set.bpm_x10=value->saved;plat_control_leave(saved);}
