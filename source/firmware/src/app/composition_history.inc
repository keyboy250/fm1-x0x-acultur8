#ifndef X0X_TEMPO_PROFILES
#error Composition history requires the complete tempo owner
#endif
/* Irrevocable finalisation primitive, not a musical roll API. The orchestrator
 * must already validate the full candidate, scopes/locks, actual owner admission,
 * queue capacity and a nonfailing bounded publisher installing this image.
 * The publisher performs only admitted writes: no I/O, allocation, validation
 * or journal scans. Its nested owner guards preserve this outer boundary.
 * All refusals here precede both the publisher and journal mutation. */
typedef void (*composition_history_publish)(const project_t *,const tempo_owner *);
typedef int (*composition_history_accept)(void *);
typedef void (*composition_history_publish_context)(const project_t *,const tempo_owner *,void *);
#ifdef X0X_COMPOSITION_APPLY_ERRORS
#include "composition_capture.h"
#define CH_REFUSE(rc,cause) do {if(error){error->stage=CX_ERROR_HISTORY;error->detail=(cause);}return (rc);} while(0)
static POLY_COLD int composition_history_finish_error(const project_t *candidate,const tempo_owner *tempo_after,composition_history_publish publish,composition_history_accept accept,composition_history_publish_context contextual,void *context,cx_error_info *error){
 if(!candidate||(!publish&&!contextual)||ud_overlap(candidate,sizeof *candidate,&proj,sizeof proj))CH_REFUSE(VR_INVALID,1);
 if(project_write_protected())CH_REFUSE(VR_PROTECTED,2);
 if(!undo_ready)CH_REFUSE(VR_BUSY,3);
 if(!seq.transport_hold)CH_REFUSE(VR_BUSY,4);
 if(!seq.transport_stage)CH_REFUSE(VR_BUSY,5);
 if(seq.playing)CH_REFUSE(VR_BUSY,6);
 if(seq.req_start)CH_REFUSE(VR_BUSY,7);
 if(seq.req_stop)CH_REFUSE(VR_BUSY,8);
 if(seq.req_cont)CH_REFUSE(VR_BUSY,9);
 if(memcmp(&candidate->set,&proj.set,sizeof proj.set))CH_REFUSE(VR_INVALID,10);
 if(memcmp(&candidate->synth.locks,&proj.synth.locks,sizeof proj.synth.locks))CH_REFUSE(VR_INVALID,11);
 if(candidate->synth.constraints.locks!=proj.synth.constraints.locks)CH_REFUSE(VR_INVALID,12);
 if(memcmp((const uint8_t *)candidate+UNDO_OFF+sizeof undo_shadow,(const uint8_t *)&proj+UNDO_OFF+sizeof undo_shadow,sizeof proj-UNDO_OFF-sizeof undo_shadow))CH_REFUSE(VR_INVALID,13);
 tempo_owner before={seq.bpm,proj.set.bpm_x10,0};if(tempo_after&&!tempo_owner_valid(&before))CH_REFUSE(VR_INVALID,14);if(tempo_after&&!tempo_owner_valid(tempo_after))CH_REFUSE(VR_INVALID,15);
 int tempo=tempo_after&&memcmp(&before,tempo_after,sizeof before)!=0;
 uint32_t music=ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow);if(music==8)music=0;
 uint32_t need=music?music+(tempo?8u:0u):tempo?UD_TEMPO_BYTES:0u;
 if(!need)return VR_OK;
 if(need>UNDO_POOL)CH_REFUSE(VR_FULL,16);if(UI_PENDING_BYTES(&undo)>UNDO_POOL)CH_REFUSE(VR_FULL,17);
 /* Acceptance precedes every journal write. After it, a later Stop remains
  * ordered after this transaction and cannot revoke its admitted publication. */
 if(accept){uint32_t gate=plat_control_enter();int rc=accept(context);plat_control_leave(gate);if(rc!=VR_OK)return rc;}
 undo_commit(&undo);tempo_history_make_room(need);
 uint32_t saved=plat_control_enter();if(contextual)contextual(candidate,tempo?tempo_after:0,context);else publish(candidate,tempo?tempo_after:0);plat_control_leave(saved);
 int made=undo_commit(&undo);
 if(made>0){
  uint8_t *e=undo.pool+undo.at[undo.cur-1];ud_put16(e+6,4096u|(tempo?UD_TEMPO_FLAG:0u));
  if(tempo){uint8_t *tail=undo.pool+undo.used;tempo_history_pack(tail,&before);ud_put16(tail+6,UD_TEMPO_MAGIC);undo.used+=8;undo.at[undo.n]=undo.used;}
 }else if(tempo)tempo_history_append(&before);
 UI_GENERATED_ACTIVITY();return VR_OK;
}
#undef CH_REFUSE
static POLY_COLD int composition_history_finish(const project_t *candidate,const tempo_owner *tempo_after,composition_history_publish publish,composition_history_accept accept,composition_history_publish_context contextual,void *context){return composition_history_finish_error(candidate,tempo_after,publish,accept,contextual,context,0);}
#else
static POLY_COLD int composition_history_finish(const project_t *candidate,const tempo_owner *tempo_after,composition_history_publish publish,composition_history_accept accept,composition_history_publish_context contextual,void *context){
 if(!candidate||(!publish&&!contextual)||ud_overlap(candidate,sizeof *candidate,&proj,sizeof proj))return VR_INVALID;
 if(project_write_protected())return VR_PROTECTED;
 if(!undo_ready||!seq.transport_hold||!seq.transport_stage||seq.playing||seq.req_start||seq.req_stop||seq.req_cont)return VR_BUSY;
 if(memcmp(&candidate->set,&proj.set,sizeof proj.set)||memcmp(&candidate->synth.locks,&proj.synth.locks,sizeof proj.synth.locks)||candidate->synth.constraints.locks!=proj.synth.constraints.locks)return VR_INVALID;
 if(memcmp((const uint8_t *)candidate+UNDO_OFF+sizeof undo_shadow,(const uint8_t *)&proj+UNDO_OFF+sizeof undo_shadow,sizeof proj-UNDO_OFF-sizeof undo_shadow))return VR_INVALID;
 tempo_owner before={seq.bpm,proj.set.bpm_x10,0};if(tempo_after&&(!tempo_owner_valid(&before)||!tempo_owner_valid(tempo_after)))return VR_INVALID;
 int tempo=tempo_after&&memcmp(&before,tempo_after,sizeof before)!=0;
 uint32_t music=ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow);if(music==8)music=0;
 uint32_t need=music?music+(tempo?8u:0u):tempo?UD_TEMPO_BYTES:0u;
 if(!need)return VR_OK;
 if(need>UNDO_POOL||UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
 /* Acceptance precedes every journal write. After it, a later Stop remains
  * ordered after this transaction and cannot revoke its admitted publication. */
 if(accept){uint32_t gate=plat_control_enter();int rc=accept(context);plat_control_leave(gate);if(rc!=VR_OK)return rc;}
 undo_commit(&undo);tempo_history_make_room(need);
 uint32_t saved=plat_control_enter();if(contextual)contextual(candidate,tempo?tempo_after:0,context);else publish(candidate,tempo?tempo_after:0);plat_control_leave(saved);
 int made=undo_commit(&undo);
 if(made>0){
  uint8_t *e=undo.pool+undo.at[undo.cur-1];ud_put16(e+6,4096u|(tempo?UD_TEMPO_FLAG:0u));
  if(tempo){uint8_t *tail=undo.pool+undo.used;tempo_history_pack(tail,&before);ud_put16(tail+6,UD_TEMPO_MAGIC);undo.used+=8;undo.at[undo.n]=undo.used;}
 }else if(tempo)tempo_history_append(&before);
 UI_GENERATED_ACTIVITY();return VR_OK;
}
#endif

POLY_COLD int ui_composition_history_commit(const project_t *candidate,const tempo_owner *tempo_after,composition_history_publish publish){return composition_history_finish(candidate,tempo_after,publish,0,0,0);}
