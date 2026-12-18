#include "../../firmware/src/dsp/drum808.h"
/* Drum voices have dedicated sends. For synths and BREAK the corresponding
 * mixer part owns the sends. Kit-level drum mix sends are separate controls. */
static int web_send_owner(unsigned lane,int *target,int *voice,int indices[2]){
    if(lane>=25)return 0;
    *target=lane<11?T_909:lane<22?T_808:T_MIX;
    *voice=lane<11?(int)lane:lane<22?(int)lane-11:(int)lane-20;
    indices[0]=indices[1]=-1;
    for(int i=0;i<engine_nparams(*target,*voice);i++){
        const x0x_param_t *p=engine_param(*target,*voice,i);
        if(!p||!xp_name(p))continue;
        int send=(!strcmp(xp_name(p),"Rev")||!strcmp(xp_name(p),"REV"))?0:
                 (!strcmp(xp_name(p),"Dly")||!strcmp(xp_name(p),"DLY"))?1:-1;
        if(send<0)continue;
        if(xp_max(p)!=127||indices[send]>=0)return 0;
        indices[send]=i;
    }
    return indices[0]>=0&&indices[1]>=0;
}
static uint32_t send_words[5+25*6];
__attribute__((used,visibility("default"))) uint32_t *web_send_snapshot(void){
    if(composition_read_state()||project_write_protected())return 0;
    uint32_t *out=send_words;
    *out++=1;*out++=composition_fingerprint();*out++=variant_current_revision();*out++=seq.transport_epoch;*out++=scoped_lock_revision;
    for(unsigned lane=0;lane<25;lane++){
        int target,voice,indices[2];
        if(!web_send_owner(lane,&target,&voice,indices))return 0;
        *out++=target;*out++=voice;*out++=indices[0];*out++=indices[1];
        *out++=proj.sound.v[target][voice][indices[0]];*out++=proj.sound.v[target][voice][indices[1]];
    }
    return send_words;
}

static uint32_t send_edits[25];
uint32_t *web_drum_preview_snapshot(void);
int engine_web_drum_value(unsigned lane,unsigned index);
__attribute__((used,visibility("default"))) uint32_t *web_send_edits(void){return send_edits;}
static int sound_stage(project_t *candidate,const uint32_t *snapshot,unsigned field,unsigned includeDry,const uint32_t *edits,unsigned count){
    const int drums=field>=2;
    uint32_t seen=0;
    const unsigned column=field%2,stride=drums?8:6,limit=field==2?4:8;
    for(unsigned i=0;i<count;i++){
        unsigned word=edits[i],lane=word>>14,old=(word>>7)&127u,value=word&127u;
        if(lane>=(drums?22u:25u)||(seen&(1u<<lane))||old==value||value>old+limit||old>value+limit||
            (!drums&&!includeDry&&!old))return VR_INVALID;
#ifdef X0X_BROWSER_MANUAL_PROTECTION
        if(web_manual_protection(1,field+2,0,255,lane,255)!=0)return VR_PROTECTED;
#endif
        seen|=1u<<lane;
        const uint32_t *row=&snapshot[5+lane*stride];
        unsigned index=row[2+column];
        if(index==255||old!=row[4+column])return VR_INVALID;
        if(drums){
            int selector=lane>=11?drum808_sound_selector(lane-11):-1;
            if(engine_web_drum_value(lane,index)!=(int)old ||
               (selector>=0 && engine_web_drum_value(lane,selector)!=(int)row[6])){
                return SG_APPLY_STALE;
            }
        }
        candidate->sound.v[row[0]][row[1]][index]=(uint8_t)value;
    }
    return VR_OK;
}
__attribute__((used,visibility("default"))) int web_send_apply(unsigned fingerprint,unsigned revision,
    unsigned epoch,unsigned lockrev,unsigned field,unsigned includeDry,unsigned count){
    const int drums=field>=2;
    if(field>3||includeDry>1||count>(drums?22u:25u))return VR_INVALID;
    const uint32_t *snapshot=drums?web_drum_preview_snapshot():web_send_snapshot();
    if(!snapshot||ui_saves_held())return VR_BUSY;
    if(snapshot[1]!=fingerprint||snapshot[2]!=revision||snapshot[3]!=epoch||snapshot[4]!=lockrev)
        return SG_APPLY_STALE;
    if(!count)return VR_OK;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));
    if(!candidate)return VR_BUSY;
    int result=VR_INVALID;
    if(project_fingerprint()!=fingerprint||variant_current_revision()!=revision||
       seq.transport_epoch!=epoch||scoped_lock_revision!=lockrev){result=SG_APPLY_STALE;goto finish;}
    if(engine_queue_space()<count){result=VR_BUSY;goto finish;}
    *candidate=proj;

    result=sound_stage(candidate,snapshot,field,includeDry,send_edits,count);
    if(result!=VR_OK)goto finish;
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL||
       ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL){
        result=VR_FULL;goto finish;
    }
    undo_commit(&undo);
    const unsigned stride=drums?8:6,column=field%2;
    for(unsigned i=0;i<count;i++){
        const uint32_t *row=&snapshot[5+(send_edits[i]>>14)*stride];
        ui_external_sound(row[0],row[1],row[2+column],send_edits[i]&127u);
    }
    undo_commit(&undo);UI_OUTLINE_INVALIDATE();result=VR_OK;
finish:
    ui_project_stage_finish(0);return result;
}
