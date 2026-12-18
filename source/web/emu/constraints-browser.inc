/* SPDX-License-Identifier: GPL-3.0-only */
/* Private ABI1. Existing signed message value transports seed bits unchanged. */
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#include "../../firmware/src/app/constraint_fields.h"
__attribute__((used,visibility("default"))) variant_reply_t *web_constraints_command(
 int abi,int op,uint32_t request,int target,int voice,int index,int32_t value)
{
 int result=VR_INVALID;
 if(abi!=1){result=VR_UNSUPPORTED;goto done;}
 if(op!=1){
  if(op<3||op>7||target||voice||index||value)goto done;
  return web_synth_command(abi,op,request,0,0,0,0);
 }
 if(target||voice||index<0||index>=7||(index!=6&&value<0))goto done;
 if(project_write_protected()){result=VR_PROTECTED;goto done;}
 if(!external_edit||ui.rec||ui.btn||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||
    seq.playing||seq.req_start||seq.req_cont||seq.req_stop||seq.transport_stage||seq.transport_hold){result=VR_BUSY;goto done;}
 note_constraint_config candidate;engine_pad_constraints_get(&candidate);
 if(!nc_field_put(&candidate,(unsigned)index,(uint32_t)value))goto done;
 result=engine_pad_constraint_field_set((unsigned)index,(uint32_t)value)?VR_OK:VR_BUSY;
 if(result>=0)ui_external_changed();
done:
 variant_snapshot(VS_INFO,0,0,&web_variant_view);
 web_variant_reply=(variant_reply_t){request,web_variant_view.revision,engine_queue_written(),result};
 return &web_variant_reply;
}
#endif
