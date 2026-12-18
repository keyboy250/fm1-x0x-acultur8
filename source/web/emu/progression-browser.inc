/* Browser-only copy of arrangement metadata for a stopped preview. */
static uint32_t progression_words[10 + 2 * NSONG];
__attribute__((used,visibility("default"))) uint32_t *web_progression_snapshot(void)
{
    if(composition_read_state() || project_write_protected() || !arrangement_valid(&proj.variant.arrangement))return 0;
    const arrangement_settings_t *a=&proj.variant.arrangement;
    unsigned length=proj.arr.song.len;
    if(length>NSONG)return 0;
    unsigned degrees=1; /* zero denotes an empty chord */
    for(unsigned degree=1;degree<=7;degree++){
        harmony_spec_t spec={a->key,a->mode,degree,a->parent};
        harmony_triad_t chord;
        if(harmony_resolve(&spec,60,0,127,&chord))degrees|=1u<<degree;
    }
    uint32_t *out=progression_words;
    *out++=1;*out++=composition_fingerprint();*out++=variant_current_revision();
    *out++=seq.transport_epoch;*out++=scoped_lock_revision;*out++=length;
    *out++=a->key;*out++=a->mode;*out++=a->parent;*out++=degrees;
    for(unsigned i=0;i<length;i++){
        *out++=ARR_DEGREE(a->degree[i]);
        *out++=ARR_BARS(&proj.arr.song.bar[i],a->degree[i]);
    }
    return progression_words;
}

/* Worklet owns the reviewed list. Each record encodes block, old and new value. */
static uint32_t progression_edits[NSONG];
__attribute__((used,visibility("default"))) uint32_t *web_progression_edits(void){return progression_edits;}
static int progression_stage(project_t *candidate,unsigned duration,const uint32_t *edits,unsigned count){
    uint8_t seen[NSONG]={0};
    for(unsigned i=0;i<count;i++){
        uint32_t word=edits[i];
        unsigned block=word>>12,old=(word>>6)&63u,value=word&63u;
        if(block>=candidate->arr.song.len||seen[block]||old==value||
           old!=progression_words[10+2*block+duration])return VR_INVALID;
#ifdef X0X_BROWSER_MANUAL_PROTECTION
        if(web_manual_protection(2,duration,0,block,0,255)!=0)return VR_PROTECTED;
#endif
        seen[block]=1;
        uint8_t *metadata=&candidate->variant.arrangement.degree[block];
        if(duration){
            if(value<1||value>32||value>old+2||old>value+2)return VR_INVALID;
            song_bar_t *bar=&candidate->arr.song.bar[block];
            unsigned encoded=value-1;
            bar->mute=(bar->mute&31u)|((encoded&7u)<<5);
            *metadata=ARR_DEGREE(*metadata)|(encoded&24u);
            if(encoded&24u)candidate->variant.arrangement.flags|=ARR_EXTENDED;
        }else{
            if(value<1||value>7||!(progression_words[9]&(1u<<value)))return VR_INVALID;
            *metadata=(*metadata&24u)|value;
        }
    }
    if(!arrangement_valid(&candidate->variant.arrangement))return VR_INVALID;
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_progression_apply(unsigned fingerprint,unsigned revision,
    unsigned epoch,unsigned lockrev,unsigned duration,unsigned count)
{
    if(duration>1||count>NSONG)return VR_INVALID;
    if(!web_progression_snapshot()||ui_saves_held()||engine_synth_busy(0)||engine_synth_busy(1))return VR_BUSY;
    if(progression_words[1]!=fingerprint||progression_words[2]!=revision||
       progression_words[3]!=epoch||progression_words[4]!=lockrev)return SG_APPLY_STALE;
    if(!count)return VR_OK;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));
    if(!candidate)return VR_BUSY;
    int result=VR_INVALID;
    if(project_fingerprint()!=fingerprint||variant_current_revision()!=revision||
       seq.transport_epoch!=epoch||scoped_lock_revision!=lockrev){result=SG_APPLY_STALE;goto finish;}
    *candidate=proj;

    result=progression_stage(candidate,duration,progression_edits,count);
    if(result!=VR_OK)goto finish;
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL||
       ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL){
        result=VR_FULL;goto finish;
    }
    undo_commit(&undo);proj=*candidate;undo_commit(&undo);
    engine_arrangement_refresh(&proj.variant.arrangement);
    UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();result=VR_OK;
finish:
    ui_project_stage_finish(0);return result;
}
