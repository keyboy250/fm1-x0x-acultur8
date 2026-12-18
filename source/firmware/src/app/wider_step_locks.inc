/* Private step-plane owner. No wire address, physical bank owner or public UI
 * capability is assigned. Existing512-byte note locks retain their addresses. */
#include "step_lock_planes.h"
#include "hierarchy_locks.h"
static int wider_step_get_from(const project_t *source,const uint8_t *plane,unsigned field,unsigned pattern,unsigned lane,unsigned step){
 unsigned byte,bit;if(!source||!plane||lane>=24||!ml_location(field,pattern,lane,step,&byte,&bit))return -1;
 const uint8_t *cell=byte<ML_NOTE_BYTES?((const uint8_t *)&source->synth.locks.step)+byte:plane+(byte-ML_NOTE_BYTES);return (*cell>>bit)&1u;
}
static int wider_step_alias_from(const project_t *source,const uint8_t *plane,unsigned field,unsigned pattern,unsigned lane,unsigned step){
 int value=wider_step_get_from(source,plane,field,pattern,lane,step);if(value<0)return -1;if(field!=ML_ACCENT||lane>=22)return value;
 unsigned first=lane/11u*11u;for(unsigned sibling=first;sibling<first+11u;sibling++)if(wider_step_get_from(source,plane,field,pattern,sibling,step))return 1;return 0;
}
static uint8_t *wider_step_byte(unsigned field,unsigned pattern,unsigned lane,unsigned step,unsigned *bit){
 unsigned byte;
 if(lane>=24||!ml_location(field,pattern,lane,step,&byte,bit))return 0;
 return byte<ML_NOTE_BYTES?((uint8_t *)&proj.synth.locks.step)+byte:wider_lock_plane+(byte-ML_NOTE_BYTES);
}
POLY_COLD int ui_wider_step_get(unsigned field,unsigned pattern,unsigned lane,unsigned step){
 unsigned bit;uint8_t *byte=wider_step_byte(field,pattern,lane,step,&bit);
 return byte?(*byte>>bit)&1u:-1;
}
POLY_COLD int ui_wider_step_alias_locked(unsigned field,unsigned pattern,unsigned lane,unsigned step){
 int value=ui_wider_step_get(field,pattern,lane,step);if(value<0)return -1;
 if(field!=ML_ACCENT||lane>=22)return value;
 unsigned first=lane/11u*11u;
 for(unsigned sibling=first;sibling<first+11u;sibling++)if(ui_wider_step_get(field,pattern,sibling,step))return 1;
 return 0;
}
POLY_COLD int ui_wider_step_set(unsigned field,unsigned pattern,unsigned lane,unsigned step,unsigned value){
 unsigned bit;uint8_t *byte=wider_step_byte(field,pattern,lane,step,&bit);
 if(!byte||value>1||!synth_project_valid(&proj.synth))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||scoped_lock_revision==UINT32_MAX||UI_GENERATED_OWNER_BUSY())return VR_BUSY;
 if(((*byte>>bit)&1u)==value)return VR_OK;
 if(UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
 if(!engine_transport_reserve())return VR_BUSY;
 if(engine_queue_read()!=engine_queue_written()){engine_transport_release();return VR_BUSY;}
 (void)undo_commit(&undo);
 *byte=(uint8_t)((*byte&~(1u<<bit))|(value<<bit));
 scoped_locks_changed();
 (void)undo_commit(&undo);UI_GENERATED_ACTIVITY();
 engine_transport_release();return VR_OK;
}

/* Pure stopped candidate guard. Failure may change only the private candidate. */
static POLY_COLD int wider_guard_generated_from(const project_t *source,const uint8_t *plane,int hierarchy,project_t *candidate,unsigned pattern,unsigned lane,unsigned length){
 if(!source||!plane||!candidate||pattern>=32||lane>=24||length>64||hierarchy<0||(hierarchy&~127)||ud_overlap(candidate,sizeof *candidate,source,sizeof *source)||ud_overlap(candidate,sizeof *candidate,plane,ML_BYTES-ML_NOTE_BYTES))return VR_INVALID;
 unsigned old_length=(source->variant.arrangement.flags&POLY_FLAG)?poly_length(source->pat,(const uint8_t *)&source->sound,pattern,lane):lane>=22?source->pat[pattern].bass[lane-22].len:source->pat[pattern].drum[lane/11u].len;
 for(unsigned step=0;step<64;step++){
  unsigned mask=0;
  if(lane>=22){
   if(wider_step_get_from(source,plane,ML_GATE,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_GATE))
     )mask|=BS_GATE_MASK;
   if(wider_step_get_from(source,plane,ML_ACCENT,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_ACCENT))
     )mask|=BS_ACCENT;
   if(wider_step_get_from(source,plane,ML_SLIDE,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_SLIDE))
     )mask|=BS_SLIDE;
   int note=wider_step_get_from(source,plane,ML_NOTE,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_NOTE))
      ;
   if(length&&step>=length&&step<old_length&&(mask||note))return VR_UNSUPPORTED;
   bstep_t *out=&candidate->pat[pattern].bass[lane-22].step[step];
   const bstep_t *old=&(*source).pat[pattern].bass[lane-22].step[step];
   out->flags=(uint8_t)((out->flags&~mask)|(old->flags&mask));
   if(note)out->note=old->note;
  }else{
   int gate=wider_step_get_from(source,plane,ML_GATE,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_GATE))
      ;
   int accent=wider_step_alias_from(source,plane,ML_ACCENT,pattern,lane,step)>0
      ||(hierarchy&(1u<<MH_ACCENT))
      ;
   if(length&&step>=length&&step<old_length&&(gate||accent))return VR_UNSUPPORTED;
   unsigned kit=lane/11u,voice=lane%11u,word=step>>5;uint32_t bit=1u<<(step&31);
   if(gate)candidate->pat[pattern].drum[kit].hit[voice][word]=(candidate->pat[pattern].drum[kit].hit[voice][word]&~bit)|((*source).pat[pattern].drum[kit].hit[voice][word]&bit);
   if(accent)candidate->pat[pattern].drum[kit].accent[word]=(candidate->pat[pattern].drum[kit].accent[word]&~bit)|((*source).pat[pattern].drum[kit].accent[word]&bit);
  }
 }
 return VR_OK;
}

#ifdef X0X_HIERARCHY_GENERATION
static POLY_COLD int wider_guard_generated_context(project_t *candidate,unsigned pattern,unsigned lane,unsigned length,unsigned block){return wider_guard_generated_from(&proj,wider_lock_plane,hgen_state(block,pattern,lane),candidate,pattern,lane,length);}
static POLY_COLD int wider_guard_generated(project_t *candidate,unsigned pattern,unsigned lane,unsigned length){return wider_guard_generated_context(candidate,pattern,lane,length,ui.song_sel);}
#else
static POLY_COLD int wider_guard_generated(project_t *candidate,unsigned pattern,unsigned lane,unsigned length){return wider_guard_generated_from(&proj,wider_lock_plane,0,candidate,pattern,lane,length);}
#endif
