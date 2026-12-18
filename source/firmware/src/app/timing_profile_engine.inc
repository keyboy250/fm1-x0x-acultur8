#include "timing_profile_cells.h"
POLY_COLD int engine_timing_profile_snapshot(uint32_t words[2]){
 if(!words)return 0;uint32_t saved=plat_control_enter();
 int ok=seq.transport_hold&&cq_w==cq_r&&seq.pat==proj.pat&&seq.lane_sound==(uint8_t *)&proj.sound&&seq.lane_enabled==!!poly_mode((const uint8_t *)&proj.sound);
 if(ok){words[0]=seq.clock.generation;words[1]=seq.clock.role_source;}
 plat_control_leave(saved);return ok;
}
POLY_COLD void engine_timing_profile_commit(const void *data){
 const uint8_t *candidate=(const uint8_t *)data;uint8_t *live=(uint8_t *)&proj;uint32_t saved=plat_control_enter();
 for(unsigned i=0;i<TP_CELLS;i++){unsigned off=tp_cells[i].offset,mask=tp_cells[i].mask;live[off]=(uint8_t)((live[off]&~mask)|(candidate[off]&mask));}
 cq_put(C_LANE,255,255,0);plat_control_leave(saved);
}
