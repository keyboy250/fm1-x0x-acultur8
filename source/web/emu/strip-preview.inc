/* Private browser ECS snapshot. The project and audio owner keep their own copies. */
static uint32_t strip_preview_words[5 + VARIANT_STRIPS * VP_COUNT];
/* Called between render quanta in the same browser worklet as engine_render. */
__attribute__((used,visibility("default"))) int web_strip_audio_value(unsigned lane,unsigned field){
    if(lane>=VARIANT_STRIPS||field>=VP_COUNT)return -1;
    const sound_strip_config_t *config=engine_strip_config((int)lane);
    return config?variant_field_get(config,(int)field):-1;
}
__attribute__((used,visibility("default"))) uint32_t *web_strip_preview_snapshot(void){
    if(composition_read_state()||project_write_protected())return 0;
    uint32_t *out=strip_preview_words;
    *out++=1;*out++=composition_fingerprint();*out++=variant_current_revision();
    *out++=seq.transport_epoch;*out++=scoped_lock_revision;
    for(unsigned lane=0;lane<VARIANT_STRIPS;lane++){
        const sound_strip_config_t *strip=&proj.variant.strip[lane];
        if(!sound_strip_config_valid(strip))return 0;
        for(unsigned field=0;field<VP_COUNT;field++)*out++=variant_field_get(strip,field);
    }
    return strip_preview_words;
}
static uint32_t strip_edits[VARIANT_STRIPS];
__attribute__((used,visibility("default"))) uint32_t *web_strip_edits(void){return strip_edits;}
static int strip_stage(project_t *candidate,unsigned index,unsigned include_bypassed,const uint32_t *edits,unsigned count,unsigned prepare_audio){
    uint32_t seen=0;
    for(unsigned i=0;i<count;i++){
        unsigned lane=edits[i]>>16,value=edits[i]&65535u;
        if(lane>=VARIANT_STRIPS||(seen&(1u<<lane)))return VR_INVALID;
#ifdef X0X_BROWSER_MANUAL_PROTECTION
        if(web_manual_protection(1,index,0,255,lane,255)!=0)return VR_PROTECTED;
#endif
        seen|=1u<<lane;
        sound_strip_config_t *strip=&candidate->variant.strip[lane];
        unsigned flags=SOUND_STRIP_ENABLED|(index==0?SOUND_STRIP_HIGHPASS:SOUND_STRIP_LOWPASS);
        unsigned old=(unsigned)variant_field_get(strip,index);
        if((!include_bypassed&&(strip->flags&flags)!=flags)||value==old||
           value>(old*77936u+32768u)/65536u||value<(old*65536u+38968u)/77936u||
           !variant_field_set(strip,index,value))return VR_INVALID;
        if(prepare_audio && !engine_strip_restore_prepare(lane,strip))return VR_BUSY;
    }
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_strip_apply(unsigned fingerprint,unsigned revision,
    unsigned epoch,unsigned lockrev,unsigned index,unsigned include_bypassed,unsigned count){
    if(index>1||include_bypassed>1||count>VARIANT_STRIPS)return VR_INVALID;
    if(!web_strip_preview_snapshot()||ui_saves_held())return VR_BUSY;
    if(strip_preview_words[1]!=fingerprint||strip_preview_words[2]!=revision||
        strip_preview_words[3]!=epoch||strip_preview_words[4]!=lockrev)return SG_APPLY_STALE;
    if(!count)return VR_OK;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));
    if(!candidate)return VR_BUSY;
    int result=VR_INVALID;
    if(project_fingerprint()!=fingerprint||variant_current_revision()!=revision||
       seq.transport_epoch!=epoch||scoped_lock_revision!=lockrev){result=SG_APPLY_STALE;goto finish;}
    if(engine_queue_space()<count*VP_COUNT){result=VR_BUSY;goto finish;}
    *candidate=proj;
    result=strip_stage(candidate,index,include_bypassed,strip_edits,count,1);
    if(result!=VR_OK)goto finish;
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL||
        ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL){
        result=VR_FULL;goto finish;
    }
    undo_commit(&undo);
    for(unsigned i=0;i<count;i++){
        unsigned lane=strip_edits[i]>>16;
        engine_strip_restore_commit(lane,&candidate->variant.strip[lane]);
    }
    undo_commit(&undo);UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();result=VR_OK;
finish:
    ui_project_stage_finish(0);return result;
}
