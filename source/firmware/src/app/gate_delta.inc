/* Stable-owner component after native UI/engine and undo_delta.h. No transport
 * admission or live cross-owner lease is provided by this planner. */
enum {EGD_MAX_BYTES=312};
static int egd_output(const void *p,unsigned n,const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected){
 return p&&!ud_overlap(p,n,&proj,sizeof proj)&&!ud_overlap(p,n,&undo,sizeof undo)&&!ud_overlap(p,n,undo_shadow,sizeof undo_shadow)&&!ud_overlap(p,n,wider_lock_plane,sizeof wider_lock_plane)&&!ud_overlap(p,n,wider_lock_shadow,sizeof wider_lock_shadow)&&!ud_overlap(p,n,HIER_LIVE_DATA,HIER_DATA_BYTES)&&!ud_overlap(p,n,HIER_SHADOW_DATA,HIER_DATA_BYTES)&&!ud_overlap(p,n,q,sizeof *q)&&(!expected||!ud_overlap(p,n,expected,sizeof *expected));
}
static int egd_byte(up_delta p[EGD_MAX_BYTES],unsigned *n,const uint8_t *cell,unsigned mask,unsigned value){
 uint32_t offset=(uint32_t)(cell-(const uint8_t *)&proj);if(offset<UNDO_OFF||offset-UNDO_OFF>=sizeof undo_shadow)return VR_INVALID;offset-=UNDO_OFF;
#ifdef X0X_EUCLIDEAN_REVERSE_LOOKUP
 unsigned i=*n;while(i&&p[i-1].offset!=offset)i--;
 if(!i){if(*n==EGD_MAX_BYTES)return VR_FULL;p[*n]=(up_delta){(uint16_t)offset,*cell,*cell};i=++*n;}
 i--;
#else
 unsigned i=0;while(i<*n&&p[i].offset!=offset)i++;
 if(i==*n){if(*n==EGD_MAX_BYTES)return VR_FULL;p[i]=(up_delta){(uint16_t)offset,*cell,*cell};(*n)++;}
#endif
 p[i].after=(uint8_t)((p[i].after&~mask)|(value&mask));return VR_OK;
}
#ifdef X0X_EUCLIDEAN_STREAM_LOOKUP
/* Private validated producer only: every physical byte occurs in one contiguous
 * visit run. General arbitrary-revisit callers must continue using egd_byte. */
static int egd_stream_byte(up_delta p[EGD_MAX_BYTES],unsigned *n,const uint8_t *cell,unsigned mask,unsigned value){
 uint32_t offset=(uint32_t)(cell-(const uint8_t *)&proj);if(offset<UNDO_OFF||offset-UNDO_OFF>=sizeof undo_shadow)return VR_INVALID;offset-=UNDO_OFF;
 unsigned i=*n;
 if(i&&p[i-1].offset==offset)i--;
 else{if(i==EGD_MAX_BYTES)return VR_FULL;p[i]=(up_delta){(uint16_t)offset,*cell,*cell};(*n)++;}
 p[i].after=(uint8_t)((p[i].after&~mask)|(value&mask));return VR_OK;
}
#endif
#ifdef X0X_EUCLIDEAN_CALLER_SCRATCH
/* Private full-capacity caller scratch may be partial on failure. Canonical
 * project/history are never written; live callers discard refused scratch. */
static POLY_COLD int egd_build_scratch(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,up_delta *output,unsigned capacity,unsigned *written,ac8_euclidean_group_state *state,ac8_euclidean_group_witness *witness){
 if(!euclidean_group_valid(q)||!written||!state||!witness||capacity!=EGD_MAX_BYTES||!output)return VR_INVALID;
 unsigned bytes=capacity*sizeof *output;
 if(!egd_output(written,sizeof *written,q,expected)||!egd_output(state,sizeof *state,q,expected)||!egd_output(witness,sizeof *witness,q,expected)||(capacity&&!egd_output(output,bytes,q,expected))||ud_overlap(written,sizeof *written,state,sizeof *state)||ud_overlap(written,sizeof *written,witness,sizeof *witness)||ud_overlap(state,sizeof *state,witness,sizeof *witness)||(capacity&&(ud_overlap(output,bytes,written,sizeof *written)||ud_overlap(output,bytes,state,sizeof *state)||ud_overlap(output,bytes,witness,sizeof *witness))))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;if(!wider_lock_ready||!HIERARCHY_VALID())return VR_BUSY;
 unsigned independent=!!(proj.variant.arrangement.flags&POLY_FLAG);if(independent&&!poly_valid(proj.pat,(const uint8_t *)&proj.sound))return VR_INVALID;
 ac8_euclidean_group_witness current={project_fingerprint(),variant_current_revision(),seq.transport_epoch,engine_queue_written(),*q};
 if(expected&&memcmp(expected,&current,sizeof current))return AC8_EUCLIDEAN_STALE;
 up_delta *changes=output;unsigned count=0;ac8_euclidean_group_state *result=state;memset(result,0,sizeof *result);result->version=1;result->count=q->count;
 for(unsigned i=0;i<q->count;i++){
  const ac8_euclidean_group_lane *r=q->lane+i;ac8_euclidean_request one={1,q->pattern,q->block,r->lane,r->steps,r->hits,r->rotation,0};uint32_t mask[2];int length,inherited;int rc=euclidean_plan(&one,mask,&length,&inherited);if(rc!=VR_OK)return rc;
  ac8_euclidean_state *out=result->lane+i;out->version=1;out->requested[0]=mask[0];out->requested[1]=mask[1];out->result.length=(uint8_t)length;out->result.exact=1;
  const pattern_t *pattern=proj.pat+q->pattern;
  for(unsigned step=0;step<(unsigned)length;step++){
   unsigned lane=r->lane,before=lane<22?sm_get(pattern->drum[lane/11].hit[lane%11],step):lane<24?bstep_gate(&pattern->bass[lane-22].step[step]):independent?poly_break_gate(proj.pat,(const uint8_t *)&proj.sound,q->pattern,step):(pattern->brk.steps>>step)&1u;
   unsigned wanted=(mask[step>>5]>>(step&31))&1u,after=before;
   if(before!=wanted){int locked=inherited?1:lane<24?ui_wider_step_alias_locked(ML_GATE,q->pattern,lane,step):0;if(locked<0)return VR_INVALID;
    if(locked)out->result.protected_cells++;
    else if(lane>=22&&lane<24&&before==G_TIE)out->result.ties++;
    else{
     const uint8_t *cell;unsigned bits=1u<<(step&7),value=wanted?bits:0;
     if(lane<22)cell=(const uint8_t *)pattern->drum[lane/11].hit[lane%11]+step/8;
     else if(lane<24){cell=&pattern->bass[lane-22].step[step].flags;bits=BS_GATE_MASK;value=wanted;}
     else if(step<32)cell=(const uint8_t *)&pattern->brk.steps+step/8;
     else{if(!independent)return VR_INVALID;unsigned address=8+33*q->pattern+(poly_expanded((const uint8_t *)&proj.sound)?19u:13u)+(step-32)/8;cell=(const uint8_t *)&proj.sound+poly_sound_offset(address);}
#ifdef X0X_EUCLIDEAN_STREAM_LOOKUP
     rc=egd_stream_byte(changes,&count,cell,bits,value);
#else
     rc=egd_byte(changes,&count,cell,bits,value);
#endif
     if(rc!=VR_OK)return rc;after=wanted;out->result.changed++;
    }
   }
   if(after==G_NOTE){out->result.hits++;out->effective[step>>5]|=1u<<(step&31);}if(after!=wanted)out->result.exact=0;
  }
  result->changed+=out->result.changed;
 }
 unsigned kept=0;for(unsigned i=0;i<count;i++)if(changes[i].before!=changes[i].after){up_delta value=changes[i];unsigned j=kept;while(j&&changes[j-1].offset>value.offset){changes[j]=changes[j-1];j--;}changes[j]=value;kept++;}
 if(kept>capacity)return VR_FULL;
 *written=kept;*witness=current;return VR_OK;
}

static POLY_COLD int egd_build(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,up_delta *output,unsigned capacity,unsigned *written,ac8_euclidean_group_state *state,ac8_euclidean_group_witness *witness){
 if(!euclidean_group_valid(q)||!written||!state||!witness||capacity>EGD_MAX_BYTES||(capacity&&!output))return VR_INVALID;
 unsigned bytes=capacity*sizeof *output;
 if(!egd_output(written,sizeof *written,q,expected)||!egd_output(state,sizeof *state,q,expected)||!egd_output(witness,sizeof *witness,q,expected)||(capacity&&!egd_output(output,bytes,q,expected))||ud_overlap(written,sizeof *written,state,sizeof *state)||ud_overlap(written,sizeof *written,witness,sizeof *witness)||ud_overlap(state,sizeof *state,witness,sizeof *witness)||(capacity&&(ud_overlap(output,bytes,written,sizeof *written)||ud_overlap(output,bytes,state,sizeof *state)||ud_overlap(output,bytes,witness,sizeof *witness))))return VR_INVALID;
 up_delta changes[EGD_MAX_BYTES];unsigned count;ac8_euclidean_group_state result;ac8_euclidean_group_witness current;
 int rc=egd_build_scratch(q,expected,changes,EGD_MAX_BYTES,&count,&result,&current);if(rc!=VR_OK)return rc;
 if(count>capacity)return VR_FULL;
 if(count)memcpy(output,changes,count*sizeof *output);*written=count;*state=result;*witness=current;return VR_OK;
}
#else
static POLY_COLD int egd_build(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,up_delta *output,unsigned capacity,unsigned *written,ac8_euclidean_group_state *state,ac8_euclidean_group_witness *witness){
 if(!euclidean_group_valid(q)||!written||!state||!witness||capacity>EGD_MAX_BYTES||(capacity&&!output))return VR_INVALID;
 unsigned bytes=capacity*sizeof *output;
 if(!egd_output(written,sizeof *written,q,expected)||!egd_output(state,sizeof *state,q,expected)||!egd_output(witness,sizeof *witness,q,expected)||(capacity&&!egd_output(output,bytes,q,expected))||ud_overlap(written,sizeof *written,state,sizeof *state)||ud_overlap(written,sizeof *written,witness,sizeof *witness)||ud_overlap(state,sizeof *state,witness,sizeof *witness)||(capacity&&(ud_overlap(output,bytes,written,sizeof *written)||ud_overlap(output,bytes,state,sizeof *state)||ud_overlap(output,bytes,witness,sizeof *witness))))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;if(!wider_lock_ready||!HIERARCHY_VALID())return VR_BUSY;
 unsigned independent=!!(proj.variant.arrangement.flags&POLY_FLAG);if(independent&&!poly_valid(proj.pat,(const uint8_t *)&proj.sound))return VR_INVALID;
 ac8_euclidean_group_witness current={project_fingerprint(),variant_current_revision(),seq.transport_epoch,engine_queue_written(),*q};
 if(expected&&memcmp(expected,&current,sizeof current))return AC8_EUCLIDEAN_STALE;
 up_delta changes[EGD_MAX_BYTES];unsigned count=0;ac8_euclidean_group_state result={0};result.version=1;result.count=q->count;
 for(unsigned i=0;i<q->count;i++){
  const ac8_euclidean_group_lane *r=q->lane+i;ac8_euclidean_request one={1,q->pattern,q->block,r->lane,r->steps,r->hits,r->rotation,0};uint32_t mask[2];int length,inherited;int rc=euclidean_plan(&one,mask,&length,&inherited);if(rc!=VR_OK)return rc;
  ac8_euclidean_state *out=result.lane+i;out->version=1;out->requested[0]=mask[0];out->requested[1]=mask[1];out->result.length=(uint8_t)length;out->result.exact=1;
  const pattern_t *pattern=proj.pat+q->pattern;
  for(unsigned step=0;step<(unsigned)length;step++){
   unsigned lane=r->lane,before=lane<22?sm_get(pattern->drum[lane/11].hit[lane%11],step):lane<24?bstep_gate(&pattern->bass[lane-22].step[step]):independent?poly_break_gate(proj.pat,(const uint8_t *)&proj.sound,q->pattern,step):(pattern->brk.steps>>step)&1u;
   unsigned wanted=(mask[step>>5]>>(step&31))&1u,after=before;
   if(before!=wanted){int locked=inherited?1:lane<24?ui_wider_step_alias_locked(ML_GATE,q->pattern,lane,step):0;if(locked<0)return VR_INVALID;
    if(locked)out->result.protected_cells++;
    else if(lane>=22&&lane<24&&before==G_TIE)out->result.ties++;
    else{
     const uint8_t *cell;unsigned bits=1u<<(step&7),value=wanted?bits:0;
     if(lane<22)cell=(const uint8_t *)pattern->drum[lane/11].hit[lane%11]+step/8;
     else if(lane<24){cell=&pattern->bass[lane-22].step[step].flags;bits=BS_GATE_MASK;value=wanted;}
     else if(step<32)cell=(const uint8_t *)&pattern->brk.steps+step/8;
     else{if(!independent)return VR_INVALID;unsigned address=8+33*q->pattern+(poly_expanded((const uint8_t *)&proj.sound)?19u:13u)+(step-32)/8;cell=(const uint8_t *)&proj.sound+poly_sound_offset(address);}
     rc=egd_byte(changes,&count,cell,bits,value);if(rc!=VR_OK)return rc;after=wanted;out->result.changed++;
    }
   }
   if(after==G_NOTE){out->result.hits++;out->effective[step>>5]|=1u<<(step&31);}if(after!=wanted)out->result.exact=0;
  }
  result.changed+=out->result.changed;
 }
 unsigned kept=0;for(unsigned i=0;i<count;i++)if(changes[i].before!=changes[i].after){up_delta value=changes[i];unsigned j=kept;while(j&&changes[j-1].offset>value.offset){changes[j]=changes[j-1];j--;}changes[j]=value;kept++;}
 if(kept>capacity)return VR_FULL;
 if(kept)memcpy(output,changes,kept*sizeof *output);*written=kept;*state=result;*witness=current;return VR_OK;
}
#endif
