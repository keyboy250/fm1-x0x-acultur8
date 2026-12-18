/* SPDX-License-Identifier: GPL-3.0-only */
/* Private browser ABI1. Field IDs are not MIDI/CC assignments. */
#ifdef X0X_MODULATION_PROJECT
#include "../../firmware/src/app/modulation_fields.h"
__attribute__((used,visibility("default"))) variant_reply_t *web_modulation_command(
 int abi,int op,uint32_t request,int target,int voice,int index,int32_t value)
{
 int result=VR_INVALID;
 if(abi!=1){result=VR_UNSUPPORTED;goto done;}
 if(op!=1){
  if(op<3||op>7||target||voice||index||value)goto done;
  return web_synth_command(abi,op,request,0,0,0,0);
 }
 if(target<0||target>=2||voice||index<0||index>=MOD_FIELDS||!mod_field_valid((unsigned)index,value))goto done;
 if(project_write_protected()){result=VR_PROTECTED;goto done;}
 if(!external_edit||ui.rec||ui.btn||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||
    seq.playing||seq.req_start||seq.req_cont||seq.req_stop||seq.transport_stage||seq.transport_hold||
    engine_synth_busy((unsigned)target)){result=VR_BUSY;goto done;}
 result=engine_modulation_field_set((unsigned)target,(unsigned)index,value)?VR_OK:VR_BUSY;
 if(result>=0)ui_external_changed();
done:
 variant_snapshot(VS_INFO,0,0,&web_variant_view);
 web_variant_reply=(variant_reply_t){request,web_variant_view.revision,engine_queue_written(),result};
 return &web_variant_reply;
}
#endif
