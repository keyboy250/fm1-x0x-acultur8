/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-only compact whole-group consumer. No lane-by-lane project commits. */
static POLY_COLD int euclidean_group_valid(const ac8_euclidean_group_request *q){
 if(!q||q->version!=1||q->pattern>=NPAT||(q->block>=NSONG&&q->block!=255)||!q->count||q->count>25)return 0;
 for(unsigned i=0;i<25;i++){
  const ac8_euclidean_group_lane *r=q->lane+i;
  if(i<q->count){if(r->lane>=25||(i&&r->lane<=q->lane[i-1].lane)||!r->steps||r->steps>64||r->hits>r->steps||r->rotation>=r->steps)return 0;}
  else if(r->lane||r->steps||r->hits||r->rotation)return 0;
 }
 return 1;
}
static POLY_COLD int euclidean_group_run(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,ac8_euclidean_group_state *state,ac8_euclidean_group_witness *witness,int apply,const performance_route_guard *route)
{
 if(!state||!euclidean_group_valid(q))return VR_INVALID;
 int admitted=euclidean_admit();if(admitted!=VR_OK)return admitted;
 project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));if(!candidate)return VR_BUSY;
 int rc=VR_OK;ac8_euclidean_group_witness current={project_fingerprint(),variant_current_revision(),seq.transport_epoch,engine_queue_written(),*q};
 if(engine_queue_read()!=current.queue||engine_synth_busy(0)||engine_synth_busy(1)){rc=VR_BUSY;goto finish;}
 if(expected&&memcmp(expected,&current,sizeof current)){rc=AC8_EUCLIDEAN_STALE;goto finish;}
 if(route){uint32_t irq=plat_control_enter();int valid=route->current?route->current(route->ctx,route->source,route->route):0;plat_control_leave(irq);if(valid!=1){rc=AC8_EUCLIDEAN_ROUTE;goto finish;}}
 *candidate=proj;ac8_euclidean_group_state reply={0};reply.version=1;reply.count=q->count;
 for(unsigned i=0;i<q->count;i++){
  const ac8_euclidean_group_lane *r=q->lane+i;ac8_euclidean_request recipe={1,q->pattern,q->block,r->lane,r->steps,r->hits,r->rotation,0};uint32_t mask[2];int length,inherited;
  rc=euclidean_plan(&recipe,mask,&length,&inherited);if(rc!=VR_OK)goto finish;
  rc=euclidean_stage(candidate,&recipe,mask,length,inherited,reply.lane+i);if(rc!=VR_OK)goto finish;
  reply.changed+=reply.lane[i].result.changed;
 }
 if(apply&&reply.changed){if(UI_GENERATED_FULL(candidate)){rc=VR_FULL;goto finish;}UI_GENERATED_COMMIT(candidate);engine_motion_reset();UI_GENERATED_TOUCH();}
 *state=reply;if(witness)*witness=current;
finish:ui_project_stage_finish(0);return rc;
}
POLY_COLD int ui_euclidean_group_preview(const ac8_euclidean_group_request *q,ac8_euclidean_group_state *s,ac8_euclidean_group_witness *w){if(!w)return VR_INVALID;return euclidean_group_run(q,0,s,w,0,0);}
POLY_COLD int ui_euclidean_group_apply(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *w,ac8_euclidean_group_state *s){if(!w)return VR_INVALID;return euclidean_group_run(q,w,s,0,1,0);}
POLY_COLD int ui_euclidean_group_routed(const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *w,ac8_euclidean_group_state *s,const performance_route_guard *r){if(!w||!r||!r->current)return VR_INVALID;return euclidean_group_run(q,w,s,0,1,r);}
