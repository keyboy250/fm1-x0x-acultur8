/* Main-only destination candidate reconciliation. No live writes or allocation. */
static POLY_COLD int freeze_lock_guard(project_t *candidate,unsigned dst,unsigned lane,const pattern_freeze_t *capture){
 int hierarchy=hgen_state(255,dst,lane);if(hierarchy<0||!synth_project_valid(&proj.synth))return VR_INVALID;
 unsigned supported=(1u<<MH_GATE)|(1u<<MH_ACCENT)|(1u<<MH_LENGTH)|(1u<<MH_RATE);
 if(lane>=22)supported|=(1u<<MH_NOTE)|(1u<<MH_SEED)|(1u<<MH_SLIDE);
 if(((unsigned)hierarchy&supported)==supported){*candidate=proj;return VR_OK;}
 /* A slot commit has no implicit destination arrangement-block context. */
 if(mh_get(&hierarchy_live,MH_COMPOSITION,0,0,0)>0||mh_get(&hierarchy_live,MH_PATTERN,dst,0,0)>0||mh_get(&hierarchy_live,MH_LANE,dst,lane,0)>0){*candidate=proj;return VR_OK;}
 uint32_t gate_locks[2]={0,0},note_locks[2]={0,0};unsigned note_fields=0;
 if(lane>=22){sg_lock path[6];if(!sl_runtime_path(&proj.synth.locks,255,dst,lane-22,path))return VR_INVALID;
  for(unsigned i=0;i<6;i++){note_fields|=path[i].fields;note_locks[0]|=path[i].steps[0];note_locks[1]|=path[i].steps[1];}
  if(note_fields&SG_SCOPE){*candidate=proj;return VR_OK;}
 }
 for(unsigned step=0;step<64;step++){
  uint32_t bit=1u<<(step&31);
  if((hierarchy&(1u<<MH_GATE))||ui_wider_step_get(ML_GATE,dst,lane,step)>0)gate_locks[step>>5]|=bit;
  if(lane>=22&&((hierarchy&(1u<<MH_NOTE))||(note_fields&SG_NOTES)||ui_wider_step_get(ML_NOTE,dst,lane,step)>0))note_locks[step>>5]|=bit;
 }
 unsigned poly=(proj.variant.arrangement.flags&POLY_FLAG)!=0,kit=lane/11u;
 unsigned old_len=poly?poly_length(proj.pat,(uint8_t *)&proj.sound,dst,lane):lane>=22?proj.pat[dst].bass[lane-22].len:proj.pat[dst].drum[kit].len;
 unsigned old_rate=poly?poly_rate(proj.pat,(uint8_t *)&proj.sound,dst,lane):lane>=22?proj.pat[dst].bass[lane-22].rate:proj.pat[dst].drum[kit].rate;
 unsigned length=(hierarchy&(1u<<MH_LENGTH))?old_len:capture->bass.len,rate=(hierarchy&(1u<<MH_RATE))?old_rate:capture->bass.rate;
 if(!length||length>64||rate>=RF_COUNT)return VR_INVALID;
 unsigned maximum_rate=poly?(poly_sync_enabled((uint8_t *)&proj.sound)?RF_COUNT-1:poly_expanded((uint8_t *)&proj.sound)?20:7):NRATES-1;
 if(rate>maximum_rate)return VR_UNSUPPORTED;
 if(lane<22&&!poly&&(length!=old_len||rate!=old_rate))return VR_UNSUPPORTED;
 if(length<old_len)for(unsigned step=length;step<old_len;step++)if(((gate_locks[step>>5]|note_locks[step>>5])>>(step&31))&1u)return VR_UNSUPPORTED;
 unsigned limit=capture->bass.len<length?capture->bass.len:length;
 if(lane>=22){
  const bpart_t *base=&proj.pat[dst].bass[lane-22];bpart_t *out=&candidate->pat[dst].bass[lane-22];
  int keep_transpose=(note_locks[0]|note_locks[1])!=0,transpose=keep_transpose?(int)base->transpose-24:0;
  out->transpose=keep_transpose?base->transpose:24;out->len=(hierarchy&(1u<<MH_LENGTH))?base->len:capture->bass.len;out->rate=(hierarchy&(1u<<MH_RATE))?base->rate:capture->bass.rate;
  for(unsigned step=0;step<capture->bass.len;step++){
   if(step>=limit){out->step[step]=base->step[step];continue;}
   unsigned mask=((gate_locks[step>>5]>>(step&31))&1u)?BS_GATE_MASK:0;
   if((hierarchy&(1u<<MH_SLIDE))||ui_wider_step_get(ML_SLIDE,dst,lane,step)>0)mask|=BS_SLIDE;
   out->step[step].flags=(uint8_t)((out->step[step].flags&~mask)|(base->step[step].flags&mask));
   if((note_locks[step>>5]>>(step&31))&1u)out->step[step].note=base->step[step].note;
   else if(keep_transpose){
    if(bstep_gate(&capture->bass.step[step])==G_NOTE){int raw=(int)capture->bass.step[step].note-transpose;if(raw<0||raw>127)return VR_UNSUPPORTED;out->step[step].note=(uint8_t)raw;}
    else out->step[step].note=base->step[step].note;
   }
  }
 }else{
  for(unsigned step=0;step<capture->bass.len;step++)if(step>=limit||((gate_locks[step>>5]>>(step&31))&1u)){
   uint32_t bit=1u<<(step&31);unsigned word=step>>5;candidate->pat[dst].drum[kit].hit[lane%11][word]=(candidate->pat[dst].drum[kit].hit[lane%11][word]&~bit)|(proj.pat[dst].drum[kit].hit[lane%11][word]&bit);
  }
 }
 if(poly)poly_set(candidate->pat,(uint8_t *)&candidate->sound,dst,lane,length,rate);
 /* Only boundary chance values are gate-owned. Preserve protected and outside
  * capture knots; explicitly make unlocked captured attacks unconditional. */
 if(gate_locks[0]||gate_locks[1]||limit!=length||limit!=capture->bass.len){
  unsigned part=lane<22?lane/11:lane-20,voice=lane<22?lane%11:0;
  for(unsigned i=0;i<NLANE;i++){
   const lane_t *old=&proj.arr.lane[i];if(!old->used||old->pat!=dst||old->part!=part||old->t!=T_PROB||old->v!=(part<<4|voice))continue;
   candidate->arr.lane[i]=*old;
   for(unsigned step=0;step<limit;step++)if(!((gate_locks[step>>5]>>(step&31))&1u))candidate->arr.lane[i].val[step]=100;
  }
 }
 return VR_OK;
}
