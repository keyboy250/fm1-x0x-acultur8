/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-only generation controls. No UI selection, flash or transport writes. */
enum { CG_ARM=1,CG_HIGH=2,CG_LAST=4,CG_CHANGED=8,CG_TOKEN_LO=16,CG_TOKEN_HI=32,CG_VAR=64,CG_CAPTURE=128 };
enum { CG_IDLE,CG_ACCEPTED,CG_PENDING,CG_APPLIED,CG_NO_CHANGE,CG_REJECTED,CG_UNSUPPORTED,CG_CANCELLED };
enum { CG_OK,CG_CONTEXT,CG_STALE,CG_STOP,CG_QUEUE,CG_PROTECTED,CG_OWNER,CG_VALUE,CG_MISSING,CG_MUTATE,CG_UNDO,CG_CANCEL,CG_INCOMPLETE,CG_CAPTURE_UNSUPPORTED,CG_DESTINATION,CG_COPY_ROOM };
static uint32_t cg_generation X0X_POOL;
#ifdef X0X_COMPOSITION_WIRE
/* Caller retains its existing critical section and validation boundary. */
static POLY_COLD void cg_snapshot_stamp(uint32_t *w){
 w[0]=variant_current_revision();w[1]=engine_queue_written();w[2]=engine_queue_read();w[3]=seq.transport_epoch;w[4]=cg_generation;
}
#endif
static void cf_cancel_pending(cc_source_t *s);
static int cp_apply(cc_source_t *s,int field,uint32_t value);
static int cp_snapshot(const cc_source_t *s,uint32_t *w);
static int cf_apply(cc_source_t *s,int field,uint32_t value);
static int cf_snapshot(const cc_source_t *s,unsigned page,unsigned index,uint32_t *w);
static void cg_changed(cc_source_t *s)
{
    s->generation.flags=(uint8_t)((s->generation.flags&~CG_ARM)|CG_CHANGED);
    if(cg_generation!=UINT32_MAX)cg_generation++;
}
static int cg_context(const cc_source_t *s)
{
    if((s->generation.drum && !(s->generation.flags&CG_VAR)) || ((s->generation.flags&(CG_VAR|CG_CAPTURE)) && s->applied.part<2))return s->ready && s->applied.part<2 && s->applied.kit==s->applied.part &&
        s->applied.drum<11 && s->applied.strip==s->applied.kit*11+s->applied.drum;
    return s->ready && s->applied.part>=2 && s->applied.part<=3 &&
        s->applied.bass==s->applied.part-2 && s->applied.strip==22+s->applied.bass;
}
static int cg_refuse(cc_source_t *s,int reason)
{
    cf_cancel_pending(s);
    s->generation.state=CG_REJECTED;s->generation.reason=(uint8_t)reason;
    s->generation.result_request=s->generation.request;
    if(!(s->generation.flags&CG_LAST) || s->generation.request>s->generation.last_request)s->generation.last_request=s->generation.request;
    s->guard.transport_epoch=variant_current_revision(); /* unarmed:receipt revision */
    s->generation.flags=(uint8_t)((s->generation.flags&~CG_ARM)|CG_LAST);
    if(cg_generation!=UINT32_MAX)cg_generation++;
    return CC_REJECTED;
}
/* One active recipe family per source; switching explicitly invalidates arm,
 * seed validity and the old recipe, while preserving monotonic request history. */
static void cg_family(cc_source_t *s,unsigned drum){
    cc_generation_t *g=&s->generation;
    if((g->flags&(CG_VAR|CG_CAPTURE)) || g->drum!=drum){cf_cancel_pending(s);cg_changed(s);g->flags&=(uint8_t)~(CG_VAR|CG_CAPTURE);g->drum=(uint8_t)drum;g->seed=0;g->seed_mask=0;
        g->mode=g->step=g->length=0;g->block=(uint8_t)(drum?50:0);}
}
/* A variation recipe reuses the existing16B source union,never project data.
 * seed packs raw seed[0:7],shape/range[8:10],constraint[11:12],block[16:23]. */
static void cv_family(cc_source_t *s){
    cc_generation_t *g=&s->generation;
    if(!(g->flags&CG_VAR)){cf_cancel_pending(s);cg_changed(s);g->flags=(uint8_t)((g->flags&~CG_CAPTURE)|CG_VAR);g->drum=0;g->mode=0;g->block=1;g->length=2;g->step=3;g->seed=0;g->seed_mask=0;}
}
static POLY_COLD int cg_apply(cc_source_t *s,int field,uint32_t value)
{
    cc_generation_t *g=&s->generation;
    if(field>=36 || ((g->flags&CG_CAPTURE) && g->drum && field>=8 && field<=11 && !(field==10 && (value==6 || value==7))))return cp_apply(s,field,value);
    if(field>=29 || (field==10 && (value==6 || value==7)) || ((g->flags&CG_CAPTURE) && field>=8 && field<=11))return cf_apply(s,field,value);
    if((field>=18 && field<=24) || field==27 || field==28){
        cv_family(s);uint32_t old=g->seed;unsigned shift=0,mask=0;int changed=0;
        if(field==18){changed=g->block!=value;g->block=(uint8_t)value;}
        else if(field==19){changed=g->length!=value;g->length=(uint8_t)value;}
        else if(field==20){changed=g->step!=value;g->step=(uint8_t)value;}
        else if(field==22){changed=g->mode!=value;g->mode=(uint8_t)value;}
        else{shift=field==21?0:field==23?8:field==24?9:field==27?11:16;
            mask=field==21||field==28?255u:field==23?1u:3u;
            g->seed=(g->seed&~(mask<<shift))|(value<<shift);changed=g->seed!=old;
            if(field==21){changed|=!g->seed_mask;g->seed_mask=1;}}
        if(changed)cg_changed(s);return CC_APPLIED;
    }
    if(field>=13 && field<=16){
        cg_family(s,1);
        if(field==16){if(g->seed!=value+1u || g->seed_mask!=1){cg_changed(s);g->seed=value+1u;g->seed_mask=1;}}
        else{uint8_t current=field==13?g->block:field==14?g->mode:g->step;
            if(current!=value){cg_changed(s);if(field==13)g->block=(uint8_t)value;else if(field==14)g->mode=(uint8_t)value;else g->step=(uint8_t)value;}}
        return CC_APPLIED;
    }
    if(field<8){
        if(field!=2 || (g->flags&(CG_VAR|CG_CAPTURE)))cg_family(s,0);
        if(field==0){if(g->mode!=value){cg_changed(s);g->mode=(uint8_t)value;}}
        else if(field<4){uint8_t *p=field==1?&g->block:field==2?&g->length:&g->step;
            if(*p!=value){cg_changed(s);*p=(uint8_t)value;}
        }else{unsigned shift=(unsigned)(field-4)*8;uint32_t seed=(g->seed&~(255u<<shift))|(value<<shift);
            if(seed!=g->seed || !(g->seed_mask&(1u<<(field-4)))){cg_changed(s);g->seed=seed;g->seed_mask|=(uint8_t)(1u<<(field-4));}}
        return CC_APPLIED;
    }
    if(field==8 || field==9){
        unsigned shift=field==8?0:7;uint16_t request=(uint16_t)((g->request&~(127u<<shift))|(value<<shift));
        if(g->request!=request){g->flags&=(uint8_t)~CG_ARM;g->request=request;if(cg_generation!=UINT32_MAX)cg_generation++;}
        g->flags|=(uint8_t)(field==8?CG_TOKEN_LO:CG_TOKEN_HI);return CC_APPLIED;
    }
    if(field==11 || (field==10&&!value)){
        if(value || field==10){if((g->flags&CG_ARM)||!(g->flags&CG_LAST)){g->state=CG_CANCELLED;g->reason=CG_CANCEL;}g->flags&=(uint8_t)~CG_ARM;if(cg_generation!=UINT32_MAX)cg_generation++;}
        return CC_APPLIED;
    }
    if(field==10){
        if(value==4 || value==5){cv_family(s);if(g->drum!=(value==5)){cg_changed(s);g->drum=(uint8_t)(value==5);}}
        if(value!=(uint32_t)((g->flags&CG_VAR)?(g->drum?5:4):g->drum?3:2)){cg_refuse(s,CG_VALUE);g->state=CG_UNSUPPORTED;return CC_UNSUPPORTED;}
        if(!cg_context(s) || (g->flags&(CG_TOKEN_LO|CG_TOKEN_HI))!=(CG_TOKEN_LO|CG_TOKEN_HI))return cg_refuse(s,CG_CONTEXT);
        if(g->flags&CG_VAR){
            if(!g->drum && g->seed_mask!=1)return cg_refuse(s,CG_VALUE);
            if(g->drum && seq.variation.lane!=255 && (seq.variation.lane!=s->applied.strip || seq.variation.pattern!=s->applied.pattern))return cg_refuse(s,CG_CONTEXT);
        }else if(g->seed_mask!=(g->drum?1:15) || !g->seed)return cg_refuse(s,CG_VALUE);
        if(cg_generation==UINT32_MAX)return cg_refuse(s,CG_STALE);
        if(g->flags&CG_LAST){
            if(g->request<g->last_request)return cg_refuse(s,CG_STALE);
            if(g->request==g->last_request)return (g->flags&CG_CHANGED)?cg_refuse(s,CG_STALE):CC_APPLIED;
        }
        int reason=ui_cc_action_arm(ACT_COPY,&s->guard);
        if(reason)return cg_refuse(s,reason==CA_PROTECTED?CG_PROTECTED:reason==CA_STOP?CG_STOP:reason==CA_QUEUE?CG_QUEUE:CG_OWNER);
        if(g->flags&CG_VAR)s->guard.fingerprint=variation_runtime_fingerprint();
        s->armed=0;g->flags=(uint8_t)((g->flags&~CG_CHANGED)|CG_ARM|CG_LAST);g->last_request=g->request;
        g->result_request=g->request;g->state=CG_ACCEPTED;g->reason=CG_OK;
        if(cg_generation!=UINT32_MAX)cg_generation++;
        return CC_APPLIED;
    }
    if(field==25 || field==26){if(!(g->flags&CG_VAR) || (g->flags&CG_CAPTURE) || (field==26)!=g->drum)return cg_refuse(s,CG_CONTEXT);}
    else if(field==12 || field==17){if((g->flags&(CG_VAR|CG_CAPTURE)) || (field==17)!=g->drum)return cg_refuse(s,CG_CONTEXT);}
    else return CC_UNSUPPORTED;
    if(!value){g->flags&=(uint8_t)~CG_HIGH;return CC_APPLIED;}
    if(g->flags&CG_HIGH)return CC_APPLIED;
    g->flags|=CG_HIGH;
    if((g->flags&CG_LAST)&&g->request==g->last_request && !(g->flags&CG_ARM))
        return (g->flags&CG_CHANGED)?cg_refuse(s,CG_STALE):(g->state==CG_APPLIED||g->state==CG_NO_CHANGE)?CC_APPLIED:CC_REJECTED;
    if(!(g->flags&CG_ARM) || !cg_context(s))return cg_refuse(s,CG_CONTEXT);
    int reason=ui_cc_action_ready(ACT_COPY);
    if(reason)return cg_refuse(s,reason==CA_PROTECTED?CG_PROTECTED:reason==CA_STOP?CG_STOP:reason==CA_QUEUE?CG_QUEUE:CG_OWNER);
    if(!engine_transport_reserve())return cg_refuse(s,CG_STOP);
    if(s->guard.revision!=variant_current_revision() || s->guard.transport_epoch!=seq.transport_epoch ||
       s->guard.fingerprint!=((g->flags&CG_VAR)?variation_runtime_fingerprint():project_fingerprint())){
        engine_transport_release();return cg_refuse(s,CG_STALE);
    }
    /* ui_generate_random checks the same stopped ownership under our transport
     * reservation. Its transport_hold preflight is waived only in this wrapper. */
    int rc=(g->flags&CG_VAR)?ui_variation_remote(s->applied.pattern,s->applied.strip,g->block,g->length,g->seed&255u,g->step,g->mode,(g->seed>>8)&7u,(g->seed>>11)&3u,(g->seed>>16)&255u,g->drum):g->drum?
#ifdef X0X_HIERARCHY_GENERATION
 ui_generate_drum_remote_context(s->applied.pattern,s->applied.kit,s->applied.drum,g->block,g->mode,g->step,g->seed,g->length,(unsigned)s->applied.block_low+((unsigned)s->applied.block_high<<7))
#else
 ui_generate_drum_remote(s->applied.pattern,s->applied.kit,s->applied.drum,g->block,g->mode,g->step,g->seed,g->length)
#endif
:ui_generate_remote(s->applied.pattern,s->applied.bass,g->mode,g->block,g->seed,g->length,g->step);
    uint32_t after=(g->flags&CG_VAR)?variation_runtime_fingerprint():project_fingerprint();engine_transport_release();
    g->flags=(uint8_t)((g->flags&~(CG_ARM|CG_CHANGED))|CG_LAST);
    g->last_request=g->request;g->result_request=g->request;s->guard.transport_epoch=variant_current_revision();
    if(rc==VR_OK){g->state=(after==s->guard.fingerprint)?CG_NO_CHANGE:CG_APPLIED;g->reason=CG_OK;}
    else{g->state=CG_REJECTED;g->reason=rc==VR_PROTECTED?CG_PROTECTED:rc==VR_UNSUPPORTED?CG_MUTATE:rc==VR_MISSING?CG_MISSING:rc==VR_FULL?CG_UNDO:rc==VR_BUSY?CG_OWNER:CG_VALUE;}
    if(cg_generation!=UINT32_MAX)cg_generation++;
    return rc==VR_OK?CC_APPLIED:CC_REJECTED;
}
void cc_generation_reset(void)
{
    unsigned i;for(i=0;i<CC_SOURCES;i++)memset(&cc_sources[i].generation,0,sizeof(cc_generation_t));
    if(cg_generation!=UINT32_MAX)cg_generation++;
}
/* Snapshot uses only main-owned values. Caller adds CRC and request echo. */
POLY_COLD int cc_generation_snapshot(unsigned source,unsigned page,unsigned index,uint32_t *w)
{
#ifdef X0X_LIVE_SETTINGS_READBACK
 if(page>=32&&page<=97){if(source>=CC_SOURCES||!w||index>127||cg_generation==UINT32_MAX||ui_pattern_query_busy())return -2;cg_snapshot_stamp(w);return project_live_settings_page(page,index,w);}
#endif

#ifdef X0X_STACK_STATUS_QUERY
    /* These pages already require the same pointer/source/generation checks.
     * Share them before dispatch without changing the older page contracts. */
    if(page>=25&&page<=31&&(source>=CC_SOURCES||!w||cg_generation==UINT32_MAX))return -1;
    if(page==25||page==28||page==31){
        if(index||(page==28&&!synth_project_valid(&proj.synth)))return -1;
        uint32_t saved=plat_control_enter();cg_snapshot_stamp(w);
        if(page==31){plat_control_leave(saved);w[5]=1;w[6]=0x314b5453u;plat_stack_status(w+7);return 12;}
        int count;
        if(page==25)count=engine_audio_status_snapshot(w+5);
        else{w[5]=1;w[6]=0x3143504eu;count=engine_pad_constraint_snapshot(w+7)?16:-1;}
        plat_control_leave(saved);return count<0?count:count+5;
    }
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(page==29||page==30){
        if(
#ifndef X0X_STACK_STATUS_QUERY
        source>=CC_SOURCES||!w||cg_generation==UINT32_MAX||
#endif
        !scoped_lock_revision||index>=(page==29?15u:64u)||!synth_project_valid(&proj.synth))return -1;
        uint32_t saved=plat_control_enter();
        
#ifdef X0X_COMPOSITION_WIRE
        cg_snapshot_stamp(w);
#else
        w[0]=variant_current_revision();w[1]=engine_queue_written();w[2]=engine_queue_read();w[3]=seq.transport_epoch;w[4]=cg_generation;
#endif
        w[5]=1;w[6]=page==29?0x314b4c53u:0x31524b4cu;w[7]=index;w[8]=scoped_lock_revision;
        unsigned count;
        if(page==29){
            const uint8_t *raw=(const uint8_t *)&proj.synth.locks;unsigned first=index*48u,n=(SL_BYTES-first)/4u;if(n>12)n=12;
            w[9]=SL_BYTES;w[10]=n;for(unsigned i=0;i<n;i++){unsigned off=first+i*4;w[11+i]=(uint32_t)raw[off]|((uint32_t)raw[off+1]<<8)|((uint32_t)raw[off+2]<<16)|((uint32_t)raw[off+3]<<24);}count=11+n;
        }else{
            unsigned bass=index&1u,pattern=index>>1,active=seq.ppat[PART_303A+bass];
            unsigned block=(seq.arrangement.flags&ARR_ENABLED)&&seq.song&&seq.song_pos<seq.song->len&&seq.song_pos<192?seq.song_pos:255;
            int result=engine_generation_status(bass),origin=engine_generation_origin(bass);
            if(active>=32||result<0||result>3||origin<0||(origin>=32&&origin!=255)||(origin==255&&result)||seq.playing>1){plat_control_leave(saved);return -1;}
            w[9]=proj.pat[pattern].bass[bass].gen.seed;w[10]=active;w[11]=block;w[12]=active==pattern?seq.mut_rng[bass]:0;w[13]=active==pattern;
            w[14]=(uint32_t)result;w[15]=(uint32_t)origin;w[16]=seq.playing;
            w[17]=(seq.req_start?1u:0u)|(seq.req_stop?2u:0u)|(seq.req_cont?4u:0u)|(seq.transport_stage?8u:0u)|(seq.transport_hold?16u:0u);count=18;
        }
        plat_control_leave(saved);return (int)count;
    }
#endif
#if defined(X0X_AUDIO_STATUS_QUERY) && !defined(X0X_STACK_STATUS_QUERY)
    if(page==25){
        if(source>=CC_SOURCES || index || cg_generation==UINT32_MAX || !w)return -1;
        uint32_t saved=plat_control_enter();
        
#ifdef X0X_COMPOSITION_WIRE
        cg_snapshot_stamp(w);
#else
        w[0]=variant_current_revision();w[1]=engine_queue_written();w[2]=engine_queue_read();
        w[3]=seq.transport_epoch;w[4]=cg_generation;
#endif
        int count=engine_audio_status_snapshot(w+5);
        plat_control_leave(saved);return count<0?count:count+5;
    }
#endif
#if defined(X0X_NOTE_CONSTRAINTS_PROJECT) && !defined(X0X_STACK_STATUS_QUERY)
    if(page==28){
        if(source>=CC_SOURCES||index||!w||cg_generation==UINT32_MAX||!synth_project_valid(&proj.synth))return -1;
        uint32_t saved=plat_control_enter();
        
#ifdef X0X_COMPOSITION_WIRE
        cg_snapshot_stamp(w);
#else
        w[0]=variant_current_revision();w[1]=engine_queue_written();w[2]=engine_queue_read();w[3]=seq.transport_epoch;w[4]=cg_generation;
#endif
        w[5]=1;w[6]=0x3143504eu;int ok=engine_pad_constraint_snapshot(w+7);
        plat_control_leave(saved);return ok?21:-1;
    }
#endif
#ifdef X0X_MODULATION_PROJECT
    if(page==26||page==27){
        if(
#ifndef X0X_STACK_STATUS_QUERY
        source>=CC_SOURCES||!w||cg_generation==UINT32_MAX||
#endif
        index>=(page==26?10u:2u)||!synth_project_valid(&proj.synth))return -1;
        unsigned part=page==26?index/5:index;uint32_t state[7];
        uint32_t saved=plat_control_enter();
        
#ifdef X0X_COMPOSITION_WIRE
        cg_snapshot_stamp(w);
#else
        w[0]=variant_current_revision();w[1]=engine_queue_written();w[2]=engine_queue_read();w[3]=seq.transport_epoch;w[4]=cg_generation;
#endif
        engine_modulation_status(part,state);uint32_t sync_running=(uint32_t)engine_modulation_clock_running();plat_control_leave(saved);
        unsigned count=5;w[count++]=1;w[count++]=0x31444f4du;w[count++]=part;
        if(page==26){unsigned block=index%5;w[count++]=block;w[count++]=state[0];w[count++]=state[1];for(unsigned f=block*12;f<(block+1)*12&&f<58;f++)w[count++]=(uint32_t)engine_modulation_field(part,f);}
        else{for(unsigned f=0;f<7;f++)w[count++]=state[f];w[count++]=(uint32_t)engine_modulation_field(part,0);w[count++]=(uint32_t)engine_synth_get(part,0);w[count++]=(uint32_t)engine_modulation_field(part,20);w[count++]=sync_running;}
        return (int)count;
    }
#endif
    if(page==23){if(source>=CC_SOURCES)return -1;return d9_workload_snapshot(index,w);}
    if(page==22){if(source>=CC_SOURCES)return -1;return worker_trace_snapshot(index,w);}
    if(page==21){if(source>=CC_SOURCES||index)return -1;return slow_block_stage_snapshot(w);}
    if(page==20){if(source>=CC_SOURCES||index)return -1;return slow_block_snapshot(w);}
    unsigned n=0;if(source>=CC_SOURCES || (index && page!=6 && page!=12 && page!=13 && page!=14 && page!=15 && page!=17 && page!=18 && page!=19) || cg_generation==UINT32_MAX)return -1;
    const cc_source_t *s=&cc_sources[source];const cc_generation_t *g=&s->generation;
    
#ifdef X0X_COMPOSITION_WIRE
    cg_snapshot_stamp(w);n=5;
#else
    w[n++]=variant_current_revision();w[n++]=engine_queue_written();w[n++]=engine_queue_read();
    w[n++]=seq.transport_epoch;w[n++]=cg_generation;
#endif

#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(page==24){
        w[n++]=AC8_PROFILE_ABI;w[n++]=AC8_PROFILE_MAGIC;w[n++]=AC8_PROFILE_ID;
        w[n++]=AC8_PROFILE_FLAGS;w[n++]=AC8_PROFILE_STRIPS;w[n++]=AC8_PROFILE_UNAVAILABLE_LANES;
        w[n++]=X0X_FIRMWARE_ID;w[n++]=60;return (int)n;
    }
#endif
    if(page==11){w[n++]=1;w[n++]=0x4b503031u;w[n++]=39;w[n++]=16;w[n++]=7;w[n++]=X0X_FIRMWARE_ID;w[n++]=proj.kick.active;w[n++]=engine_kick_idle();w[n++]=proj.kick.cfg[HK_SOURCE]!=4 || proj.kick.sample_fingerprint==engine_kick_sample_fingerprint();w[n++]=ui_dirty();w[n++]=project_checkpoint_matches();w[n++]=proj.kick.sample_fingerprint;return (int)n;}
    if(page==12||page==13){if(index>2)return -1;for(unsigned f=index*13;f<index*13+13&&f<HK_COUNT;f++)w[n++]=page==12?(unsigned)engine_kick_get(f):(unsigned)engine_kick_applied(f);return (int)n;}
    if(page==19){if(index>2)return -1;for(unsigned f=index*13;f<index*13+13;f++)w[n++]=(unsigned)engine_kick_current((int)f);return (int)n;}
    if(page==14){if(index>3||!s->ready)return -1;for(unsigned step=index*16;step<index*16+16;step++)w[n++]=(unsigned)engine_kick_step_get(s->applied.pattern,(int)step);return (int)n;}
    if(page==15){if(index>=16||!ui_kick_edit_ready())return -1;kick_preset_t preset;int rc=project_kick_preset_get(index,&preset);w[n++]=(uint32_t)rc;w[n++]=rc==VR_OK?preset.kick.sample_fingerprint:0;uint32_t h=2166136261u;if(rc==VR_OK)for(unsigned i=0;i<sizeof preset;i++)h=(h^((const uint8_t *)&preset)[i])*16777619u;w[n++]=rc==VR_OK?h:0;return (int)n;}
    if(page==18){if(index>=16||seq.playing||seq.transport_stage)return -1;kick_preset_t preset;memset(&preset,0,sizeof preset);int rc=project_kick_preset_get(index,&preset);w[n++]=(uint32_t)rc;for(unsigned i=0;i<17;i++){const uint8_t *b=(const uint8_t *)&preset+4*i;w[n++]=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);}return (int)n;}

    if(page==17){if(index>1)return -1;if(!index){for(int f=0;f<engine_nparams(T_808,0);f++)w[n++]=proj.sound.v[T_808][0][f];}else for(int f=0;f<VP_COUNT;f++)w[n++]=(unsigned)variant_field_get(&proj.variant.strip[11],f);return (int)n;}
    if(page==16){w[n++]=g->mode==7;w[n++]=g->request;w[n++]=g->result_request;w[n++]=g->state;w[n++]=g->reason;w[n++]=s->armed;w[n++]=g->seed;w[n++]=s->guard.fingerprint;return (int)n;}
    if(page==10)return cp_snapshot(s,w);
    if(page==5 || page==6)return cf_snapshot(s,page,index,w);
    if(page==0){w[n++]=2;w[n++]=1;
        unsigned features=127;
#ifdef X0X_AUDIO_STATUS_QUERY
        features|=128;
#endif
#ifdef X0X_MODULATION_PROJECT
        features|=256;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
        features|=512;
#ifdef X0X_SCOPED_LOCKS_PROJECT
        features|=1024;
#endif
#endif
        w[n++]=features;
        w[n++]=CC_SOURCES;w[n++]=X0X_FIRMWARE_ID;}
    else if(page==1){w[n++]=s->applied.pattern;w[n++]=s->applied.part;w[n++]=s->applied.strip;
        w[n++]=s->ready;w[n++]=(g->flags&CG_ARM)!=0;w[n++]=g->request;w[n++]=g->seed_mask;}
    else if(page==2){if(g->drum || (g->flags&(CG_VAR|CG_CAPTURE)))return -1;w[n++]=g->mode;w[n++]=g->block;w[n++]=g->length;w[n++]=g->step;w[n++]=g->seed;}
    else if(page==3){if(!g->drum || (g->flags&(CG_VAR|CG_CAPTURE)))return -1;w[n++]=g->block;w[n++]=g->mode;w[n++]=g->step;
        w[n++]=g->seed_mask?g->seed-1u:0;w[n++]=g->seed;w[n++]=g->length;w[n++]=g->seed_mask!=0;}
    else if(page==8){if(!(g->flags&CG_VAR))return -1;
        w[n++]=g->block;w[n++]=g->length;w[n++]=g->step;w[n++]=g->seed&255u;w[n++]=g->mode;
        w[n++]=(g->seed>>8)&1u;w[n++]=(g->seed>>9)&3u;w[n++]=(g->seed>>11)&3u;
        w[n++]=(g->seed>>16)&255u;w[n++]=g->seed_mask!=0;w[n++]=g->drum;}
    else if(page==9){const pattern_variation_t *v=&seq.variation;
        w[n++]=v->lane;w[n++]=v->pattern;w[n++]=v->every;w[n++]=v->amount;w[n++]=v->seed;w[n++]=v->anchor;
        w[n++]=v->mode;w[n++]=v->options&1u;w[n++]=v->options>>1;w[n++]=v->notes;w[n++]=v->low;w[n++]=v->high;
        w[n++]=s->ready && v->lane==s->applied.strip && v->pattern==s->applied.pattern;}
    else if(page==7){w[n++]=ui.cc_mode;w[n++]=g->mode==7?5:(g->flags&CG_CAPTURE)?(g->drum?4:3):(g->flags&CG_VAR)?2:g->drum;w[n++]=cc_stats.accepted;w[n++]=cc_stats.rejected;
        w[n++]=cc_stats.unsupported;w[n++]=cc_stats.busy;w[n++]=cc_stats.coalesced;w[n++]=cc_stats.overflow;}
    else if(page==4){w[n++]=(g->flags&CG_LAST)!=0;w[n++]=g->result_request;w[n++]=g->request;
        w[n++]=g->state;w[n++]=g->reason;w[n++]=s->guard.revision;w[n++]=(g->flags&CG_ARM)?0:s->guard.transport_epoch;
        w[n++]=s->guard.fingerprint;w[n++]=(g->flags&CG_CHANGED)!=0;}
    else return -1;
    return (int)n;
}

#include "cc_capture.inc"

#include "cc_copy.inc"
