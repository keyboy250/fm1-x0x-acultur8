/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser workspace snapshot, copied between render calls. No live pointers. */
static uint32_t rhythm_words[8 + 25 * 65 + 4 * 64 + NBASS + NBASS * 64 + 1 + 25 * 2];
__attribute__((used,visibility("default"))) uint32_t *web_rhythm_snapshot(unsigned pattern,unsigned block)
{
    if (pattern >= NPAT || composition_read_state() || project_write_protected()) return 0;
    const pattern_t *source = &proj.pat[pattern];
    const uint8_t *sound = (const uint8_t *)&proj.sound;
    unsigned independent = !!(proj.variant.arrangement.flags & POLY_FLAG);
    uint32_t *out = rhythm_words;
    *out++ = 1;
    *out++ = pattern;
    *out++ = independent;
    *out++ = composition_fingerprint();
    *out++ = variant_current_revision();
    *out++ = seq.transport_epoch;
    *out++ = scoped_lock_revision;
    *out++ = 25;
    for (unsigned lane = 0; lane < 25; lane++) {
        int length = independent ? poly_length(proj.pat,sound,pattern,lane) :
            lane < 22 ? source->drum[lane/11].len : lane < 24 ? source->bass[lane-22].len : 16;
        if (length < 1 || length > 64) return 0;
        *out++ = (unsigned)length;
        for (unsigned step = 0; step < 64; step++) {
            if (lane < 22) *out++ = sm_get(source->drum[lane/11].hit[lane%11],step);
            else if (lane < 24) *out++ = bstep_gate(&source->bass[lane-22].step[step]);
            else if (independent) *out++ = poly_break_gate(proj.pat,sound,pattern,step);
            else *out++ = step < 32 ? (source->brk.steps >> step) & 1u : 0;
        }
    }
    for (unsigned owner = 0; owner < 4; owner++) for (unsigned step = 0; step < 64; step++)
        *out++ = owner < 2 ? sm_get(source->drum[owner].accent,step) :
            !!(source->bass[owner-2].step[step].flags & BS_ACCENT);
    if (!sl_valid(&proj.synth.locks)) return 0;
    for (unsigned bass=0; bass<NBASS; bass++) {
        sg_lock path[SG_LEVELS];
        if (!sl_runtime_path(&proj.synth.locks,block,pattern,bass,path)) return 0;
        unsigned fields=0;
        for (unsigned level=0; level<SG_LEVELS; level++) fields |= path[level].fields;
        *out++ = !!(fields & SG_SCOPE);
    }
    for(unsigned bass=0;bass<NBASS;bass++)for(unsigned step=0;step<64;step++)
        *out++=!!(source->bass[bass].step[step].flags & BS_SLIDE);
    *out++ = independent && poly_mode(sound);
    for(unsigned lane=0;lane<25;lane++){
        unsigned rate=independent?poly_rate(proj.pat,sound,pattern,lane):
            lane<22?source->drum[lane/11].rate:lane<24?source->bass[lane-22].rate:RATE_16;
        unsigned allowed=0;
        if(independent){
            if(!poly_expanded(sound))allowed=(1u<<NRATES)-1u;
            else{
                unsigned family=poly_sync_family(proj.pat,sound,lane);
                unsigned limit=poly_sync_enabled(sound)?RF_COUNT:21;
                for(unsigned r=0;r<limit;r++)if(rf_allowed(family,r))allowed|=1u<<r;
            }
        }
        *out++=rate;*out++=allowed;
    }
    return rhythm_words;
}

/* Each word carries owner, step and proposed binary value. Storage is private
 * to this WASM instance. Commit publishes the staged project in one undo step. */
static uint32_t rhythm_edits[25 * 64];
__attribute__((used,visibility("default"))) uint32_t *web_rhythm_edit_buffer(void){return rhythm_edits;}

static int rhythm_stage_cell(project_t *candidate,unsigned pattern,unsigned field,
                             unsigned owner,unsigned step,unsigned value)
{
    pattern_t *p=&candidate->pat[pattern];
    if(field==2){
        bstep_t *s=&p->bass[owner-22].step[step];
        if(bstep_gate(s)!=G_NOTE)return VR_INVALID;
        s->flags=(s->flags&~BS_SLIDE)|(value?BS_SLIDE:0);return VR_OK;
    }
    if(field==1 && owner<2){sm_flip(p->drum[owner].accent,step);return VR_OK;}
    if(field==1){bstep_t *s=&p->bass[owner-2].step[step];s->flags=(s->flags&~BS_ACCENT)|(value?BS_ACCENT:0);return VR_OK;}
    if(owner<22){sm_flip(p->drum[owner/11].hit[owner%11],step);return VR_OK;}
    if(owner<24){bstep_t *s=&p->bass[owner-22].step[step];s->flags=(s->flags&~BS_GATE_MASK)|value;return VR_OK;}
    if(candidate->variant.arrangement.flags&POLY_FLAG){
        uint8_t *sound=(uint8_t *)&candidate->sound;
        int slice=poly_break_slice(candidate->pat,sound,pattern,step);
        poly_break_set(candidate->pat,sound,pattern,step,value,slice);
        return poly_break_gate(candidate->pat,sound,pattern,step)==(int)value &&
               poly_break_slice(candidate->pat,sound,pattern,step)==slice ? VR_OK : VR_INVALID;
    }
    if(step>=32)return VR_INVALID;
    sm_flip(&p->brk.steps,step);return VR_OK;
}
static int rhythm_stage(project_t *candidate,unsigned pattern,unsigned block,unsigned field,unsigned lanes,const uint32_t *edits,unsigned count){
    unsigned accent=field==1;
    uint32_t seen[25][2]={{0}};
    for(unsigned i=0;i<count;i++){
        unsigned entry=edits[i], owner=entry>>7, step=(entry>>1)&63, value=entry&1;
        if(field>=3){
            unsigned proposed=entry&127u;
            if(!rhythm_words[2019]||owner>=25||!(lanes&(1u<<owner))||seen[owner][0])return VR_INVALID;
            if(owner>=22&&owner<24&&rhythm_words[1889+owner-22])return VR_INVALID;
#ifdef X0X_BROWSER_MANUAL_PROTECTION
            if(web_manual_protection(0,field,pattern,block,owner,255)!=0)return VR_PROTECTED;
#endif
            seen[owner][0]=1;
            unsigned length=rhythm_words[8+owner*65],rate=rhythm_words[2020+owner*2];
            if(field==3){
                if(proposed<1||proposed>64||proposed==length||proposed>length+4||length>proposed+4)return VR_INVALID;
                length=proposed;
            }else{
                if(proposed>=RF_COUNT||proposed==rate||!(rhythm_words[2021+owner*2]&(1u<<proposed)))return VR_INVALID;
                rate=proposed;
            }
            poly_set(candidate->pat,(uint8_t *)&candidate->sound,pattern,owner,length,rate);
            continue;
        }
        if(owner>=(accent?4u:25u)||sm_get(seen[owner],step))return VR_INVALID;
        if(field==2 && (owner<22||owner>23))return VR_INVALID;
        sm_set(seen[owner],step);
        unsigned first=accent?(owner<2?owner*11:owner+20):owner;
        unsigned last=accent&&owner<2?first+10:first;
        for(unsigned lane=first;lane<=last;lane++){
            if(!(lanes&(1u<<lane))||step>=rhythm_words[8+lane*65])return VR_INVALID;
            if(lane>=22&&lane<24&&rhythm_words[1889+lane-22])return VR_INVALID;
#ifdef X0X_BROWSER_MANUAL_PROTECTION
            if(web_manual_protection(0,field,pattern,block,lane,step)!=0)return VR_PROTECTED;
#endif
        }
        unsigned old=accent?rhythm_words[1633+owner*64+step]:rhythm_words[9+owner*65+step];
        if(field==2)old=rhythm_words[1891+(owner-22)*64+step];
        if(old!=1-value||rhythm_stage_cell(candidate,pattern,field,owner,step,value)!=VR_OK)return VR_INVALID;
    }
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_rhythm_apply(unsigned pattern,unsigned block,
    unsigned fingerprint,unsigned revision,unsigned epoch,unsigned lockrev,unsigned field,
    unsigned lanes,unsigned count)
{
    if(field>4||!lanes||(lanes>>25)||count>(field>=3?25u:25u*64))return VR_INVALID;
    if(!web_rhythm_snapshot(pattern,block)||ui_saves_held()||engine_synth_busy(0)||engine_synth_busy(1))return VR_BUSY;
    if(rhythm_words[3]!=fingerprint||rhythm_words[4]!=revision||rhythm_words[5]!=epoch||rhythm_words[6]!=lockrev)return SG_APPLY_STALE;
    if(!count)return VR_OK;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));if(!candidate)return VR_BUSY;
    int result=VR_INVALID;
    if(project_fingerprint()!=fingerprint||variant_current_revision()!=revision||seq.transport_epoch!=epoch||scoped_lock_revision!=lockrev){result=SG_APPLY_STALE;goto finish;}
    *candidate=proj;

    result=rhythm_stage(candidate,pattern,block,field,lanes,rhythm_edits,count);
    if(result!=VR_OK)goto finish;
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL||
       ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL){result=VR_FULL;goto finish;}
    undo_commit(&undo);proj=*candidate;undo_commit(&undo);
    if(field>=3)engine_arrangement_refresh(&proj.variant.arrangement);
    UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();result=VR_OK;
finish:
    ui_project_stage_finish(0);return result;
}
