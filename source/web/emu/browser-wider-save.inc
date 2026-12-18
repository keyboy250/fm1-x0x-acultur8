/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only synchronous save owner. Called under native transport/project
 * ownership, after its upgrade-witness and musical validation, before stream
 * publication. Candidate banks remain private until a stream write occurs. */
static uint8_t browser_wider_old_reference[WR_BYTES];
static unsigned browser_wider_prepared,browser_wider_before_writes;
uint32_t web_slice_control_state(void);
variant_reply_t *web_variant_command(int,int,uint32_t,int,int,int,int32_t);
static int browser_wider_save_prepare(unsigned format,uint8_t *scratch){
 if(browser_wider_working||browser_wider_prepared||!scratch)return -9;
 unsigned bytes=WIDER_PAYLOAD_BYTES(format);
 if(bytes!=WR_PAYLOAD_BYTES&&bytes!=WR_HIERARCHY_PAYLOAD_BYTES&&bytes!=WR_EXTENDED_PAYLOAD_BYTES&&bytes!=WR_SPECIALISED_PAYLOAD_BYTES)return -8;
 memcpy(browser_wider_state,wider_lock_plane,WR_PAYLOAD_BYTES);
 if(bytes==WR_SPECIALISED_PAYLOAD_BYTES){if(!sx_pack(browser_wider_state+WR_PAYLOAD_BYTES,SX_WIRE_BYTES,&specialised_hierarchy_live))return -8;}
 else if(bytes==WR_EXTENDED_PAYLOAD_BYTES){if(!mx_pack(browser_wider_state+WR_PAYLOAD_BYTES,MX_WIRE_BYTES,&extended_hierarchy_live))return -8;}
 else if(bytes==WR_HIERARCHY_PAYLOAD_BYTES){if(!mh_pack(browser_wider_state+WR_PAYLOAD_BYTES,MH_WIRE_BYTES,&hierarchy_live))return -8;}
 wt_meta previous,prepared;wt_meta *committed=0;
 if(wider_project_present(proj.wider_reference)){
  if(wr_decode((const wide_project_reference *)proj.wider_reference,&previous)!=WL_OK)return -8;
  if(!browser_wider_present||wt_load_project(&browser_wider_io,&previous,scratch,WR_STAGE_BYTES,&prepared)!=WL_OK)return -8;
  if(previous.bytes==bytes&&!memcmp(scratch,browser_wider_state,bytes))return 0;
  committed=&previous;
 }
 if(browser_wider_present)memcpy(browser_wider_pending,browser_wider_active,sizeof browser_wider_pending);
 else memset(browser_wider_pending,255,sizeof browser_wider_pending);
 browser_wider_working=1;
 int rc=wt_prepare_project(&browser_wider_io,browser_wider_state,bytes,committed,&prepared);
 if(rc!=WL_OK){browser_wider_working=0;return -8;}
 memcpy(browser_wider_old_reference,proj.wider_reference,WR_BYTES);
 if(wr_encode((wide_project_reference *)proj.wider_reference,&prepared)!=WL_OK){browser_wider_working=0;return -8;}
 browser_wider_before_writes=store_writes;browser_wider_prepared=1;return 0;
}
static void browser_wider_save_finish(int rc){
 if(!browser_wider_prepared)return;
 /* A partially published stream can reference the prepared bank even when the
  * overall Save failed. Retain both bank generations; native write protection
  * requires an explicit reload to resolve which complete stream is accepted. */
 if(!rc||store_writes!=browser_wider_before_writes){memcpy(browser_wider_active,browser_wider_pending,sizeof browser_wider_active);browser_wider_present=1;}
 if(rc)memcpy(proj.wider_reference,browser_wider_old_reference,WR_BYTES);
 browser_wider_prepared=browser_wider_working=0;
}
/* Private browser ABI1 command bridge: canonical setters own admission/undo.
 * op1 specialised id=a; op2 step field=a,pattern=b,lane=c,step=d; op7 Save.
 * Return2 requests the existing native SEL/HOME format confirmation. */
__attribute__((used,visibility("default"))) int web_wider_command(unsigned abi,unsigned op,unsigned a,unsigned b,unsigned c,unsigned d,unsigned value){
 if(abi!=1)return VR_UNSUPPORTED;
 if(op==1){if(b||c||d)return VR_INVALID;return ui_specialised_lock_set(a,value);}
 if(op==2)return ui_wider_step_set(a,b,c,d,value);
 if(op!=7||a||b||c||d||value)return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(web_slice_control_state())return VR_BUSY;
 if(project_performance_upgrade_needed()){mutes_save_question();return 2;}
 return web_variant_command(1,VC_SAVE,0,0,0,0,0)->result;
}
