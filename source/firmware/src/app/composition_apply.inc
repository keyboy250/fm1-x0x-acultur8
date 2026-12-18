#include "composition_apply.h"
typedef char ca_workspace_fit[(sizeof(ca_publication)<=sizeof(cc_work))?1:-1];
#ifdef X0X_COMPOSITION_STAGING
#include "performance_admission.h"
#endif
typedef struct {const ca_publication *publication;const cx_witness *review;
#ifdef X0X_COMPOSITION_STAGING
 const performance_route_guard *route;
#endif
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 cx_error_info *error;
#endif
} ca_commit_context;
static int ca_add(ca_publication *p,unsigned kind,unsigned target,unsigned voice,unsigned index,unsigned value){
 if(p->count>=CA_MAX_COMMANDS)return VR_FULL;p->packet[p->count++]=engine_composition_packet(kind,target,voice,index,value);return VR_OK;
}
static int ca_param(ca_publication *p,const project_t *candidate,unsigned c){
 EP_METADATA_LOCAL(m,c);return ca_add(p,CA_PARAM,m->target,m->voice,m->index,*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])));
}
/* Actual write closure, including complete808 selector rows and ordered master
 * macro children. Readback-unavailable, unchanged owners are never restored. */
#ifdef X0X_COMPOSITION_APPLY_ERRORS
#define CA_REFUSE(rc,stage,detail) do {cx_error_set(error,stage,detail);return (rc);} while(0)
static int ca_prepare_error(const project_t *candidate,ca_publication *p,cx_error_info *error){
 memset(p,0,sizeof *p);if(memcmp((const uint8_t *)&proj+UNDO_OFF,(const uint8_t *)candidate+UNDO_OFF,sizeof undo_shadow))p->flags|=CA_MUSIC;
 for(unsigned part=0;part<2;part++){
  if(vo_phase(&proj,part)!=vo_phase(candidate,part)){p->phase|=1u<<part;if(ca_add(p,CA_PHASE,part,0,0,vo_phase(candidate,part))!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);}
  if(proj.synth.fold[part]!=candidate->synth.fold[part])p->fold|=1u<<part;
  if(memcmp(&proj.synth.arp[part],&candidate->synth.arp[part],sizeof(arp_project)))p->arp|=1u<<part;
  if(memcmp(&proj.synth.modulation[part],&candidate->synth.modulation[part],sizeof(mod_config)))p->modulation|=1u<<part;
 }
 if(memcmp(&proj.kick,&candidate->kick,sizeof proj.kick))p->flags|=CA_KICK;
 if(memcmp(&proj.synth.constraints,&candidate->synth.constraints,sizeof(note_constraint_config)))p->flags|=CA_CONSTRAINTS;
 if(memcmp(&proj.variant.arrangement,&candidate->variant.arrangement,sizeof(arrangement_settings_t)))p->flags|=CA_ARR;
 for(unsigned block=0;block<proj.arr.song.len;block++)if(memcmp(&proj.arr.song.bar[block],&candidate->arr.song.bar[block],sizeof(song_bar_t)))p->flags|=CA_ARR;
 for(unsigned c=0;c<TP_CONTROLS;c++)if(tp_get(&proj,c)!=tp_get(candidate,c))p->flags|=CA_TIMING;
 for(unsigned c=265;c<267;c++)if(ep_saved(c)!=*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])))if(ca_param(p,candidate,c)!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 unsigned selectors=0;
 for(unsigned voice=0;voice<11;voice++){
  int selector=drum808_sound_selector(voice);if(selector<0||proj.sound.v[T_808][voice][selector]==candidate->sound.v[T_808][voice][selector])continue;
  selectors|=1u<<voice;if(ca_add(p,CA_PARAM,T_808,voice,selector,candidate->sound.v[T_808][voice][selector])!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
  for(unsigned i=0;i<(unsigned)engine_nparams(T_808,voice);i++)if((int)i!=selector)if(ca_add(p,CA_PARAM,T_808,voice,i,candidate->sound.v[T_808][voice][i])!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 }
 for(unsigned c=0;c<265;c++){
  EP_METADATA_LOCAL(m,c);if(m->target==T_808&&m->voice<11&&(selectors&(1u<<m->voice)))continue;
  if(ep_saved(c)!=*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])))if(ca_param(p,candidate,c)!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 }
 for(unsigned lane=0;lane<24;lane++)if(memcmp(&proj.variant.strip[lane],&candidate->variant.strip[lane],sizeof(sound_strip_config_t))){
  if(!engine_strip_restore_prepare(lane,&candidate->variant.strip[lane]))CA_REFUSE(VR_BUSY,CX_ERROR_PUBLICATION,2);
  for(unsigned field=0;field<VP_COUNT;field++)if(ca_add(p,CA_STRIP,lane,0,field,variant_field_get(&candidate->variant.strip[lane],field))!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 }
 if(p->flags&CA_KICK)if(ca_add(p,CA_KICK_PACKET,0,0,0,candidate->kick.cfg[HK_SOURCE]!=4||(candidate->kick.sample_fingerprint!=0))!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 if(p->flags&CA_ARR)if(ca_add(p,CA_ARR_PACKET,0,0,0,0)!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 if(p->flags&CA_TIMING)if(ca_add(p,CA_TIMING_PACKET,0,0,0,0)!=VR_OK)CA_REFUSE(VR_FULL,CX_ERROR_PUBLICATION,1);
 if(engine_queue_space()<p->count)CA_REFUSE(VR_BUSY,CX_ERROR_PUBLICATION,3);return VR_OK;
}
#undef CA_REFUSE
static int ca_prepare(const project_t *candidate,ca_publication *p){return ca_prepare_error(candidate,p,0);}
#else
static int ca_prepare(const project_t *candidate,ca_publication *p){
 memset(p,0,sizeof *p);if(memcmp((const uint8_t *)&proj+UNDO_OFF,(const uint8_t *)candidate+UNDO_OFF,sizeof undo_shadow))p->flags|=CA_MUSIC;
 for(unsigned part=0;part<2;part++){
  if(vo_phase(&proj,part)!=vo_phase(candidate,part)){p->phase|=1u<<part;if(ca_add(p,CA_PHASE,part,0,0,vo_phase(candidate,part))!=VR_OK)return VR_FULL;}
  if(proj.synth.fold[part]!=candidate->synth.fold[part])p->fold|=1u<<part;
  if(memcmp(&proj.synth.arp[part],&candidate->synth.arp[part],sizeof(arp_project)))p->arp|=1u<<part;
  if(memcmp(&proj.synth.modulation[part],&candidate->synth.modulation[part],sizeof(mod_config)))p->modulation|=1u<<part;
 }
 if(memcmp(&proj.kick,&candidate->kick,sizeof proj.kick))p->flags|=CA_KICK;
 if(memcmp(&proj.synth.constraints,&candidate->synth.constraints,sizeof(note_constraint_config)))p->flags|=CA_CONSTRAINTS;
 if(memcmp(&proj.variant.arrangement,&candidate->variant.arrangement,sizeof(arrangement_settings_t)))p->flags|=CA_ARR;
 for(unsigned block=0;block<proj.arr.song.len;block++)if(memcmp(&proj.arr.song.bar[block],&candidate->arr.song.bar[block],sizeof(song_bar_t)))p->flags|=CA_ARR;
 for(unsigned c=0;c<TP_CONTROLS;c++)if(tp_get(&proj,c)!=tp_get(candidate,c))p->flags|=CA_TIMING;
 for(unsigned c=265;c<267;c++)if(ep_saved(c)!=*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])))if(ca_param(p,candidate,c)!=VR_OK)return VR_FULL;
 unsigned selectors=0;
 for(unsigned voice=0;voice<11;voice++){
  int selector=drum808_sound_selector(voice);if(selector<0||proj.sound.v[T_808][voice][selector]==candidate->sound.v[T_808][voice][selector])continue;
  selectors|=1u<<voice;if(ca_add(p,CA_PARAM,T_808,voice,selector,candidate->sound.v[T_808][voice][selector])!=VR_OK)return VR_FULL;
  for(unsigned i=0;i<(unsigned)engine_nparams(T_808,voice);i++)if((int)i!=selector)if(ca_add(p,CA_PARAM,T_808,voice,i,candidate->sound.v[T_808][voice][i])!=VR_OK)return VR_FULL;
 }
 for(unsigned c=0;c<265;c++){
  EP_METADATA_LOCAL(m,c);if(m->target==T_808&&m->voice<11&&(selectors&(1u<<m->voice)))continue;
  if(ep_saved(c)!=*((const uint8_t *)candidate+MX_NODE_OFFSET(&mx_nodes[ep_record(c)])))if(ca_param(p,candidate,c)!=VR_OK)return VR_FULL;
 }
 for(unsigned lane=0;lane<24;lane++)if(memcmp(&proj.variant.strip[lane],&candidate->variant.strip[lane],sizeof(sound_strip_config_t))){
  if(!engine_strip_restore_prepare(lane,&candidate->variant.strip[lane]))return VR_BUSY;
  for(unsigned field=0;field<VP_COUNT;field++)if(ca_add(p,CA_STRIP,lane,0,field,variant_field_get(&candidate->variant.strip[lane],field))!=VR_OK)return VR_FULL;
 }
 if(p->flags&CA_KICK)if(ca_add(p,CA_KICK_PACKET,0,0,0,candidate->kick.cfg[HK_SOURCE]!=4||(candidate->kick.sample_fingerprint!=0))!=VR_OK)return VR_FULL;
 if(p->flags&CA_ARR)if(ca_add(p,CA_ARR_PACKET,0,0,0,0)!=VR_OK)return VR_FULL;
 if(p->flags&CA_TIMING)if(ca_add(p,CA_TIMING_PACKET,0,0,0,0)!=VR_OK)return VR_FULL;
 return engine_queue_space()>=p->count?VR_OK:VR_BUSY;
}
#endif

/* Runs under the final acceptance guard, BEFORE any journal mutation. Only
 * the main thread can produce CQ edits; the consumer can only free capacity.
 * A later Stop stays pending under transport_hold and is ordered after accept. */
static int ca_accept(void *opaque){
#ifdef COMPOSITION_SESSION_ADMISSION_TEST
 COMPOSITION_SESSION_ADMISSION_TEST();
#endif
 ca_commit_context *c=opaque;const cx_witness *w=c->review;cx_engine_stamp fresh;
#ifdef X0X_COMPOSITION_STAGING
 if(c->route&&c->route->current(c->route->ctx,c->route->source,c->route->route)!=1){
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 cx_error_set(c->error,CX_ERROR_ACCEPT,1);
#endif
 return SG_APPLY_STALE;}
#endif
#ifdef X0X_COMPOSITION_APPLY_ERRORS
 if(!engine_composition_stamp(&fresh,w->owners&3u,!!(w->owners&CX_KICK))){cx_error_set(c->error,CX_ERROR_ACCEPT,2);return SG_APPLY_STALE;}
 if(memcmp(&fresh,&w->engine,sizeof fresh)){cx_error_set(c->error,CX_ERROR_ACCEPT,3);return SG_APPLY_STALE;}
 if(engine_queue_space()<c->publication->count){cx_error_set(c->error,CX_ERROR_ACCEPT,4);return VR_BUSY;}return VR_OK;
#else
 if(!engine_composition_stamp(&fresh,w->owners&3u,!!(w->owners&CX_KICK))||memcmp(&fresh,&w->engine,sizeof fresh))return SG_APPLY_STALE;
 return engine_queue_space()>=c->publication->count?VR_OK:VR_BUSY;
#endif
}
static void ca_publish(const project_t *candidate,const tempo_owner *tempo,void *opaque){
 ca_commit_context *c=opaque;engine_composition_publish(candidate,c->publication,tempo);
}
#ifdef X0X_COMPOSITION_APPLY_ERRORS
static int ca_finalize_error(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,const performance_route_guard *route,cx_error_info *error){
 ca_publication *p=&space->publication;int rc=ca_prepare_error(candidate,p,error);if(rc!=VR_OK)return rc;
 ca_commit_context context={p,review,route,error};const tempo_owner *tempo=report->candidate.settings.tempo_changed?&report->candidate.settings.tempo_after:0;
 return composition_history_finish_error(candidate,tempo,0,ca_accept,ca_publish,&context,error);
}
static int ca_finalize(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,void *opaque){return ca_finalize_error(candidate,space,capture,report,review,opaque,0);}
#else
static int ca_finalize(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,void *opaque){
 ca_publication *p=&space->publication;int rc=ca_prepare(candidate,p);if(rc!=VR_OK)return rc;
 ca_commit_context context={p,review
#ifdef X0X_COMPOSITION_STAGING
 ,opaque
#endif
 };const tempo_owner *tempo=report->candidate.settings.tempo_changed?&report->candidate.settings.tempo_after:0;
 return composition_history_finish(candidate,tempo,0,ca_accept,ca_publish,&context);
}
#endif
POLY_COLD int ui_composition_apply(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *accepted){
 if(!expected)return VR_INVALID;return cx_run(recipe,expected,report,accepted,ca_finalize,0);
}

#ifdef X0X_COMPOSITION_STAGING
/* Private synchronous adapter entry. Caller supplies a trusted bounded,
 * non-mutating route callback; this does not supply session/boot authority.
 * Mutating commits recheck inside final admission before journal mutation.
 * A no-op has no publication and therefore no final acceptance callback. */
POLY_COLD int ui_composition_apply_routed(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *accepted,const performance_route_guard *guard){
 if(!expected||!guard||!guard->current||guard->source>=3)return VR_INVALID;
 performance_route_guard route=*guard;
 if(route.current(route.ctx,route.source,route.route)!=1)return SG_APPLY_STALE;
 return cx_run(recipe,expected,report,accepted,ca_finalize,&route);
}
#endif

#ifdef X0X_COMPOSITION_APPLY_ERRORS
typedef struct {const performance_route_guard *route;cx_error_info *error;} ca_read_context;
static int ca_read_finalize(const project_t *candidate,cx_workspace *space,const cx_capture *capture,const cs_report *report,const cx_witness *review,void *opaque){ca_read_context *c=opaque;return ca_finalize_error(candidate,space,capture,report,review,c->route,c->error);}
static POLY_COLD int ca_readback(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *accepted,const performance_route_guard *guard,cx_error_info *error){
 if(!recipe||!expected||!report||!accepted||!error||!review_client_output_disjoint(error,sizeof *error)||!review_client_output_disjoint(report,sizeof *report)||!review_client_output_disjoint(accepted,sizeof *accepted)||ud_overlap(recipe,sizeof *recipe,cv_px,sizeof cv_px)||ud_overlap(expected,sizeof *expected,cv_px,sizeof cv_px)||!cx_output(recipe,report,sizeof *report)||!cx_output(recipe,accepted,sizeof *accepted)||!cx_output(recipe,error,sizeof *error)||ud_overlap(report,sizeof *report,accepted,sizeof *accepted)||ud_overlap(report,sizeof *report,expected,sizeof *expected)||ud_overlap(accepted,sizeof *accepted,expected,sizeof *expected)||ud_overlap(error,sizeof *error,expected,sizeof *expected)||ud_overlap(error,sizeof *error,report,sizeof *report)||ud_overlap(error,sizeof *error,accepted,sizeof *accepted)||(guard&&(ud_overlap(error,sizeof *error,guard,sizeof *guard)||ud_overlap(report,sizeof *report,guard,sizeof *guard)||ud_overlap(accepted,sizeof *accepted,guard,sizeof *guard))))return VR_INVALID;
 performance_route_guard route;if(guard){if(!guard->current||guard->source>=3)return VR_INVALID;route=*guard;if(route.current(route.ctx,route.source,route.route)!=1)return SG_APPLY_STALE;}
 cx_error_info failure={CX_ERROR_VERSION,VR_OK,0,0};ca_read_context context={guard?&route:0,&failure};int rc=cx_run_error(recipe,expected,report,accepted,ca_read_finalize,&context,0,&failure);
 failure.status=rc;if(rc!=VR_OK&&!failure.stage){failure.stage=CX_ERROR_ARGUMENT;failure.detail=1;}*error=failure;return rc;
}
POLY_COLD int ui_composition_apply_readback(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *accepted,cx_error_info *error){return ca_readback(recipe,expected,report,accepted,0,error);}
POLY_COLD int ui_composition_apply_routed_readback(const cs_recipe *recipe,const cx_witness *expected,cs_report *report,cx_witness *accepted,const performance_route_guard *guard,cx_error_info *error){if(!guard)return VR_INVALID;return ca_readback(recipe,expected,report,accepted,guard,error);}
#endif
