/* Private WASM-only input. Each group contains field, count and up to
 * sixteen edits. Groups are rhythm, drums, filters, sends and progression. */
typedef struct { uint32_t field,count,edit[16]; } composition_group;
static composition_group composition_input[5];
/* Browser-only workspace. Preview never reserves or changes transport. */
static project_t composition_review_candidate;
#include "composition-live.inc"
__attribute__((used,visibility("default"))) uint32_t *web_composition_input(void){
    return &composition_input[0].field;
}

static void composition_sound_commit(const composition_group *group,
                                     const uint32_t *snapshot,unsigned stride){
    for(unsigned i=0;i<group->count;i++){
        uint32_t entry=group->edit[i];
        const uint32_t *row=snapshot+5+(entry>>14)*stride;
        engine_set(row[0],row[1],row[2+group->field],entry&127u);
    }
}

/* Per bass: previous and proposed seed, locked and skipped counts, conflict
 * bits for each half, then the previous and proposed pitch at every step. */
enum { CN_WORDS=6+64 };
static uint32_t note_review[NBASS][CN_WORDS],note_expected[NBASS][CN_WORDS];
__attribute__((used,visibility("default"))) uint32_t *web_composition_note_review(void){return note_review[0];}
__attribute__((used,visibility("default"))) uint32_t *web_composition_note_expected(void){return note_expected[0];}
static int composition_notes_stage(project_t *candidate,unsigned pattern,unsigned block,unsigned bass,
    unsigned protected_lane,uint32_t seed,unsigned amount,unsigned mode,unsigned *changed){
    bpart_t *source=&candidate->pat[pattern].bass[bass], proposed=*source;
    uint32_t *row=note_review[bass];
    sg_report report={0};
    if(!protected_lane){
        if(source->gen.mutate_bars)return VR_UNSUPPORTED;
        sc_recipe recipe;sc_defaults(&recipe);
        recipe.block=block;recipe.seed=seed;recipe.amount=amount;recipe.mode=mode;recipe.key_scale_lock=0;
        sg_request request;
        int rc=sc_request_from(candidate,&candidate->synth.locks,&hierarchy_live,wider_lock_ready,HIERARCHY_VALID(),pattern,bass,&recipe,&request);
        if(rc!=VR_OK)return rc;
        rc=sg_preview(source,&request,&proposed,&report);
        row[4]=report.conflicts[0];row[5]=report.conflicts[1];
        if(rc!=SG_OK)return sg_native_result(rc);
    }else{
        unsigned len=(candidate->variant.arrangement.flags&POLY_FLAG)?
            poly_length(candidate->pat,(uint8_t *)&candidate->sound,pattern,22+bass):source->len;
        if(len<1||len>64)return VR_INVALID;
        for(unsigned i=0;i<len;i++)if(bstep_gate(&source->step[i])==G_NOTE)report.locked++;else report.skipped++;
    }
    row[0]=source->gen.seed;row[1]=proposed.gen.seed;row[2]=report.locked;row[3]=report.skipped;
    for(unsigned i=0;i<64;i++)row[6+i]=source->step[i].note|((uint32_t)proposed.step[i].note<<8);
    *source=proposed;
    if(report.changed)*changed|=1u<<bass;
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_composition_run(
    unsigned fingerprint,unsigned revision,unsigned epoch,unsigned lockrev,
    unsigned pattern,unsigned block,unsigned include_inactive,unsigned parts,unsigned protected_parts,
    uint32_t seed,unsigned amount,unsigned mode,unsigned preview){
    composition_group *rh=composition_input,*dr=rh+1,*filter=rh+2,*send=rh+3,*pg=rh+4;
    if(pattern>=NPAT||(block!=255 && block>=NSONG)||include_inactive>1||
       rh->field>4||dr->field>1||filter->field>1||send->field>1||pg->field>1||
       parts>3||(protected_parts&~parts)||amount>16||mode>=GEN_MODES||
       (preview>1 && preview!=24 && preview!=96))return VR_INVALID;
    memset(note_review,0,sizeof note_review);
    unsigned total=0;
    for(unsigned i=0;i<5;i++){
        if(composition_input[i].count>16)return VR_INVALID;
        total+=composition_input[i].count;
    }
    if(pg->count>1 || (pg->count && (pg->edit[0]>>12)!=block))return VR_INVALID;
#ifdef X0X_MEASURE_NO_BREAK_DSP
    /* Main firmware preserves saved sampler data without editing that lane. */
    if(rh->field!=1)for(unsigned i=0;i<rh->count;i++)if((rh->edit[i]>>7)>=24)return VR_UNSUPPORTED;
    for(unsigned i=0;i<filter->count;i++)if((filter->edit[i]>>16)>=24)return VR_UNSUPPORTED;
    for(unsigned i=0;i<send->count;i++)if((send->edit[i]>>14)>=24)return VR_UNSUPPORTED;
#endif
    const unsigned running_review=preview!=0 && seq.playing;
    if((web_slice_control_state() & (running_review?~1u:~0u))||project_write_protected()||ui_saves_held()||
       (!running_review && (engine_synth_busy(0)||engine_synth_busy(1))))return VR_BUSY;
    if(running_review){
        unsigned mask=0;
        for(unsigned domain=0;domain<5;domain++)if(composition_input[domain].count)mask|=1u<<domain;
        if(mask){
            const uint32_t *pointers=web_composition_snapshot_batch(mask,pattern,block);
            if(!pointers)return VR_BUSY;
            for(unsigned domain=0;domain<5;domain++)
                if((mask&(1u<<domain)) && !pointers[domain])return VR_BUSY;
        }
    }else{
    if((rh->count && !web_rhythm_snapshot(pattern,block))||
       (dr->count && !web_drum_preview_snapshot())||
       (filter->count && !web_strip_preview_snapshot())||
       (send->count && !web_send_snapshot())||
       (pg->count && !web_progression_snapshot()))return VR_BUSY;
    }
    project_t *candidate=running_review?&composition_review_candidate:(project_t *)ui_project_stage(sizeof(project_t));
    if(!candidate)return VR_BUSY;
    int result=SG_APPLY_STALE,start_prepared=0;
    if(project_fingerprint()!=fingerprint||variant_current_revision()!=revision||
       seq.transport_epoch!=epoch||scoped_lock_revision!=lockrev)goto finish;
    if(!total&&!parts){result=VR_OK;goto finish;}
    const unsigned refresh=pg->count || (rh->count && rh->field>=3);
    const unsigned required=dr->count+filter->count*VP_COUNT+send->count+refresh;
    if(engine_queue_space()<required){result=VR_BUSY;goto finish;}
    *candidate=proj;
    if(rh->count && (result=rhythm_stage(candidate,pattern,block,rh->field,0x1ffffffu,rh->edit,rh->count))!=VR_OK)goto finish;
    if(dr->count && (result=sound_stage(candidate,drum_preview_words,2+dr->field,1,dr->edit,dr->count))!=VR_OK)goto finish;
    if(filter->count && (result=strip_stage(candidate,filter->field,include_inactive,filter->edit,filter->count,!running_review))!=VR_OK)goto finish;
    if(send->count && (result=sound_stage(candidate,send_words,send->field,include_inactive,send->edit,send->count))!=VR_OK)goto finish;
    if(pg->count && (result=progression_stage(candidate,pg->field,pg->edit,pg->count))!=VR_OK)goto finish;
    unsigned changed_parts=0;
    for(unsigned bass=0;bass<NBASS;bass++)if(parts&(1u<<bass)){
        result=composition_notes_stage(candidate,pattern,block,bass,protected_parts&(1u<<bass),
                                      seed,amount,mode,&changed_parts);
        if(result!=VR_OK)goto finish;
    }
    if(preview!=1 && parts && memcmp(note_review,note_expected,sizeof note_review)){result=SG_APPLY_STALE;goto finish;}
    if(!total&&!changed_parts){result=VR_OK;goto finish;}
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL||
       ca_undo_bytes((uint8_t *)candidate+UNDO_OFF,(uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL){
        result=VR_FULL;goto finish;
    }
    /* No other producer or render runs during this worklet message. All
     * admission checks precede publication, including every queued word. */
    if(preview){
        result=preview==1?VR_OK:prepare_live(candidate,preview,refresh,changed_parts);
        start_prepared=preview>1 && result==VR_OK && !running_review;
        goto finish;
    }
    undo_commit(&undo);
    proj=*candidate;
    composition_sound_commit(dr,drum_preview_words,8);
    for(unsigned i=0;i<filter->count;i++){
        unsigned lane=filter->edit[i]>>16;
        engine_strip_restore_commit(lane,&candidate->variant.strip[lane]);
    }
    composition_sound_commit(send,send_words,6);
    if(refresh)engine_arrangement_refresh(&proj.variant.arrangement);
    if(undo_commit(&undo)>0 && changed_parts)ud_put16(undo.pool+undo.at[undo.cur-1]+6,4096u);
    if(changed_parts){
        engine_motion_reset();
        for(unsigned bass=0;bass<NBASS;bass++)if(changed_parts&(1u<<bass))ui.gen_stale[bass]=0;
    }
    UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();result=VR_OK;
finish:
    if(!running_review)ui_project_stage_finish(0);
    if(start_prepared){
        seq_start(&seq);
        if(!seq.req_start){live_cancel(BS_BUSY);result=VR_BUSY;}
    }
    return result;
}
__attribute__((used,visibility("default"))) int web_composition_apply(unsigned fingerprint,unsigned revision,
    unsigned epoch,unsigned lockrev,unsigned pattern,unsigned block,unsigned include_inactive){
    return web_composition_run(fingerprint,revision,epoch,lockrev,pattern,block,include_inactive,0,0,0,0,0,0);
}
