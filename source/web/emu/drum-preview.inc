/* Tune/decay use native panel units. The 909 clap has a separately labelled
 * Tail parameter. No decay substitute exists for the 909 rimshot. */
static uint32_t drum_preview_words[5+22*8];
extern int engine_web_drum_value(unsigned lane,unsigned index);
__attribute__((used,visibility("default"))) int web_drum_audio_value(unsigned lane,unsigned index){
    return engine_web_drum_value(lane,index);
}
__attribute__((used,visibility("default"))) uint32_t *web_drum_preview_snapshot(void){
    if(composition_read_state()||project_write_protected())return 0;
    uint32_t *out=drum_preview_words;
    *out++=1;*out++=composition_fingerprint();*out++=variant_current_revision();*out++=seq.transport_epoch;*out++=scoped_lock_revision;
    for(unsigned lane=0;lane<22;lane++){
        int target=lane<11?T_909:T_808,voice=lane%11;
        unsigned indices[3]={255,255,255},tail=0;
        for(int i=0;i<engine_nparams(target,voice);i++){
            const x0x_param_t *d=engine_param(target,voice,i);
            if(!d||!xp_name(d))return 0;
            unsigned field=!strcmp(xp_name(d),"Tune")?0:!strcmp(xp_name(d),"Decay")?1:!strcmp(xp_name(d),"Sound")?2:3;
            if(lane==6&&!strcmp(xp_name(d),"Tail")){field=1;tail=1;}
            if(field==3)continue;
            if(indices[field]!=255||xp_max(d)!=(field==2?1:127))return 0;
            indices[field]=i;
        }
        *out++=target;*out++=voice;*out++=indices[0];*out++=indices[1];
        *out++=indices[0]==255?255:proj.sound.v[target][voice][indices[0]];
        *out++=indices[1]==255?255:proj.sound.v[target][voice][indices[1]];
        *out++=indices[2]==255?255:proj.sound.v[target][voice][indices[2]];*out++=tail;
    }
    return drum_preview_words;
}
