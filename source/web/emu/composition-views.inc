/* Browser-only readback dispatcher retained from the frozen legacy source. */
__attribute__((used,visibility("default"))) uint32_t *web_composition_snapshot(unsigned domain,unsigned pattern,unsigned block){
    if(composition_read_scope || (web_slice_control_state()&~1u))return 0;
    uint32_t *result=0;
    composition_read_scope=1;
    switch(domain){
    case 0:result=web_rhythm_snapshot(pattern,block);break;
    case 1:result=web_drum_preview_snapshot();break;
    case 2:result=web_strip_preview_snapshot();break;
    case 3:result=web_send_snapshot();break;
    case 4:result=web_progression_snapshot();break;
    }
    composition_read_scope=0;
    return result;
}
__attribute__((used,visibility("default"))) uint32_t *web_composition_snapshot_batch(unsigned mask,unsigned pattern,unsigned block){
    static uint32_t pointers[5];
    if(!mask || mask>31 || composition_read_scope || (web_slice_control_state()&~1u))return 0;
    composition_read_fingerprint=project_fingerprint();
    composition_read_scope=2;
    pointers[0]=(mask&1)?(uint32_t)(uintptr_t)web_rhythm_snapshot(pattern,block):0;
    pointers[1]=(mask&2)?(uint32_t)(uintptr_t)web_drum_preview_snapshot():0;
    pointers[2]=(mask&4)?(uint32_t)(uintptr_t)web_strip_preview_snapshot():0;
    pointers[3]=(mask&8)?(uint32_t)(uintptr_t)web_send_snapshot():0;
    pointers[4]=(mask&16)?(uint32_t)(uintptr_t)web_progression_snapshot():0;
    composition_read_scope=0;
    return pointers;
}
