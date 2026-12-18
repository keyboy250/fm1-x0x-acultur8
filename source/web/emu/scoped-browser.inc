/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only stopped transactions. Witness and recipe never leave C. */
#ifdef X0X_SCOPED_LOCKS_PROJECT
static sc_recipe web_sc_recipe;
static sc_witness web_sc_witness;
static uint32_t web_sc_reply[78],web_sc_token,web_sc_serial;
static unsigned web_sc_pattern,web_sc_bass;
__attribute__((used,visibility("default"))) uint32_t *web_scoped_command(
 unsigned abi,uint32_t request,unsigned op,unsigned pattern,unsigned bass,unsigned block,
 unsigned mode,unsigned amount,uint32_t seed,unsigned kind,unsigned index,unsigned a,unsigned b,unsigned value,uint32_t token)
{
 int result=VR_INVALID;sg_report report={0};bpart_t candidate;
 memset(web_sc_reply,0,sizeof web_sc_reply);
 web_sc_reply[0]=1;web_sc_reply[1]=request;
 if(abi!=1){result=VR_UNSUPPORTED;goto done;}
 if(op==1){
  if(pattern||bass||block||mode||amount||seed||token)goto done;
  result=ui_scoped_lock_set(kind,index,a,b,value);
  if(result==VR_OK)web_sc_token=0;
 }else if(op==2){
  if(kind||index||a||b||value||token||pattern>=32||bass>=2||block>=192||mode>=GEN_MODES||amount>64)goto done;
  web_sc_token=0;
  if(web_sc_serial==UINT32_MAX){result=VR_BUSY;goto done;}
  sc_recipe recipe;sc_defaults(&recipe);recipe.seed=seed;recipe.block=(uint8_t)block;
  recipe.mode=(uint8_t)mode;recipe.amount=(uint8_t)amount;recipe.key_scale_lock=0; /* saved global policy is authoritative */
  sc_witness witness;
  result=ui_scoped_context_preview(pattern,bass,&recipe,&candidate,&report,&witness);
  if(result==VR_OK){
   web_sc_recipe=recipe;web_sc_witness=witness;web_sc_pattern=pattern;web_sc_bass=bass;
   web_sc_token=++web_sc_serial;web_sc_reply[13]=report.eligible+report.locked+report.skipped;
   for(unsigned i=0;i<64;i++)web_sc_reply[14+i]=candidate.step[i].note;
  }
 }else if(op==3||op==4){
  if(pattern||bass||block||mode||amount||seed||kind||index||a||b||value)goto done;
  if(!token||token!=web_sc_token){result=SG_APPLY_STALE;goto done;}
  web_sc_token=0; /* single-use even when stale or busy: never replay a commit */
  result=op==4?VR_OK:ui_scoped_context_apply(web_sc_pattern,web_sc_bass,&web_sc_recipe,&web_sc_witness,&report);
 }else if(op>=5&&op<=7){
  if(pattern||bass||block||mode||amount||seed||kind||index||a||b||value||token)goto done;
  if(web_slice_control_state()){result=VR_BUSY;goto done;}
  web_sc_token=0;variant_reply_t *r=web_synth_command(1,op,request,0,0,0,0);result=r->result;
 }
done:
 web_sc_reply[2]=(uint32_t)result;web_sc_reply[3]=web_sc_token;
 web_sc_reply[4]=variant_current_revision();web_sc_reply[5]=scoped_lock_revision;
 web_sc_reply[6]=report.eligible;web_sc_reply[7]=report.changed;web_sc_reply[8]=report.locked;
 web_sc_reply[9]=report.skipped;web_sc_reply[10]=report.seed;
 web_sc_reply[11]=report.conflicts[0];web_sc_reply[12]=report.conflicts[1];
 return web_sc_reply;
}
#endif
