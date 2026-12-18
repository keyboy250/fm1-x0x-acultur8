/* SPDX-License-Identifier: GPL-3.0-only */
/* Synchronous native UI/project consumer. A future remote wrapper must bind
 * its own optimistic witness before calling. No persistent recipe or CC IDs. */
#include "euclidean_project.h"
#include "../seq/euclidean.h"
static POLY_COLD unsigned euclidean_length(unsigned pattern,unsigned lane){
 const pattern_t *source=&proj.pat[pattern];return (proj.variant.arrangement.flags&POLY_FLAG)?poly_length(proj.pat,(const uint8_t *)&proj.sound,pattern,lane):lane<22?source->drum[lane/11].len:lane<24?source->bass[lane-22].len:16;
}
static POLY_COLD int euclidean_plan(const ac8_euclidean_request *q,uint32_t mask[2],int *out_length,int *out_inherited)
{
    unsigned pattern=q->pattern,block=q->block,lane=q->lane,hits=q->hits,rotation=q->rotation;
    int length=(int)euclidean_length(pattern,lane);
    if((q->steps&&q->steps!=(unsigned)length)||!ac8_euclidean_mask(mask,(unsigned)length,hits,rotation))return VR_INVALID;
    int inherited=lane<24?mh_alias_path(&hierarchy_live,MH_GATE,block,pattern,lane):
        mh_get(&hierarchy_live,MH_COMPOSITION,0,0,0)||(block<NSONG&&mh_get(&hierarchy_live,MH_BLOCK,block,0,0))||mh_get(&hierarchy_live,MH_PATTERN,pattern,0,0);
    if(inherited<0)return VR_INVALID;
    if(lane>=22&&lane<24){sg_lock path[SG_LEVELS];if(!sl_runtime_path(&proj.synth.locks,block,pattern,lane-22,path))return VR_INVALID;for(unsigned i=0;i<SG_LEVELS;i++)if(path[i].fields&SG_SCOPE)inherited=1;}
    *out_length=length;*out_inherited=inherited;return VR_OK;
}
static POLY_COLD int euclidean_stage(project_t *candidate,const ac8_euclidean_request *q,const uint32_t mask[2],int length,int inherited,ac8_euclidean_state *state)
{
    unsigned pattern=q->pattern,block=q->block,lane=q->lane,independent=!!(proj.variant.arrangement.flags&POLY_FLAG);
    ac8_euclidean_result report={0,0,0,0,0,1};
    pattern_t *p=&candidate->pat[pattern];report.length=(uint8_t)length;
    ac8_euclidean_state reply={0};reply.version=AC8_EUCLIDEAN_ABI;reply.requested[0]=mask[0];reply.requested[1]=mask[1];
    for(unsigned step=0;step<(unsigned)length;step++){
        unsigned before=lane<22?sm_get(p->drum[lane/11].hit[lane%11],step):lane<24?bstep_gate(&p->bass[lane-22].step[step]):independent?poly_break_gate(candidate->pat,(const uint8_t *)&candidate->sound,pattern,step):(p->brk.steps>>step)&1u;
        unsigned wanted=(mask[step>>5]>>(step&31))&1u,after=before;
        if(before!=wanted){
            int locked=inherited?1:lane<24?ui_wider_step_alias_locked(ML_GATE,pattern,lane,step):0;
            if(locked<0)return VR_INVALID;
            if(locked)report.protected_cells++;
            else if(lane>=22&&lane<24&&before==G_TIE)report.ties++;
            else{
                if(lane<22){if(wanted)sm_set(p->drum[lane/11].hit[lane%11],step);else p->drum[lane/11].hit[lane%11][step>>5]&=~(1u<<(step&31));}
                else if(lane<24)p->bass[lane-22].step[step].flags=(p->bass[lane-22].step[step].flags&~BS_GATE_MASK)|wanted;
                else if(independent){int slice=poly_break_slice(candidate->pat,(const uint8_t *)&candidate->sound,pattern,step);poly_break_set(candidate->pat,(uint8_t *)&candidate->sound,pattern,step,wanted,slice);}
                else{if(wanted)p->brk.steps|=1u<<step;else p->brk.steps&=~(1u<<step);}
                report.changed++;after=wanted;
            }
        }
        if(after==G_NOTE)report.hits++;if(after!=wanted)report.exact=0;
        if(after==G_NOTE)reply.effective[step>>5]|=1u<<(step&31);
    }
    reply.result=report;*state=reply;return VR_OK;
}
static POLY_COLD int euclidean_admit(void){
    if(project_write_protected())return VR_PROTECTED;
    if(!undo_ready||!wider_lock_ready||!HIERARCHY_VALID()||external_edit||ui.rec||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||ui_saves_held()||
       UI_GENERATED_TRANSPORT_BUSY()||engine_synth_busy(0)||engine_synth_busy(1))return VR_BUSY;
    return VR_OK;
}
static POLY_COLD int euclidean_run(const ac8_euclidean_request *q,const ac8_euclidean_witness *expected,ac8_euclidean_state *state,ac8_euclidean_witness *witness,int apply,const performance_route_guard *route)
{
    if(!q||!state)return VR_INVALID;
    unsigned pattern=q->pattern,block=q->block,lane=q->lane,hits=q->hits,rotation=q->rotation;
    uint32_t mask[2];
    if(q->version!=AC8_EUCLIDEAN_ABI||q->reserved||pattern>=NPAT||lane>=25||(block>=NSONG&&block!=255))return VR_INVALID;
    int admitted=euclidean_admit();if(admitted!=VR_OK)return admitted;
    int length,inherited;int planned=euclidean_plan(q,mask,&length,&inherited);if(planned!=VR_OK)return planned;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));if(!candidate)return VR_BUSY;
    int rc=VR_OK;if(engine_queue_read()!=engine_queue_written()||engine_synth_busy(0)||engine_synth_busy(1)){ui_project_stage_finish(0);return VR_BUSY;}
    ac8_euclidean_witness current={project_fingerprint(),variant_current_revision(),seq.transport_epoch,engine_queue_written(),pattern|(lane<<5)|(hits<<10)|(rotation<<17)|(block<<23)};
    if(expected&&memcmp(expected,&current,sizeof current)){rc=AC8_EUCLIDEAN_STALE;goto finish;}
    if(route){uint32_t irq=plat_control_enter();int valid=route->current?route->current(route->ctx,route->source,route->route):0;plat_control_leave(irq);if(valid!=1){rc=AC8_EUCLIDEAN_ROUTE;goto finish;}}
    *candidate=proj;ac8_euclidean_state reply;
    rc=euclidean_stage(candidate,q,mask,length,inherited,&reply);if(rc!=VR_OK)goto finish;
    if(apply&&reply.result.changed){
        if(UI_GENERATED_FULL(candidate)){rc=VR_FULL;goto finish;}
        UI_GENERATED_COMMIT(candidate);
        engine_motion_reset();UI_GENERATED_TOUCH();
    }
    *state=reply;if(witness)*witness=current;
finish:ui_project_stage_finish(0);return rc;
}

/* Existing synchronous UI entry retains its original admission and result ABI. */
POLY_COLD int ui_euclidean_apply(unsigned pattern,unsigned block,unsigned lane,unsigned hits,unsigned rotation,ac8_euclidean_result *result)
{
    if(!result||pattern>=NPAT||lane>=25||(block>=NSONG&&block!=255)||hits>64||rotation>63)return VR_INVALID;
    ac8_euclidean_request q={AC8_EUCLIDEAN_ABI,pattern,block,lane,0,hits,rotation,0};ac8_euclidean_state state;
    int rc=euclidean_run(&q,0,&state,0,1,0);if(rc==VR_OK)*result=state.result;return rc;
}
POLY_COLD int ui_euclidean_preview(const ac8_euclidean_request *q,ac8_euclidean_state *state,ac8_euclidean_witness *witness)
{
    if(!q||!witness||!q->steps||q->steps>64)return VR_INVALID;
    return euclidean_run(q,0,state,witness,0,0);
}
POLY_COLD int ui_euclidean_apply_guarded(const ac8_euclidean_request *q,const ac8_euclidean_witness *expected,ac8_euclidean_state *state)
{
    if(!q||!expected||!q->steps||q->steps>64)return VR_INVALID;
    return euclidean_run(q,expected,state,0,1,0);
}

POLY_COLD int ui_euclidean_apply_routed(const ac8_euclidean_request *q,const ac8_euclidean_witness *expected,ac8_euclidean_state *state,const performance_route_guard *route)
{
 if(!q||!expected||!route||!route->current||!q->steps||q->steps>64)return VR_INVALID;
 return euclidean_run(q,expected,state,0,1,route);
}

#ifdef X0X_EUCLIDEAN_LIVE_UI
static POLY_COLD void euclidean_ui_recipe(unsigned packed,ac8_euclidean_group_request *q){
 unsigned code=(packed>>5)&31u,first=code<25?code:code==26?11:code==27?22:0;
 unsigned last=code<25?code+1:code==25?11:code==26?22:code==29?25:24;
 memset(q,0,sizeof *q);q->version=1;q->pattern=packed&31u;q->block=(packed>>23)&255u;q->count=last-first;
 for(unsigned i=0;i<q->count;i++)q->lane[i]=(ac8_euclidean_group_lane){first+i,euclidean_length(q->pattern,first+i),(packed>>10)&127u,(packed>>17)&63u};
}
#endif
static POLY_COLD int euclidean_ui_group(unsigned packed,int confirm,ac8_euclidean_group_state *state){
 unsigned code=(packed>>5)&31u;if(code<25||code>29)return VR_INVALID;
#ifdef X0X_EUCLIDEAN_LIVE_UI
 ac8_euclidean_group_request q;euclidean_ui_recipe(packed,&q);
#else
 unsigned first=code==26?11:code==27?22:0,last=code==25?11:code==26?22:code==29?25:24;
 ac8_euclidean_group_request q={0};q.version=1;q.pattern=packed&31u;q.block=(packed>>23)&255u;q.count=last-first;
 for(unsigned i=0;i<q.count;i++)q.lane[i]=(ac8_euclidean_group_lane){first+i,euclidean_length(q.pattern,first+i),(packed>>10)&127u,(packed>>17)&63u};
#endif
 ac8_euclidean_group_witness witness;
 if(!confirm){int rc=ui_euclidean_group_preview(&q,state,&witness);if(!rc){edit_fingerprint=witness.project;edit_epoch=witness.epoch;euclidean_revision=witness.revision;euclidean_queue=witness.queue;}return rc;}
 witness.project=edit_fingerprint;witness.epoch=edit_epoch;witness.revision=euclidean_revision;witness.queue=euclidean_queue;witness.recipe=q;return ui_euclidean_group_apply(&q,&witness,state);
}
static POLY_COLD void euclidean_ui_error(int rc){say(rc==AC8_EUCLIDEAN_STALE?"CHANGED: CONFIRM AGAIN":rc==VR_INVALID?"CHECK HITS / ROTATION":rc==VR_FULL?"NO UNDO ROOM: UNCHANGED":rc==VR_PROTECTED?"PROJECT PROTECTED":"STOP / WAIT TO GENERATE",0);}
static POLY_COLD void euclidean_native_action(int confirm,int arg)
{
 char first[28];unsigned packed=(unsigned)arg,code=(packed>>5)&31u;ac8_euclidean_group_state state;
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
 if(confirm&&(code==24||code>28)){euclidean_ui_error(VR_INVALID);return;}
#endif
 if(!confirm){
  if(ui.euclidean[2]>EUCLIDEAN_SCOPE_MAX){euclidean_ui_error(VR_INVALID);return;}
  if((!ui.euclidean[2]&&is_drum()&&ui.sel[ui.part]>=11)||(!is_drum()&&!is_303())){say("PICK A SOUND PART",0);return;}
  code=ui.euclidean[2]?24u+ui.euclidean[2]:is_drum()?ui.part*11u+ui.sel[ui.part]:22u+(unsigned)bidx();
  packed=(unsigned)seq.ppat[ui.part]|(code<<5)|((unsigned)ui.euclidean[0]<<10)|((unsigned)ui.euclidean[1]<<17)|((unsigned)ui.song_sel<<23);
  edit_fingerprint=project_fingerprint();edit_epoch=seq.transport_epoch;
  char *end=put_i(put_s(first,"P"),packed%32u+1);
  if(code<25)put_s(put_i(put_s(end," LANE "),code+1)," REPLACE?");
  else{int rc=euclidean_ui_group(packed,0,&state);if(rc){euclidean_ui_error(rc);return;}put_s(put_i(put_s(put_s(put_s(end," "),euclidean_scopes[code-24])," C"),state.changed)," ?");}
  ask(ACT_EUCLIDEAN,(int)packed,first,"EUCLIDEAN GATES ONLY");return;
 }
 if(edit_fingerprint!=project_fingerprint()||edit_epoch!=seq.transport_epoch){say("CHANGED: CONFIRM AGAIN",0);return;}
 if(code<25){ac8_euclidean_result r;int rc=ui_euclidean_apply(packed&31u,(packed>>23)&255u,code,(packed>>10)&127u,(packed>>17)&63u,&r);if(rc){euclidean_ui_error(rc);return;}char *end=put_i(put_s(put_i(put_s(first,r.exact?"H":"PARTIAL H"),r.hits)," C"),r.changed);put_i(put_s(put_i(put_s(end," L"),r.protected_cells)," T"),r.ties);}
 else{int rc=euclidean_ui_group(packed,1,&state);if(rc){euclidean_ui_error(rc);return;}unsigned locks=0,ties=0,exact=1;for(unsigned i=0;i<state.count;i++){locks+=state.lane[i].result.protected_cells;ties+=state.lane[i].result.ties;exact&=state.lane[i].result.exact;}put_i(put_s(put_i(put_s(put_i(put_s(first,exact?"GROUP C":"PARTIAL C"),state.changed)," L"),locks)," T"),ties);}
 say(first,0);
}
