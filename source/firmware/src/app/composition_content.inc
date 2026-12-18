#include "../seq/generation_guard.h"
/* Private composition content planner. Pure borrowed inputs and one candidate;
 * coherent capture, owner admission and publication remain separate gates. */
enum {CC_ALL_BLOCKS=1,CC_UNUSED=2,CC_DORMANT=4,CC_NOTES=1,CC_LINE=2};
typedef struct {
 cp_recipe settings;
 uint32_t patterns,lanes,blocks[6];
 uint16_t budget;
 uint8_t flags,note_mode,bass_mode,note_amount,force_key,reserved;
 struct {uint8_t density,positions,anchor,reserved;} drum[22];
} cc_recipe;
typedef struct {
 cp_report settings;
 uint32_t rows,steps,drum_rows,bass_rows,protected_rows,skipped_rows,decisions;
} cc_report;
typedef union {cp_work settings;struct {bpart_t before,after;sg_request request;} content;} cc_work;

static unsigned cc_part(unsigned lane){return lane<22?lane/11u:PART_303A+lane-22u;}
static int cc_block_selected(const cc_recipe *q,unsigned block){return (q->flags&CC_ALL_BLOCKS)||((q->blocks[block>>5]>>(block&31))&1u);}
/* Every block that aliases the selected saved row must be in scope. */
static int cc_row_scope(const project_t *p,const cc_recipe *q,unsigned pattern,unsigned lane){
 unsigned found=0;for(unsigned b=0;b<p->arr.song.len;b++)if(p->arr.song.bar[b].pat[cc_part(lane)]==pattern){found=1;if(!cc_block_selected(q,b))return VR_UNSUPPORTED;}
 return found||(q->flags&CC_UNUSED)?VR_OK:VR_MISSING;
}
static int cc_hierarchy(const cp_inputs *in,unsigned pattern,unsigned lane){
 const project_t *p=in->base.project;const mh_table *h=&in->base.hierarchy->base.legacy;
 int bits=hgen_state_from(h,1,1,255,pattern,lane);if(bits<0)return bits;
 for(unsigned b=0;b<p->arr.song.len;b++)if(p->arr.song.bar[b].pat[cc_part(lane)]==pattern){int v=hgen_state_from(h,1,1,b,pattern,lane);if(v<0)return v;bits|=v;}
 return bits;
}
/* Intersect final pitch/range context and union locks for ALL referencing
 * blocks. No caller-provided pitch mask can bypass the final harmony. */
static int cc_request(const cp_inputs *in,const cc_recipe *q,const project_t *p,unsigned pattern,unsigned bass,sg_request *out){
 const mh_table *h=&in->base.hierarchy->base.legacy;sc_recipe r={0};r.version=1;r.seed=sr_rank(q->settings.seed,64+pattern*24+22+bass);r.mode=q->note_mode;r.amount=q->note_amount;r.key_scale_lock=q->force_key;
 unsigned found=0;sg_request merged={0};
 for(unsigned b=0;b<p->arr.song.len;b++)if(p->arr.song.bar[b].pat[PART_303A+bass]==pattern){
  sg_request v;r.block=(uint8_t)b;int rc=sc_request_from(p,&in->base.project->synth.locks,h,1,1,pattern,bass,&r,&v);if(rc!=VR_OK)return rc;
  if(!found)merged=v;else {merged.pitch_classes&=v.pitch_classes;if(v.low>merged.low)merged.low=v.low;if(v.high<merged.high)merged.high=v.high;
   for(unsigned i=0;i<6;i++){merged.path[i].fields|=v.path[i].fields;merged.path[i].steps[0]|=v.path[i].steps[0];merged.path[i].steps[1]|=v.path[i].steps[1];}}
  found++;
 }
 if(!found){r.block=0;int rc=sc_request_from(p,&in->base.project->synth.locks,h,1,1,pattern,bass,&r,&merged);if(rc!=VR_OK)return rc;}
 const note_constraint_config *nc=&p->synth.constraints;if(nc->enabled){if(nc->low>merged.low)merged.low=nc->low;if(nc->high<merged.high)merged.high=nc->high;}
 for(unsigned s=0;s<64;s++)if(ps_step(&in->base,ML_NOTE,pattern,22+bass,s)>0)merged.path[5].steps[s>>5]|=1u<<(s&31);
 if(!merged.pitch_classes||merged.low>merged.high)return VR_MISSING;
 if(gg_fields(&merged)&(SG_SEED|SG_SCOPE))merged.seed=in->base.project->pat[pattern].bass[bass].gen.seed;
 *out=merged;return VR_OK;
}
static int cc_output(const cp_inputs *in,const cc_recipe *q,const void *out,unsigned size){return cp_output(in,&q->settings,out,size)&&!ud_overlap(out,size,q,sizeof *q);}
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
static POLY_COLD unsigned cc_recipe_fault(const cc_recipe *q){
 if(q->budget>4096)return PD_CONTENT_BUDGET;
 if(q->flags&~7u)return PD_CONTENT_FLAGS;
 if(q->lanes&~0xffffffu)return PD_CONTENT_LANES;
 if(q->note_mode>=GEN_MODES)return PD_CONTENT_NOTE_MODE;
 if(q->bass_mode<CC_NOTES||q->bass_mode>CC_LINE)return PD_CONTENT_BASS_MODE;
 if(q->note_amount>64)return PD_CONTENT_AMOUNT;
 if(q->force_key>1)return PD_CONTENT_FORCE_KEY;
 if(q->reserved)return PD_CONTENT_RESERVED;
 return 0;
}
static int cc_invalid(const cp_inputs *in,unsigned detail,unsigned block){pd_emit(in->trace,PD_FINAL,PD_FINAL_CONTENT_RECIPE,PD_INVALID,detail,65535,block);return VR_INVALID;}
#endif
static POLY_COLD int cc_plan_domains(const cp_inputs *input,const cc_recipe *q,project_t *candidate,cc_work *work,cc_report *report,uint32_t lanes){
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if(!input||!q||!ps_valid(&input->base)||!cp_trace_disjoint(input,input,sizeof *input)||!cp_trace_disjoint(input,q,sizeof *q)||!cp_trace_valid(input,&q->settings))return VR_INVALID;
 unsigned failure=cc_recipe_fault(q);
#else
 if(!input||!q||!ps_valid(&input->base)||!cp_trace_disjoint(input,input,sizeof *input)||!cp_trace_disjoint(input,q,sizeof *q)||q->budget>4096||(q->flags&~7u)||(q->lanes&~0xffffffu)||q->note_mode>=GEN_MODES||q->bass_mode<CC_NOTES||q->bass_mode>CC_LINE||q->note_amount>64||q->force_key>1||q->reserved)return VR_INVALID;
#endif
 cp_inputs in=*input;lanes&=q->lanes;
 if(!cc_output(&in,q,candidate,sizeof *candidate)||!cc_output(&in,q,work,sizeof *work)||!cc_output(&in,q,report,sizeof *report)||ud_overlap(candidate,sizeof *candidate,work,sizeof *work)||ud_overlap(candidate,sizeof *candidate,report,sizeof *report)||ud_overlap(work,sizeof *work,report,sizeof *report))return VR_INVALID;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if(failure)return cc_invalid(&in,failure,65535);
#endif
 if(!arrangement_song_valid(&in.base.project->arr.song)||!sl_valid(&in.base.project->synth.locks))return VR_INVALID;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 for(unsigned b=0;b<192;b++)if((q->blocks[b>>5]>>(b&31))&1u){if(q->flags&CC_ALL_BLOCKS)return cc_invalid(&in,PD_CONTENT_ALL_BLOCKS,b);if(b>=in.base.project->arr.song.len)return cc_invalid(&in,PD_CONTENT_BLOCK_RANGE,b);}
 for(unsigned lane=0;lane<22;lane++)if((lanes>>lane)&1u){unsigned detail=q->drum[lane].density>100?0:q->drum[lane].positions>=DR_POS_COUNT?1:q->drum[lane].anchor>=DR_AN_COUNT?2:q->drum[lane].reserved?3:4;if(detail<4)return cc_invalid(&in,PD_CONTENT_DRUM_BASE+lane*4+detail,65535);}
#else
 for(unsigned b=0;b<192;b++)if(((q->blocks[b>>5]>>(b&31))&1u)&&((q->flags&CC_ALL_BLOCKS)||b>=in.base.project->arr.song.len))return VR_INVALID;
 for(unsigned lane=0;lane<22;lane++)if((lanes>>lane)&1u){if(q->drum[lane].density>100||q->drum[lane].positions>=DR_POS_COUNT||q->drum[lane].anchor>=DR_AN_COUNT||q->drum[lane].reserved)return VR_INVALID;}
#endif
 /* Validate all selected aliases before any potentially expensive generation. */
 for(unsigned p=0;p<32;p++)if((q->patterns>>p)&1u)for(unsigned l=0;l<24;l++)if((lanes>>l)&1u){int rc=cc_row_scope(in.base.project,q,p,l);if(rc!=VR_OK){pd_emit(in.trace,PD_CONTENT,p*24+l,rc==VR_UNSUPPORTED?PD_SCOPE:PD_CONTEXT,(uint32_t)rc,p,65535);return rc;}}
 cc_report result={0};int rc=cp_plan_limited(&in,&q->settings,candidate,&work->settings,&result.settings,q->budget);if(rc!=VR_OK)return rc;
 unsigned remaining=q->budget-result.settings.decisions;
 for(unsigned p=0;p<32;p++)if((q->patterns>>p)&1u)for(unsigned l=0;l<24;l++)if((lanes>>l)&1u){
  if(!remaining){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_BUDGET,0,p,65535);result.skipped_rows++;continue;}
  int hierarchy=cc_hierarchy(&in,p,l);if(hierarchy<0)return VR_INVALID;
  if(l<22){
   if(hierarchy&(1u<<MH_GATE)){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_LOCKED,MH_GATE,p,65535);result.protected_rows++;continue;}
   unsigned kit=l/11u,voice=l%11u,len=(candidate->variant.arrangement.flags&POLY_FLAG)?poly_length(candidate->pat,(const uint8_t *)&candidate->sound,p,l):candidate->pat[p].drum[kit].len;
   uint32_t before[2];memcpy(before,candidate->pat[p].drum[kit].hit[voice],sizeof before);
   uint32_t seed=sr_rank(q->settings.seed,64+p*24+l);if(!seed)seed=1;
   if(!pattern_generate_drum(candidate->pat[p].drum[kit].hit[voice],len,q->drum[l].density,q->drum[l].positions,q->drum[l].anchor,seed))return VR_INVALID;
   rc=wider_guard_generated_from(in.base.project,in.base.wider,hierarchy,candidate,p,l,len);if(rc!=VR_OK){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_CONFLICT,PD_PROTECTED_NOTE,p,65535);return rc;}
   unsigned changed=0;for(unsigned s=0;s<64;s++)if(sm_get(before,s)!=sm_get(candidate->pat[p].drum[kit].hit[voice],s))changed++;
   if(changed){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_CHANGED,changed,p,65535);remaining--;result.rows++;result.drum_rows++;result.steps+=changed;}else pd_emit(in.trace,PD_CONTENT,p*24+l,PD_UNCHANGED,0,p,65535);
  }else{
   unsigned bass=l-22;if(candidate->synth.arp[bass].enabled&&!(q->flags&CC_DORMANT)){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_POLICY,0,p,65535);result.skipped_rows++;continue;}
   bpart_t *out=&candidate->pat[p].bass[bass];if(!gs_cfg_valid(&out->gen)||out->len<1||out->len>64||out->rate>=NRATES||out->dir>=NDIRS||out->transpose>48)return VR_INVALID;work->content.before=*out;
   rc=cc_request(&in,q,candidate,p,bass,&work->content.request);if(rc!=VR_OK){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_CONTEXT,(uint32_t)rc,p,65535);return rc;}sg_request *request=&work->content.request;
   if(gg_fields(request)&SG_SCOPE){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_LOCKED,SG_SCOPE,p,65535);result.protected_rows++;continue;}
   if(q->bass_mode==CC_NOTES){sg_report nr;rc=sg_native_result(sg_preview(&work->content.before,request,&work->content.after,&nr));if(rc!=VR_OK)return rc;*out=work->content.after;}
   else {out->len=request->length;out->gen.seed=request->seed;tb3po_generate(out);out->len=work->content.before.len;}
   /* Restore saved seeds/settings; composition content uses a transient seed. */
   out->gen=work->content.before.gen;
   rc=wider_guard_generated_from(in.base.project,in.base.wider,hierarchy,candidate,p,l,request->length);if(rc!=VR_OK){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_CONFLICT,PD_PROTECTED_NOTE,p,65535);return rc;}
   if(q->bass_mode==CC_LINE){rc=sg_native_result(gg_candidate_guard(&work->content.before,request,out));if(rc!=VR_OK)return rc;}
   unsigned changed=0;for(unsigned s=0;s<64;s++)if(memcmp(&out->step[s],&work->content.before.step[s],sizeof(bstep_t)))changed++;
   if(changed){pd_emit(in.trace,PD_CONTENT,p*24+l,PD_CHANGED,changed,p,65535);remaining--;result.rows++;result.bass_rows++;result.steps+=changed;}else pd_emit(in.trace,PD_CONTENT,p*24+l,PD_UNCHANGED,0,p,65535);
  }
 }
 /* Recheck complete settings/protected projected pitches after content. */
 cp_report final={0};rc=cp_final(&in,&q->settings,candidate,&final);if(rc!=VR_OK)return rc;
 if((candidate->variant.arrangement.flags&POLY_FLAG)&&!poly_valid(candidate->pat,(const uint8_t *)&candidate->sound))return VR_INVALID;
 result.decisions=q->budget-remaining;*report=result;return VR_OK;
}

POLY_COLD int composition_content_plan(const cp_inputs *input,const cc_recipe *q,project_t *candidate,cc_work *work,cc_report *report){return cc_plan_domains(input,q,candidate,work,report,q?q->lanes:0);}
