/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only ABI1. Shared setters own validation, reservation and persistence. */
#if defined(X0X_DUAL_SYNTH_PROTOTYPE) && defined(X0X_OCTAVE_FOLD_PROTOTYPE) && defined(X0X_ARP_PROTOTYPE)
static variant_snapshot_t web_synth_view;
__attribute__((used,visibility("default"))) variant_snapshot_t *web_synth_snapshot(int target)
{
    if(target<0 || target>=2)return 0;
    variant_snapshot(VS_INFO,0,0,&web_synth_view);
    web_synth_view.section=100;web_synth_view.count=13;
    for(int i=0;i<4;i++)web_synth_view.value[i]=(unsigned)engine_synth_get((unsigned)target,i);
    for(int i=0;i<3;i++)web_synth_view.value[4+i]=(unsigned)engine_fold_get((unsigned)target,i);
    for(int i=0;i<6;i++)web_synth_view.value[7+i]=(unsigned)engine_arp_get((unsigned)target,i);
    return &web_synth_view;
}
__attribute__((used,visibility("default"))) variant_reply_t *web_synth_command(
    int abi,int op,uint32_t request,int target,int voice,int index,int32_t value)
{
    static const uint8_t limits[12]={1,7,127,15,1,127,127,1,127,127,127,127};
    int result=VR_INVALID;
    if(abi!=1){result=VR_UNSUPPORTED;goto done;}
    if(op!=1){
        if(op<3 || op>7 || target || voice || index || value)goto done;
        if(op==3 && web_slice_control_state()){result=VR_BUSY;goto done;}
        if(op==7 && project_performance_upgrade_needed()){
            if(web_slice_control_state()){result=VR_BUSY;goto done;}
            if(project_write_protected()){result=VR_PROTECTED;goto done;}
            /* Reuse native epoch/witness-bound confirmation; no write here. */
            mutes_save_question();result=2;goto done;
        }
        /* Preserve the original shared history/save implementation. */
        return web_variant_command(abi,op,request,0,0,0,0);
    }
    if(target<0 || target>=2 || voice || index<0 || index>=12 || value<0 || value>limits[index])goto done;
    if(project_write_protected()){result=VR_PROTECTED;goto done;}
    /* An edit belongs to an admitted browser gesture; physical input/ASK wins. */
    if(!external_edit || ui.rec || ui.btn || ui.keys || ui.overlay==O_ASK || perf_testing() || save_wait ||
       seq.playing || seq.req_start || seq.req_cont || seq.req_stop || seq.transport_stage || seq.transport_hold ||
       engine_synth_busy((unsigned)target)){result=VR_BUSY;goto done;}
    if(index<4){
        result=engine_synth_set((unsigned)target,index,value)?VR_QUEUED:VR_BUSY;
    }else if(index<7){
        int values[3];for(int i=0;i<3;i++)values[i]=engine_fold_get((unsigned)target,i);
        values[index-4]=value;
        if(values[1]>values[2])goto done;
        result=engine_fold_set((unsigned)target,values[0],values[1],values[2])?VR_OK:VR_BUSY;
    }else{
        uint8_t notes[4];for(int i=0;i<4;i++)notes[i]=(uint8_t)engine_arp_get((unsigned)target,i+1);
        if(index>7)notes[index-8]=(uint8_t)value;
        result=engine_arp_set((unsigned)target,index==7?value:engine_arp_get((unsigned)target,0),notes)?VR_OK:VR_BUSY;
    }
    if(result>=0)ui_external_changed();
done:
    variant_snapshot(VS_INFO,0,0,&web_variant_view);
    web_variant_reply=(variant_reply_t){request,web_variant_view.revision,engine_queue_written(),result};
    return &web_variant_reply;
}
#endif
