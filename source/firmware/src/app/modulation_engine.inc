/* SPDX-License-Identifier: GPL-3.0-only */
/* Only the audio context changes runtime. Main edits an inactive bank while
 * transport and both note admission paths are reserved, then swaps one index. */
#ifdef X0X_MODULATION_PROJECT
#include "modulation_fields.h"
POLY_COLD int engine_modulation_field(unsigned part,unsigned field){return part<2?mod_field_get(&proj.synth.modulation[part],field):-2147483647;}
POLY_COLD int engine_modulation_field_set(unsigned part,unsigned field,int value){
 if(part>=2||!mod_field_valid(field,value))return 0;
 if(mod_field_get(&proj.synth.modulation[part],field)==value)return !project_write_protected()&&synth_project_valid(&proj.synth);
 mod_config c=proj.synth.modulation[part];mod_field_put(&c,field,value);return engine_modulation_set(part,&c);
}
POLY_COLD int engine_pitch_range_field(unsigned part,unsigned field){
    return part<2 ? pitch_project_field(&proj.synth.modulation[part],field) : 0;
}
/* Resolve the displayed endpoints with the same project key and scale as playback. */
POLY_COLD int engine_pitch_range_note(unsigned part,unsigned high){
    if(part>=2)return -1;
    const mod_config *config=&proj.synth.modulation[part];
    pitch_lfo_range range;
    if(!pitch_project_mode(config)||!pitch_project_prepare(config,&range,
       proj.variant.arrangement.key,proj.variant.arrangement.mode))return -1;
    return high?range.high:range.low;
}
POLY_COLD int engine_pitch_range_set(unsigned part,unsigned field,int value){
    if(part>=2)return 0;
    mod_config config=proj.synth.modulation[part];
    return pitch_project_put(&config,field,value) && engine_modulation_set(part,&config);
}
POLY_COLD int engine_modulation_field_default(unsigned field){mod_config c;mod_defaults(&c);return mod_field_get(&c,field);}
int engine_modulation_clock_running(void){return seq.playing&&!seq.transport_hold&&!seq.transport_stage&&((seq.clock.role_source&3u)!=CLOCK_FOLLOW||seq.clock.state==CLOCK_RUNNING);}
/* Audio context words are captured under one guard. initialized!=audible. */
POLY_COLD int engine_modulation_status(unsigned part,uint32_t words[7]){
 if(part>=2||!words)return 0;uint32_t saved=plat_control_enter();const mod_runtime *s=&modulation_state[part];
 words[0]=modulation_generation[part];words[1]=modulation_seen[part];words[2]=s->last_playing?s->pattern_cursor:32u;words[3]=s->phase[0];words[4]=s->phase[1];words[5]=s->control_left;words[6]=seq.playing;
 plat_control_leave(saved);return 1;
}
#if defined(X0X_WEB) && defined(X0X_PITCH_LFO_TEST)
__attribute__((export_name("web_pitch_field")))
int web_pitch_field(unsigned part,unsigned field,int value){
    if(value<0)return engine_pitch_range_field(part,field);
    return engine_pitch_range_set(part,field,value);
}
__attribute__((export_name("web_pitch_sample")))
int web_pitch_sample(unsigned part,int wave,int key,int scale){
    if(part>=2)return -1;
    const mod_config *config=&modulation_config[part][modulation_bank[part]];
    pitch_lfo_range range;
    if(!pitch_project_mode(config)||!pitch_project_prepare(config,&range,key,scale))return -1;
    return (int)pitch_lfo_sample(&range,wave);
}
#endif
#endif
POLY_COLD int engine_modulation_get(unsigned part,mod_config *out){
 if(part>=2||!out)return 0;*out=modulation_config[part][modulation_bank[part]];return 1;
}
POLY_COLD int engine_modulation_set(unsigned part,const mod_config *config){
 if(part>=2||!mod_valid(config)||project_write_protected()||modulation_generation[part]==0xffffffffu)return 0;
#ifdef X0X_MODULATION_PROJECT
 if(!synth_project_valid(&proj.synth))return 0;
#endif
 if(!engine_transport_reserve())return 0;
 unsigned mask=1u<<part;if(!engine_synth_edit_begin(mask,0)){engine_transport_release();return 0;}
 unsigned next=modulation_bank[part]^1u;modulation_config[part][next]=*config;
#ifdef X0X_MODULATION_PROJECT
 proj.synth.modulation[part]=*config;
#endif
 uint32_t saved=plat_control_enter();modulation_bank[part]=(uint8_t)next;++modulation_generation[part];plat_control_leave(saved);
 engine_synth_edit_end(mask);engine_transport_release();return 1;
}
#ifdef X0X_MODULATION_PROJECT
POLY_COLD int engine_modulation_ready(unsigned mask){
 return mask&&mask<4&&(!(mask&1)||modulation_generation[0]!=0xffffffffu)&&(!(mask&2)||modulation_generation[1]!=0xffffffffu);
}
POLY_COLD int engine_modulation_restore(unsigned mask,int force){
 if(!mask||mask>=4||force<0||force>1||!synth_project_valid(&proj.synth))return 0;
 unsigned changes=0;
 for(unsigned p=0;p<2;p++)if((mask&(1u<<p))&&(force||memcmp(&modulation_config[p][modulation_bank[p]],&proj.synth.modulation[p],sizeof(mod_config))))changes|=1u<<p;
 if(!changes)return 1;if(!engine_modulation_ready(changes))return 0;
 for(unsigned p=0;p<2;p++)if(changes&(1u<<p))modulation_config[p][modulation_bank[p]^1u]=proj.synth.modulation[p];
 uint32_t saved=plat_control_enter();for(unsigned p=0;p<2;p++)if(changes&(1u<<p)){modulation_bank[p]^=1u;++modulation_generation[p];}plat_control_leave(saved);return 1;
}
#endif
static const mod_config *modulation_sync(unsigned p){
 const mod_config *c=&modulation_config[p][modulation_bank[p]];
 if(modulation_seen[p]!=modulation_generation[p]){mod_reset(&modulation_state[p],c);modulation_seen[p]=modulation_generation[p];}
 return c;
}
static void modulation_step_event(unsigned p){
 const mod_config *c=modulation_sync(p);if(!c->enabled)return;
 mod_runtime *s=&modulation_state[p];mod_transport(s,c,seq.fade_run_epoch,seq.fade_from_top);
 mod_step(s,c,++modulation_events[p],seq.transport_epoch,1);
}
static void modulation_note_on(bass303_t *b,int note,int accent,int slide){
 /* The adapter is also used on standalone/copy voices in qualification. Do
  * not subtract unrelated pointers or give those voices live source state. */
 if(b==&b303[0]||b==&b303[1]){unsigned p=b==&b303[0]?0u:1u;const mod_config *c=modulation_sync(p);modulation_note[p]=(uint8_t)note;
 if(c->enabled)mod_note(&modulation_state[p],c,slide);}
 /* Parentheses deliberately invoke the original adapter rather than macro. */
 (slot_note_on)(b,note,accent,slide);
}
static int modulation_clamp(int v,int top){return v<0?0:v>top?top:v;}
static int modulation_effective(const mod_config *c,int phase){
 if(c->enabled&&pitch_project_mode(c))return 1;
 if(!mod_effective(c))return 0;if(c->pattern.enabled)return 1;
 for(unsigned i=0;i<3;i++)if(c->route[i].depth){unsigned d=c->route[i].destination;if(d==MOD_PITCH||d==MOD_LEVEL||(phase?(d==MOD_SHAPE||d==MOD_PHASE_ENV):(d>=MOD_CUTOFF&&d<=MOD_ENVMOD)))return 1;}return 0;
}
static int modulation_tail_active(unsigned p){
 const mod_config *c=&modulation_config[p][modulation_bank[p]];const mod_runtime *s=&modulation_state[p];
 return c->enabled&&(c->pattern.enabled||s->wet>0.00001f)&&(fm_fabsf(s->ic1)>0.0000001f||fm_fabsf(s->ic2)>0.0000001f);
}
__attribute__((noinline)) static void modulation_render(unsigned p,float *buf,unsigned n){
 bass303_t *b=&b303[p];const mod_config *c=modulation_sync(p);mod_runtime *s=&modulation_state[p];
 if(!c->enabled){slot_render(b,buf,(int)n);return;}
 float bpm=seq.ext?seq.ext_bpm:seq.bpm;if(!(bpm>=20.0f&&bpm<=300.0f))bpm=120.0f;
 int running=
#ifdef X0X_MODULATION_PROJECT
 engine_modulation_clock_running();
#else
 seq.playing&&!seq.transport_hold&&!seq.transport_stage&&((seq.clock.role_source&3u)!=CLOCK_FOLLOW||seq.clock.state==CLOCK_RUNNING);
#endif
 mod_transport(s,c,seq.fade_run_epoch,seq.fade_from_top);
 mod_tempo(s,c,(unsigned)(bpm*10.0f+0.5f));
 if(!modulation_effective(c,phase_active(b))){slot_render(b,buf,(int)n);mod_advance(s,c,n,running);return;}
 pitch_lfo_range pitch_range;
 const unsigned pitch_mode=pitch_project_mode(c);
 const int pitch_ready=pitch_mode&&pitch_project_prepare(c,&pitch_range,
        proj.variant.arrangement.key,proj.variant.arrangement.mode);
 unsigned done=0;
 while(done<n){
  if(!s->control_left)mod_control(s,c);unsigned count=n-done;if(count>s->control_left)count=s->control_left;
  float cutoff=b->cutoff,reso=b->reso,scaler=b->env_scaler,offset=b->env_offset,target=phase_active(b)?b->slew_y:b->osc_freq;
  int phase=phase_active(b),valid=1;
  if(phase){
   b->env_scaler=(float)modulation_clamp((int)(scaler*127.0f+0.5f)+mod_offset(s->delta[MOD_SHAPE],64),127)/127.0f;
   b->env_offset=(float)modulation_clamp((int)(offset*15.0f+0.5f)+mod_offset(s->delta[MOD_PHASE_ENV],15),15)/15.0f;
  }else{
   for(unsigned field=0;field<3;field++)if(s->delta[MOD_CUTOFF+field]){unsigned old=b->pot[field];bass303_set(b,(int)field,modulation_clamp((int)old+mod_offset(s->delta[MOD_CUTOFF+field],64),127));b->pot[field]=(uint8_t)old;}
  }
  if(pitch_ready&&modulation_note[p]<128){
   uint32_t mapped=pitch_lfo_sample(&pitch_range,s->source[pitch_project_field(c,PITCH_F_SOURCE)]);
   unsigned fold=fold_config[p];
   /* Preserve the existing fold bounds without folding outside the selected LFO range. */
   if(fold&0x4000u)valid=mapped>=((fold&127u)<<16)&&mapped<=(((fold>>7)&127u)<<16);
   if(valid){float frequency=(phase?440.0f:b->tuning)*fm_exp2f(((float)mapped/65536.0f-69.0f)/12.0f);if(phase)b->slew_y=frequency;else b->osc_freq=frequency;}
  }else if(!pitch_mode&&s->delta[MOD_PITCH]&&modulation_note[p]<128){
   uint8_t note=(uint8_t)modulation_clamp((int)modulation_note[p]+mod_offset(s->delta[MOD_PITCH],12),127);unsigned fold=fold_config[p];
   if(fold&0x4000u)valid=octave_fold_note(note,fold&127u,(fold>>7)&127u,1,&note)==1;
   if(valid){float frequency=(phase?440.0f:b->tuning)*fm_exp2f((float)((int)note-69)/12.0f);if(phase)b->slew_y=frequency;else b->osc_freq=frequency;}
  }
  slot_render(b,buf+done,(int)count);
  b->cutoff=cutoff;b->reso=reso;b->env_scaler=scaler;b->env_offset=offset;if(phase)b->slew_y=target;else b->osc_freq=target;
  mod_filter(s,c,buf+done,count);if(!valid)for(unsigned i=0;i<count;i++)buf[done+i]=0.0f;
  mod_advance(s,c,count,running);s->control_left-=count;done+=count;
 }
}
