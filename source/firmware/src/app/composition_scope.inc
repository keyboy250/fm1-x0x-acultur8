/* Complete candidate scope policy. Existing component recipes remain usable
 * independently; this boundary owns the single composition scope. */
enum {CS_SHARED=1,CS_VARIATION=0,CS_REGENERATE=1,CS_DRUMS=1,CS_BASS=2};
typedef struct {cc_recipe content;uint8_t rights,content_domains,reserved[2];} cs_recipe;
typedef struct {uint32_t patterns,lanes,blocks[6];uint8_t flags,rights,reserved[2];} cs_scope;
typedef struct {cc_report candidate;uint32_t local_fields,shared_fields;} cs_report;
static int cs_scope_valid(const project_t *p,const cs_scope *s){
 if(!p||!s||!arrangement_song_valid(&p->arr.song)||(s->lanes&~0xffffffu)||(s->flags&~7u)||(s->rights&~CS_SHARED)||s->reserved[0]||s->reserved[1])return 0;
 for(unsigned b=0;b<192;b++)if(((s->blocks[b>>5]>>(b&31))&1u)&&((s->flags&CC_ALL_BLOCKS)||b>=p->arr.song.len))return 0;
 return 1;
}
static int cs_owner_allowed(const project_t *p,const cs_recipe *q,unsigned pattern,uint32_t lanes){
 const cc_recipe *c=&q->content;if(!lanes||(lanes&~0xffffffu)||(lanes&c->lanes)!=lanes)return 0;
 if(pattern==65535)return !!(q->rights&CS_SHARED);
 if(pattern>=32||!((c->patterns>>pattern)&1u))return 0;
 for(unsigned l=0;l<24;l++)if((lanes>>l)&1u)if(cc_row_scope(p,c,pattern,l)!=VR_OK)return 0;
 return 1;
}
static uint32_t cs_special_value(const project_t *p,unsigned record){
 return record<24?vo_get(p,record):record<179?(uint32_t)hm_get(p,record-24):record<353?np_get(p,record-179):record>353?tp_get(p,record-354):0;
}
static uint32_t cs_extended_value(const project_t *p,const mx_node *r){
 const uint8_t *v=(const uint8_t *)p+MX_NODE_OFFSET(r);return MX_NODE_WIDTH(r)==4?(uint32_t)v[0]|((uint32_t)v[1]<<8)|((uint32_t)v[2]<<16)|((uint32_t)v[3]<<24):MX_NODE_WIDTH(r)==2?(uint32_t)v[0]|((uint32_t)v[1]<<8):v[0]&MX_NODE_MASK(r);
}
static int cs_block_allowed(const project_t *p,const cs_recipe *q,unsigned block,uint32_t lanes){
 const cc_recipe *c=&q->content;if(block>=p->arr.song.len||!cc_block_selected(c,block)||(c->lanes&lanes)!=lanes)return 0;
 for(unsigned l=0;l<24;l++)if((lanes>>l)&1u){unsigned pattern=p->arr.song.bar[block].pat[cc_part(l)];if(pattern>=32||!((c->patterns>>pattern)&1u))return 0;}
 return 1;
}
/* Check actual logical values after all cross-domain companion writes. A
 * selected macro cannot silently admit an unselected shared owner. */
static int cs_final_scope(const cp_inputs *in,const cs_recipe *q,const project_t *p,const cc_report *planned,cs_report *out){
 const project_t *a=in->base.project;cs_report r={0};r.candidate=*planned;
 if((a->variant.arrangement.flags^p->variant.arrangement.flags)&(ARR_ENABLED|ARR_EXTENDED|POLY_FLAG)){if(!cs_owner_allowed(a,q,65535,0xffffffu)){pd_emit(in->trace,PD_FINAL,0,PD_SCOPE,PD_OWNER_GLOBAL,65535,65535);return VR_UNSUPPORTED;}r.shared_fields++;}
 for(unsigned record=0;record<SX_RECORDS;record++)if(record!=353&&cs_special_value(a,record)!=cs_special_value(p,record)){
  const sx_node *n=&sx_nodes[record];if(!cs_owner_allowed(a,q,SX_NODE_PATTERN(n),LOCK_NODE_LANES(n))){pd_emit(in->trace,PD_FINAL,record,PD_SCOPE,PD_OWNER_SPECIAL,SX_NODE_PATTERN(n),65535);return VR_UNSUPPORTED;}if(SX_NODE_PATTERN(n)==65535)r.shared_fields++;else r.local_fields++;
 }
 for(unsigned record=0;record<MX_RECORDS;record++){
  const mx_node *n=&mx_nodes[record];if(cs_extended_value(a,n)==cs_extended_value(p,n))continue;
  if(!cs_owner_allowed(a,q,MX_NODE_PATTERN(n),MX_NODE_LANES(n))){pd_emit(in->trace,PD_FINAL,record,PD_SCOPE,PD_OWNER_EXTENDED,MX_NODE_PATTERN(n),65535);return VR_UNSUPPORTED;}if(MX_NODE_PATTERN(n)==65535)r.shared_fields++;else r.local_fields++;
 }
 for(unsigned block=0;block<a->arr.song.len;block++){
  unsigned before=a->variant.arrangement.degree[block],after=p->variant.arrangement.degree[block];
  if((before&7u)!=(after&7u)){if(!cs_block_allowed(a,q,block,0xc00000u)){pd_emit(in->trace,PD_FINAL,block*2,PD_SCOPE,PD_OWNER_PROGRESSION,65535,block);return VR_UNSUPPORTED;}r.local_fields++;}
  if((before&24u)!=(after&24u)||(a->arr.song.bar[block].mute>>5)!=(p->arr.song.bar[block].mute>>5)){if(!cs_block_allowed(a,q,block,0xffffffu)){pd_emit(in->trace,PD_FINAL,block*2+1,PD_SCOPE,PD_OWNER_PROGRESSION,65535,block);return VR_UNSUPPORTED;}r.local_fields++;}
 }
 if(planned->settings.tempo_changed){if(!cs_owner_allowed(a,q,65535,0xffffffu)){pd_emit(in->trace,PD_FINAL,353,PD_SCOPE,PD_OWNER_TEMPO,65535,65535);return VR_UNSUPPORTED;}r.shared_fields++;}
 *out=r;return VR_OK;
}
static int cs_output(const cp_inputs *in,const cs_recipe *q,const void *out,unsigned bytes){return cc_output(in,&q->content,out,bytes)&&!ud_overlap(out,bytes,q,sizeof *q);}
POLY_COLD int composition_plan(const cp_inputs *input,const cs_recipe *q,project_t *candidate,cc_work *work,cs_report *report){
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if(!input||!q||!ps_valid(&input->base)||!cp_trace_disjoint(input,input,sizeof *input)||!cp_trace_disjoint(input,q,sizeof *q)||!cp_trace_valid(input,&q->content.settings))return VR_INVALID;
 unsigned failure=(q->rights&~CS_SHARED)?PD_OUTER_RIGHTS:(q->content_domains&~3u)?PD_OUTER_DOMAINS:q->reserved[0]?PD_OUTER_RESERVED_A:q->reserved[1]?PD_OUTER_RESERVED_B:0;cp_inputs in=*input;
#else
 if(!input||!q||!ps_valid(&input->base)||!cp_trace_disjoint(input,input,sizeof *input)||!cp_trace_disjoint(input,q,sizeof *q)||(q->rights&~CS_SHARED)||(q->content_domains&~3u)||q->reserved[0]||q->reserved[1])return VR_INVALID;cp_inputs in=*input;
#endif
 if(!cs_output(&in,q,candidate,sizeof *candidate)||!cs_output(&in,q,work,sizeof *work)||!cs_output(&in,q,report,sizeof *report)||ud_overlap(candidate,sizeof *candidate,work,sizeof *work)||ud_overlap(candidate,sizeof *candidate,report,sizeof *report)||ud_overlap(work,sizeof *work,report,sizeof *report))return VR_INVALID;
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
 if(failure){pd_emit(in.trace,PD_FINAL,PD_FINAL_OUTER_RECIPE,PD_INVALID,failure,65535,65535);return VR_INVALID;}
#endif
 uint32_t lanes=((q->content_domains&CS_DRUMS)?0x3fffffu:0)|((q->content_domains&CS_BASS)?0xc00000u:0);cc_report planned;int rc=cc_plan_domains(&in,&q->content,candidate,work,&planned,lanes);if(rc!=VR_OK)return rc;cs_report result;
 rc=cs_final_scope(&in,q,candidate,&planned,&result);if(rc!=VR_OK)return rc;*report=result;return VR_OK;
}
/* Defaults make content from the current musical context. Settings stay
 * explicit opt-ins in the complete nine-domain nested recipe. Variation keeps
 * occupied density and key/tempo/sounds; regeneration uses sparse drum roles
 * and the current stored bass generator. Neither profile changes track state. */
POLY_COLD int composition_defaults(const cp_inputs *input,const cs_scope *scope,unsigned style,uint32_t seed,unsigned budget,cs_recipe *out){
 if(!input||!ps_valid(&input->base)||!scope||style>CS_REGENERATE||budget>4096||!cs_scope_valid(input->base.project,scope)||!ps_output(&input->base,out,sizeof *out)||ud_overlap(out,sizeof *out,input,sizeof *input)||ud_overlap(out,sizeof *out,scope,sizeof *scope)||(input->engine_status&&ud_overlap(out,sizeof *out,input->engine_status,EP_CONTROLS))||(input->strip_status&&ud_overlap(out,sizeof *out,input->strip_status,24))||(input->tempo&&ud_overlap(out,sizeof *out,input->tempo,sizeof *input->tempo)))return VR_INVALID;
 if(!synth_project_valid(&input->base.project->synth)||!variant_valid(&input->base.project->variant)||!sx_valid(input->base.hierarchy))return VR_INVALID;
 const project_t *p=input->base.project;if((p->variant.arrangement.flags&POLY_FLAG)&&!poly_valid(p->pat,(const uint8_t *)&p->sound))return VR_INVALID;cs_recipe r={0};cc_recipe *c=&r.content;c->settings.version=1;c->settings.seed=seed;c->settings.budget=(uint16_t)budget;c->patterns=scope->patterns;c->lanes=scope->lanes;memcpy(c->blocks,scope->blocks,sizeof c->blocks);c->flags=scope->flags;c->budget=(uint16_t)budget;r.rights=scope->rights;r.content_domains=CS_DRUMS|CS_BASS;
 c->note_mode=GEN_KEY;c->bass_mode=style==CS_VARIATION?CC_NOTES:CC_LINE;c->note_amount=style==CS_VARIATION?8:64;
 static const uint8_t density[22]={25,12,6,6,6,6,12,50,12,3,6,25,12,6,6,6,6,12,6,6,12,50};
 for(unsigned lane=0;lane<24;lane++)if((c->lanes>>lane)&1u){
  unsigned hits=0,steps=0,minimum=64;
  for(unsigned pattern=0;pattern<32;pattern++)if((c->patterns>>pattern)&1u){
   int rc=cc_row_scope(p,c,pattern,lane);if(rc!=VR_OK)return rc;
   unsigned length=(p->variant.arrangement.flags&POLY_FLAG)?poly_length(p->pat,(const uint8_t *)&p->sound,pattern,lane):lane<22?p->pat[pattern].drum[lane/11].len:p->pat[pattern].bass[lane-22].len;
   if(length<1||length>64)return VR_INVALID;if(length<minimum)minimum=length;
   if(lane<22){steps+=length;for(unsigned s=0;s<length;s++)hits+=(unsigned)sm_get(p->pat[pattern].drum[lane/11].hit[lane%11],s);}
  }
  if(lane<22){c->drum[lane].density=(uint8_t)(style==CS_VARIATION?(steps?(100u*hits+steps/2)/steps:0):density[lane]);c->drum[lane].positions=DR_POS_ALL;
   unsigned voice=lane%11u;if(!voice)c->drum[lane].anchor=(uint8_t)(style==CS_VARIATION?DR_AN_BEATLOCK:DR_AN_BEAT);else if(voice==1&&minimum>=5)c->drum[lane].anchor=(uint8_t)(style==CS_VARIATION?DR_AN_BACKLOCK:DR_AN_BACK);
  }
 }
 *out=r;return VR_OK;
}
