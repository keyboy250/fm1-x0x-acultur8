#include "composition_capture.h"
/* Bounded same-core scalar snapshot. No project copy, hash, sample access,
 * table validation or journal work inside this critical section. */
POLY_COLD int engine_composition_stamp(cx_engine_stamp *out,unsigned synth,unsigned kick){
 if(!out||synth>3||kick>1)return 0;uint32_t saved=plat_control_enter();
 int ok=seq.transport_hold==1&&seq.transport_stage==1&&!seq.playing&&!seq.req_start&&!seq.req_stop&&!seq.req_cont&&cq_w==cq_r&&synth_edit_mask==synth&&kick_preset_hold==kick;
 if(ok){cx_engine_stamp s={0};s.word[CX_EPOCH]=seq.transport_epoch;s.word[CX_CLOCK_GENERATION]=seq.clock.generation;
  s.word[CX_CLOCK_CONFIGURATION]=seq.clock.role_source|((uint32_t)seq.clock.state<<8)|((uint32_t)seq.clock.pending<<16)|((uint32_t)seq.clock.flags<<24);
  s.word[CX_EXTERNAL]=seq.ext|((uint32_t)seq.out_stop_pending<<8);s.word[CX_QUEUE_READ]=cq_r;s.word[CX_QUEUE_WRITE]=cq_w;
  s.word[CX_MOD_A]=modulation_generation[0];s.word[CX_MOD_B]=modulation_generation[1];s.word[CX_PERFORMANCE]=performance_epoch;s.word[CX_PERFORMANCE_APPLIED]=performance_applied_epoch;
  s.word[CX_TIMING_HZ]=timing_rate_get();s.word[CX_TIMING_GENERATION]=timing_rate_state.generation;s.word[CX_TIMING_UNIT]=timing_rate_state.unit;s.word[CX_TIMING_RECORD]=timing_rate_state.record_status;
  s.tempo=(tempo_owner){seq.bpm,proj.set.bpm_x10,0};*out=s;
 }
 plat_control_leave(saved);return ok;
}
POLY_COLD int engine_composition_tempo_ready(unsigned synth){
 if(synth>3)return 0;uint32_t saved=plat_control_enter();
 int ok=synth_edit_mask==synth&&seq.transport_hold==1&&seq.transport_stage&&!seq.playing&&!seq.req_start&&!seq.req_stop&&!seq.req_cont&&cq_w==cq_r&&!seq_pad_pending(&seq)&&seq.pad_channel_out==255;
 for(unsigned n=0;n<3;n++)if(seq.pad_notes_out[n]!=255)ok=0;
 for(unsigned part=0;part<2;part++)if(b303[part].gate||(!b303[part].idle&&b303[part].amp_y>0.00001f)||seq.bass_notes_out[part]!=255||bass_held[part]!=255||voice_owner[part]!=VOICE_NONE)ok=0;
 plat_control_leave(saved);return ok;
}
