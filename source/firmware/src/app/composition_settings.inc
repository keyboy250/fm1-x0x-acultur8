/* Private settings-candidate foundation. No publication, transport, owner
 * capture, wire API or full composition Dice capability is bound here.
 * Rhythm/content planning and final admission are separate remaining work. */
#ifndef X0X_COMPOSITION_HISTORY
#error Composition settings requires qualified mixed history and all owners
#endif
enum {CP_NOTE=1,CP_TIMING=2,CP_VOICE=4,CP_HYBRID=8,CP_ENGINE=16,CP_STRIP=32,CP_GENERATOR=64,CP_PROGRESSION=128,CP_TEMPO=256,CP_SETTINGS=511};
typedef struct {
 uint32_t version,seed;
 uint16_t budget,domains,strip_fields,generator_fields;
 uint8_t progression_fields,reserved[3];
 np_recipe note;tp_recipe timing;vo_recipe voice;hm_recipe hybrid;ep_recipe engine;
 sp_recipe strip[9];gs_recipe generator[9];pg_recipe progression[2];te_recipe tempo;
} cp_recipe;
typedef struct {
 planning_snapshot base;
 const int8_t *engine_status,*strip_status;
 const tempo_owner *tempo;
 uint32_t sample;
 pd_trace *trace;
} cp_inputs;
typedef union {
 np_change note[NP_CONTROLS];tp_change timing[TP_CONTROLS];vo_change voice[24];hm_change hybrid[HM_CONTROLS];
 struct {ep_snapshot snapshot;ep_change changes[64];} engine;
 struct {sr_cell rows[24];sp_change changes[24];} strip;
 gs_change generator[64];pg_change progression[192];
} cp_work;
typedef struct {
 uint32_t version,seed,decisions,fields,protected_controls,skipped,conflicts,unavailable;
 tempo_owner tempo_after;uint32_t tempo_changed;
} cp_report;
static unsigned cp_limit(unsigned amount,unsigned remaining){return amount<remaining?amount:remaining;}
static int cp_changed(int different,unsigned enabled,int locked,cp_report *r,pd_trace *trace,unsigned domain,unsigned control){
 if(!different)return VR_OK;if(!enabled||locked){pd_emit(trace,domain,control,locked>0?PD_LOCKED:locked<0?PD_INVALID:PD_SCOPE,0,65535,65535);return VR_INVALID;}r->fields++;return VR_OK;
}
/* Final checks include every specialised owner, not only the last domain's
 * report. This catches cross-domain interactions and packed alias companions. */
static X0X_CONTROL_SIZE int cp_final(const cp_inputs *in,const cp_recipe *q,const project_t *p,cp_report *r){
 const planning_snapshot *s=&in->base;const project_t *a=s->project;ep_source e={a,&s->hierarchy->base,sizeof *s->hierarchy,1};
 unsigned fatal=!synth_project_valid(&p->synth)?PD_SCHEMA_SYNTH:!variant_valid(&p->variant)?PD_SCHEMA_MUSICAL:!phase_saved_valid(&p->variant,&p->arr.song)?PD_SCHEMA_PHASE:!kick_settings_valid(&p->kick)?PD_SCHEMA_KICK:!arrangement_song_valid(&p->arr.song)?PD_SCHEMA_SONG:0;
 if(fatal){pd_emit(in->trace,PD_FINAL,PD_FINAL_SCHEMA,PD_INVALID,fatal,65535,65535);return VR_INVALID;}
 fatal=memcmp(&a->set,&p->set,sizeof a->set)?PD_IMAGE_SETTINGS:memcmp(&a->synth.locks,&p->synth.locks,sizeof a->synth.locks)?PD_IMAGE_SYNTH_LOCKS:a->synth.constraints.locks!=p->synth.constraints.locks?PD_IMAGE_NOTE_LOCKS:0;
 if(fatal){pd_emit(in->trace,PD_FINAL,PD_FINAL_LOCK_IMAGE,PD_LOCKED,fatal,65535,65535);return VR_INVALID;}
 for(unsigned c=0;c<24;c++)if(vo_get(a,c)!=vo_get(p,c)&&cp_changed(1,q->domains&CP_VOICE,ps_lock_path(s,c,255),r,in->trace,PD_VOICE,c)!=VR_OK)return VR_INVALID;
 for(unsigned c=0;c<HM_CONTROLS;c++)if(hm_get(a,c)!=hm_get(p,c)&&cp_changed(1,q->domains&CP_HYBRID,ps_lock_path(s,24+c,255),r,in->trace,PD_HYBRID,c)!=VR_OK)return VR_INVALID;
 for(unsigned c=0;c<NP_CONTROLS;c++)if(np_get(a,c)!=np_get(p,c)&&cp_changed(1,q->domains&CP_NOTE,np_lock_from(s,c,255),r,in->trace,PD_NOTE,c)!=VR_OK)return VR_INVALID;
 for(unsigned c=0;c<TP_CONTROLS;c++)if(tp_get(a,c)!=tp_get(p,c)&&cp_changed(1,q->domains&CP_TIMING,tp_path_from(s,c,255),r,in->trace,PD_TIMING,c)!=VR_OK)return VR_INVALID;
 for(unsigned c=0;c<EP_CONTROLS;c++)if(ep_saved_from(&e,c)!=*((const uint8_t *)p+MX_NODE_OFFSET(&mx_nodes[ep_record(c)]))&&cp_changed(1,q->domains&CP_ENGINE,ep_record_scope_from(&e,ep_record(c),255),r,in->trace,PD_ENGINE,c)!=VR_OK)return VR_INVALID;
 for(unsigned lane=0;lane<24;lane++)for(unsigned field=0;field<9;field++)if(sp_config_value(&a->variant.strip[lane],field)!=sp_config_value(&p->variant.strip[lane],field)&&cp_changed(1,(q->domains&CP_STRIP)&&(q->strip_fields&(1u<<field)),ep_record_scope_from(&e,sp_record(lane,field),255),r,in->trace,PD_STRIP,lane*9+field)!=VR_OK)return VR_INVALID;
 for(unsigned slot=0;slot<64;slot++)for(unsigned field=0;field<9;field++){
  uint32_t before=gs_value_from(a,e.hierarchy,slot,field),after=gs_value_from(p,e.hierarchy,slot,field);if(before==after)continue;
  gs_recipe g={0};g.field=(uint8_t)field;g.block=255;if(cp_changed(1,(q->domains&CP_GENERATOR)&&(q->generator_fields&(1u<<field)),gs_locked_from(a,e.hierarchy,&g,slot),r,in->trace,PD_GENERATOR,slot*9+field)!=VR_OK)return VR_INVALID;
 }
 for(unsigned b=0;b<a->arr.song.len;b++)for(unsigned field=0;field<2;field++){
  unsigned before=field?1u+(a->arr.song.bar[b].mute>>5)+(a->variant.arrangement.degree[b]&24u):a->variant.arrangement.degree[b]&7u;
  unsigned after=field?1u+(p->arr.song.bar[b].mute>>5)+(p->variant.arrangement.degree[b]&24u):p->variant.arrangement.degree[b]&7u;
  if(cp_changed(before!=after,(q->domains&CP_PROGRESSION)&&(q->progression_fields&(1u<<field)),mh_progress_path(&e.hierarchy->legacy,b,field),r,in->trace,PD_PROGRESSION,b*2+field)!=VR_OK)return VR_INVALID;
 }
 for(unsigned part=0;part<2;part++)if(vo_note_guard_from(s,p,part)!=1){pd_emit(in->trace,PD_FINAL,part,PD_CONFLICT,PD_PROTECTED_NOTE,65535,65535);return VR_UNSUPPORTED;}if(np_note_guard_from(s,p)!=1){pd_emit(in->trace,PD_FINAL,2,PD_CONFLICT,PD_PROTECTED_NOTE,65535,65535);return VR_UNSUPPORTED;}
 for(unsigned part=0;part<2;part++)if(p->synth.arp[part].enabled){
  const note_constraint_config *nc=&p->synth.constraints,*old=&a->synth.constraints;unsigned scale=harmony_scale_mask(p->variant.arrangement.key,p->variant.arrangement.mode);
  for(unsigned i=0;i<4;i++){
   unsigned note=p->synth.arp[part].note[i],before=a->synth.arp[part].note[i],introduced=!a->synth.arp[part].enabled||note!=before;
   int violation=nc->enabled&&(note<nc->low||note>nc->high),prior=old->enabled&&(before<old->low||before>old->high);
   if((violation&&(introduced||!prior))||(introduced&&p->synth.locks.key_scale_lock&&!(scale&(1u<<(note%12))))){pd_emit(in->trace,PD_FINAL,3+part*4+i,PD_CONFLICT,(violation&&(introduced||!prior)?PD_RANGE:0)|(introduced&&p->synth.locks.key_scale_lock&&!(scale&(1u<<(note%12)))?PD_KEY:0),65535,65535);return VR_UNSUPPORTED;}
  }
 }
 return VR_OK;
}
static int cp_trace_disjoint(const cp_inputs *in,const void *out,unsigned bytes){
 const pd_trace *t=in->trace;if(!pd_valid(t))return 0;return !t||(!ud_overlap(out,bytes,t,sizeof *t)&&(!t->capacity||!ud_overlap(out,bytes,t->rows,t->capacity*sizeof *t->rows)));
}
static int cp_trace_region(const cp_inputs *in,const cp_recipe *q,const void *out,unsigned bytes){return ps_output(&in->base,out,bytes)&&!ud_overlap(out,bytes,in,sizeof *in)&&!ud_overlap(out,bytes,q,sizeof *q)&&(!in->engine_status||!ud_overlap(out,bytes,in->engine_status,EP_CONTROLS))&&(!in->strip_status||!ud_overlap(out,bytes,in->strip_status,24))&&(!in->tempo||!ud_overlap(out,bytes,in->tempo,sizeof *in->tempo));}
static int cp_trace_valid(const cp_inputs *in,const cp_recipe *q){
 pd_trace *t=in->trace;if(!t)return 1;if(!pd_valid(t)||t->total||!cp_trace_region(in,q,t,sizeof *t))return 0;for(unsigned i=0;i<PD_REASONS;i++)if(t->count[i])return 0;
 return !t->capacity||(cp_trace_region(in,q,t->rows,t->capacity*sizeof *t->rows)&&!ud_overlap(t,sizeof *t,t->rows,t->capacity*sizeof *t->rows));
}
static int cp_output(const cp_inputs *in,const cp_recipe *q,const void *out,unsigned bytes){
 if(!ps_output(&in->base,out,bytes)||ud_overlap(out,bytes,q,sizeof *q)||!cp_trace_disjoint(in,out,bytes))return 0;
 if(in->engine_status&&ud_overlap(out,bytes,in->engine_status,EP_CONTROLS))return 0;
 if(in->strip_status&&ud_overlap(out,bytes,in->strip_status,24))return 0;
 return !in->tempo||!ud_overlap(out,bytes,in->tempo,sizeof *in->tempo);
}
/* Pure classification only. Trace emission follows all output/alias checks. */
static POLY_COLD unsigned cp_recipe_fault(const cp_recipe *q){
 if(q->version!=1)return PD_RECIPE_VERSION;
 if(q->budget>4096)return PD_RECIPE_BUDGET;
 if(q->domains&~CP_SETTINGS)return PD_RECIPE_DOMAINS;
 if(q->strip_fields&~511u)return PD_RECIPE_STRIP_FIELDS;
 if(q->generator_fields&~511u)return PD_RECIPE_GENERATOR_FIELDS;
 if(q->progression_fields&~3u)return PD_RECIPE_PROGRESSION_FIELDS;
 if(q->reserved[0]||q->reserved[1]||q->reserved[2])return PD_RECIPE_RESERVED;
 if((q->domains&CP_NOTE)&&!np_valid_recipe(&q->note))return PD_RECIPE_NOTE;
 if((q->domains&CP_TIMING)&&!tp_valid_recipe(&q->timing))return PD_RECIPE_TIMING;
 if((q->domains&CP_VOICE)&&!vo_valid_recipe(&q->voice))return PD_RECIPE_VOICE;
 if((q->domains&CP_HYBRID)&&!hm_valid_recipe(&q->hybrid))return PD_RECIPE_HYBRID;
 if((q->domains&CP_ENGINE)&&q->engine.amount>64)return PD_RECIPE_ENGINE;
 if((q->domains&CP_TEMPO)&&!te_valid_recipe(&q->tempo))return PD_RECIPE_TEMPO;
 for(unsigned field=0;field<9;field++){
  if((q->strip_fields&(1u<<field))&&!sp_valid_recipe(&q->strip[field]))return PD_RECIPE_STRIP;
  if((q->generator_fields&(1u<<field))&&q->generator[field].amount>64)return PD_RECIPE_GENERATOR;
 }
 for(unsigned field=0;field<2;field++)if((q->progression_fields&(1u<<field))&&q->progression[field].amount>192)return PD_RECIPE_PROGRESSION;
 if(!!(q->domains&CP_STRIP)!=!!q->strip_fields||!!(q->domains&CP_GENERATOR)!=!!q->generator_fields||!!(q->domains&CP_PROGRESSION)!=!!q->progression_fields)return PD_RECIPE_SELECTION;
 return 0;
}
static POLY_COLD int cp_plan_limited(const cp_inputs *input,const cp_recipe *q,project_t *candidate,cp_work *work,cp_report *report,unsigned budget){
 if(!input||!q||!ps_valid(&input->base)||!pd_valid(input->trace)||!cp_trace_valid(input,q))return VR_INVALID;cp_inputs in=*input;
 unsigned failure=cp_recipe_fault(q);
 if(!cp_output(&in,q,candidate,sizeof *candidate)||!cp_output(&in,q,work,sizeof *work)||!cp_output(&in,q,report,sizeof *report)||ud_overlap(candidate,sizeof *candidate,work,sizeof *work)||ud_overlap(candidate,sizeof *candidate,report,sizeof *report)||ud_overlap(work,sizeof *work,report,sizeof *report))return VR_INVALID;
 if(failure){pd_emit(in.trace,PD_FINAL,PD_FINAL_RECIPE,PD_INVALID,failure,65535,65535);return VR_INVALID;}
 const project_t *a=in.base.project;failure=!sx_valid(in.base.hierarchy)?PD_SOURCE_HIERARCHY:!synth_project_valid(&a->synth)?PD_SOURCE_SYNTH:!variant_valid(&a->variant)?PD_SOURCE_MUSICAL:!arrangement_song_valid(&a->arr.song)?PD_SOURCE_SONG:0;
 if(failure){pd_emit(in.trace,PD_FINAL,PD_FINAL_SOURCE,PD_INVALID,failure,65535,65535);return VR_INVALID;}
 failure=(q->domains&CP_ENGINE)&&!in.engine_status?PD_INPUT_ENGINE:(q->domains&CP_STRIP)&&!in.strip_status?PD_INPUT_STRIP:(q->domains&CP_TEMPO)&&(!in.tempo||!tempo_owner_valid(in.tempo))?PD_INPUT_TEMPO:0;
 if(failure){pd_emit(in.trace,PD_FINAL,PD_FINAL_OWNER_INPUT,PD_CONTEXT,failure,65535,65535);return VR_INVALID;}
 if(q->domains&CP_TIMING){unsigned failure=!(a->variant.arrangement.flags&POLY_FLAG)?PD_POLY_DISABLED:!poly_sync_enabled((const uint8_t *)&a->sound)?PD_POLY_UNSYNCED:!poly_valid(a->pat,(const uint8_t *)&a->sound)?PD_POLY_INVALID:0;if(failure){pd_emit(in.trace,PD_FINAL,PD_FINAL_POLY,PD_CONTEXT,failure,65535,65535);return VR_UNSUPPORTED;}}
 budget=cp_limit(budget,q->budget);*candidate=*a;cp_report result={0};result.version=1;result.seed=q->seed;unsigned left=budget;int rc;
 if(q->domains&CP_NOTE){np_recipe r=q->note;r.seed=sr_rank(q->seed,1);r.amount=(uint8_t)cp_limit(r.amount,left);np_report v;rc=np_plan_trace(&in.base,&r,candidate,work->note,&v,in.trace);if(rc!=VR_OK)return rc;left-=v.changed;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;}
 if(q->domains&CP_TIMING){tp_recipe r=q->timing;r.seed=sr_rank(q->seed,2);r.amount=(uint8_t)cp_limit(r.amount,left);tp_report v;rc=tp_plan_trace(&in.base,&r,candidate,work->timing,&v,in.trace);if(rc!=VR_OK)return rc;left-=v.decisions;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;}
 if(q->domains&CP_VOICE){vo_recipe r=q->voice;r.seed=sr_rank(q->seed,3);r.amount=(uint8_t)cp_limit(r.amount,left);vo_report v;rc=vo_plan_trace(&in.base,&r,candidate,work->voice,&v,in.trace);if(rc!=VR_OK)return rc;left-=v.changed;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;}
 if(q->domains&CP_HYBRID){hm_recipe r=q->hybrid;r.seed=sr_rank(q->seed,4);r.amount=(uint8_t)cp_limit(r.amount,left);hm_report v;rc=hm_plan_trace(&in.base,&r,in.sample,candidate,work->hybrid,&v,in.trace);if(rc!=VR_OK)return rc;left-=v.changed;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;}
 ep_source source={a,&in.base.hierarchy->base,sizeof *in.base.hierarchy,1};
 if(q->domains&CP_ENGINE){ep_recipe r=q->engine;r.seed=sr_rank(q->seed,5);r.amount=(uint8_t)cp_limit(r.amount,left);ep_report v;rc=ep_snapshot_prepare_trace(&source,&r,in.engine_status,&work->engine.snapshot,&v,in.trace);if(rc!=VR_OK)return rc;ep_ranked_trace(&source,&r,&work->engine.snapshot,work->engine.changes,&v,in.trace);for(unsigned i=0;i<v.changed;i++){ep_patch patch;ep_make_patch_from(&source,work->engine.changes[i].control,work->engine.changes[i].after,&patch);for(unsigned j=0;j<patch.count;j++)*((uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[patch.record[j]]))=patch.value[j];}left-=v.changed;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;result.unavailable+=v.unavailable;}
 if(q->domains&CP_STRIP)for(unsigned field=0;field<9;field++)if(q->strip_fields&(1u<<field)){sp_recipe r=q->strip[field];if(r.field!=field)return VR_INVALID;r.seed=sr_rank(q->seed,16+field);r.amount=(uint8_t)cp_limit(r.amount,left);sp_report v;rc=sp_snapshot_trace(&source,&r,in.strip_status,work->strip.rows,in.trace);if(rc!=VR_OK)return rc;int planned=sp_plan_trace(&r,work->strip.rows,work->strip.changes,24,&v,in.trace);if(planned!=1)return VR_INVALID;for(unsigned i=0;i<v.changed;i++)if(!sp_set(&candidate->variant.strip[work->strip.changes[i].lane],field,work->strip.changes[i].after))return VR_INVALID;left-=v.changed;result.protected_controls+=v.protected_sounds;result.skipped+=v.skipped;result.unavailable+=v.unavailable;}
 if(q->domains&CP_GENERATOR)for(unsigned field=0;field<9;field++)if(q->generator_fields&(1u<<field)){gs_recipe r=q->generator[field];if(r.field!=field)return VR_INVALID;r.seed=sr_rank(q->seed,32+field);r.amount=(uint8_t)cp_limit(r.amount,left);gs_report v;rc=gs_plan_trace(a,source.hierarchy,&r,work->generator,64,&v,in.trace);if(rc!=VR_OK)return rc;for(unsigned i=0;i<v.changed;i++){gs_change *c=&work->generator[i];tb3po_cfg_t *g=&candidate->pat[c->slot/2].bass[c->slot%2].gen;if(field<8)((uint8_t *)g)[field]=(uint8_t)c->after;else g->seed=c->after;}left-=v.changed;result.protected_controls+=v.protected_settings;result.skipped+=v.skipped;}
 if(q->domains&CP_PROGRESSION)for(unsigned field=0;field<2;field++)if(q->progression_fields&(1u<<field)){pg_recipe r=q->progression[field];if(r.field!=field)return VR_INVALID;r.seed=sr_rank(q->seed,48+field);r.amount=(uint16_t)cp_limit(r.amount,left);pg_report v;rc=pg_native_plan_trace(candidate,&source.hierarchy->legacy,&r,work->progression,192,&v,in.trace);if(rc!=VR_OK)return rc;for(unsigned i=0;i<v.changed;i++){pg_change *c=&work->progression[i];pg_pack_change(&candidate->variant.arrangement.degree[c->block],&candidate->arr.song.bar[c->block].mute,&candidate->variant.arrangement.flags,field,c->after);}left-=v.changed;result.protected_controls+=v.protected_blocks;result.skipped+=v.skipped;}
 if(q->domains&CP_TEMPO){te_recipe r=q->tempo;r.seed=sr_rank(q->seed,6);if(!left)r.amount_x10=0;te_report v;rc=te_plan_trace(&in.base,&r,in.tempo,&v,in.trace);if(rc!=VR_OK)return rc;left-=v.changed;result.tempo_after=v.after;result.tempo_changed=v.changed;result.protected_controls+=v.protected_controls;result.skipped+=v.skipped;result.conflicts+=v.conflicts;}
 result.decisions=budget-left;rc=cp_final(&in,q,candidate,&result);if(rc!=VR_OK)return rc;result.fields+=result.tempo_changed;*report=result;return VR_OK;
}

POLY_COLD int composition_settings_plan(const cp_inputs *input,const cp_recipe *q,project_t *candidate,cp_work *work,cp_report *report){return cp_plan_limited(input,q,candidate,work,report,q?q->budget:0);}
