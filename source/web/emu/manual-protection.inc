/* Private browser adapter to the native saved lock owners. No sidecar locks,
 * wire addresses, firmware resource changes or new project format. */
__attribute__((used,visibility("default"))) int web_manual_protection(
    unsigned domain,unsigned field,unsigned pattern,unsigned block,unsigned lane,unsigned step){
    if(!wider_lock_ready||!HIERARCHY_VALID())return -1;
    if(domain==0){
        /* USER1 gates have no stored lane/step lock cells in the current
         * schema. Their existing composition/block/pattern ancestors still
         * apply, including at native Apply. Do not alias another sound's bits. */
        if(lane==24 && field==MH_GATE){
            if(pattern>=NPAT||(block>=NSONG&&block!=255)||(step>=64&&step!=255))return -1;
            return mh_get(&hierarchy_live,MH_COMPOSITION,0,0,0)||
                (block<NSONG&&mh_get(&hierarchy_live,MH_BLOCK,block,0,0))||
                mh_get(&hierarchy_live,MH_PATTERN,pattern,0,0);
        }
        if(field>MH_RATE||pattern>=NPAT||lane>=24||(block>=NSONG&&block!=255)||
           (step>=64&&step!=255)||(field>=MH_LENGTH&&step!=255))return -1;
        int inherited=mh_alias_path(&hierarchy_live,field,block,pattern,lane);
        if(inherited<0)return -1;
        if(lane>=22){
            sg_lock path[SG_LEVELS];
            if(!sl_runtime_path(&proj.synth.locks,block,pattern,lane-22,path))return -1;
            for(unsigned i=0;i<SG_LEVELS;i++)if(path[i].fields&SG_SCOPE)inherited=1;
        }
        if(step!=255){
            unsigned plane=field==MH_GATE?ML_GATE:field==MH_ACCENT?ML_ACCENT:ML_SLIDE;
            int cell=ui_wider_step_alias_locked(plane,pattern,lane,step);
            if(cell<0)return -1;
            inherited|=cell;
        }
        return inherited;
    }
    if(domain==1){
        if(pattern||block!=255||step!=255)return -1;
#ifdef X0X_EXTENDED_HIERARCHY
        return ui_extended_sound_path(lane,field);
#else
        return mh_sound_path(&hierarchy_live,lane,field);
#endif
    }
    if(domain==2){
        if(pattern||lane||step!=255)return -1;
        return mh_progress_path(&hierarchy_live,block,field);
    }
    return -1;
}
/* ABI-bound scalar access. Native setters retain stopped admission, history,
 * lock revision, dirty state, write protection and bank persistence. */
__attribute__((used,visibility("default"))) int web_manual_hierarchy(
    unsigned abi,unsigned write,unsigned kind,unsigned pattern,unsigned lane,unsigned field,unsigned value){
    if(abi!=1||write>1||(!write&&value)||!wider_lock_ready||!HIERARCHY_VALID())return VR_INVALID;
    return write?ui_hierarchy_set(kind,pattern,lane,field,value):ui_hierarchy_get(kind,pattern,lane,field);
}
__attribute__((used,visibility("default"))) int web_manual_step(
    unsigned abi,unsigned write,unsigned field,unsigned pattern,unsigned lane,unsigned step,unsigned value){
    if(abi!=1||write>1||(!write&&value)||!wider_lock_ready||!HIERARCHY_VALID())return VR_INVALID;
    return write?ui_wider_step_set(field,pattern,lane,step,value):ui_wider_step_get(field,pattern,lane,step);
}
