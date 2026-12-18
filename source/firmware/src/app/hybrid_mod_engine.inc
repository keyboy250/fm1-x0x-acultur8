/* Private transaction owner. Caller holds stopped transport, selected synth
 * admission and kick reservation; sample hashing stays outside the IRQ guard. */
POLY_COLD int engine_hybrid_mod_snapshot(unsigned mask,int kick,uint32_t words[3]){
 if(mask>3||kick<0||kick>1||!words||(!mask&&!kick))return 0;
 uint32_t fingerprint=kick?engine_kick_sample_fingerprint():0;
 uint32_t n=0,rate=0;char name[9];const uint8_t *data=kick?plat_slot(0,0,&n,&rate,name):0;
 uint32_t saved=plat_control_enter();int ok=seq.transport_hold&&cq_w==cq_r&&(!mask||synth_edit_mask==mask);
 for(unsigned part=0;part<2;part++)if(mask&(1u<<part)){
  if(modulation_generation[part]==0xffffffffu||memcmp(&modulation_config[part][modulation_bank[part]],&proj.synth.modulation[part],sizeof(mod_config)))ok=0;
 }
 if(kick){
  if(!kick_preset_hold||d808.bd.active||d808.hybrid.active||memcmp(kick_next,proj.kick.cfg,HK_COUNT)||memcmp(d808.hybrid.cfg,proj.kick.cfg,HK_COUNT))ok=0;
  if(data!=d808.hybrid.sample||n!=d808.hybrid.sample_n||(data&&(!rate||d808.hybrid.sample_step!=(float)rate/44100.0f)))ok=0;
  if(proj.kick.cfg[HK_SOURCE]==4&&(!kick_sample_valid||!fingerprint||fingerprint!=proj.kick.sample_fingerprint))ok=0;
 }
 if(ok){words[0]=(mask&1)?modulation_generation[0]:0;words[1]=(mask&2)?modulation_generation[1]:0;words[2]=fingerprint;}
 plat_control_leave(saved);return ok;
}
POLY_COLD void engine_hybrid_mod_commit(const void *data,unsigned mask,int kick,uint32_t sample){
 const project_t *candidate=(const project_t *)data;
 for(unsigned part=0;part<2;part++)if(mask&(1u<<part))modulation_config[part][modulation_bank[part]^1u]=candidate->synth.modulation[part];
 uint32_t saved=plat_control_enter();
 for(unsigned part=0;part<2;part++)if(mask&(1u<<part)){proj.synth.modulation[part]=candidate->synth.modulation[part];modulation_bank[part]^=1u;++modulation_generation[part];}
 if(kick){proj.kick=candidate->kick;cq_put(C_PHASE,0,127,proj.kick.cfg[HK_SOURCE]!=4||(sample&&sample==proj.kick.sample_fingerprint));}
 plat_control_leave(saved);
}
