/* SPDX-License-Identifier: GPL-3.0-only */
#include "../seq/live_euclidean_runtime.h"
#include "../seq/staggered_mutation.h"
#ifdef X0X_STAGGERED_MUTATION
#include "staggered_ui.inc"
#endif
static int le_ui_field_bounds(unsigned f,unsigned *lo,unsigned *hi){
#ifdef X0X_STAGGERED_MUTATION
 if(f>=33&&f<39){*lo=0;*hi=stg_max(f-33);return 1;}
#endif
 return le_field_bounds(f,lo,hi);
}
static unsigned le_ui_voice(void){return is_drum()?(unsigned)ui.part*11+ui.sel[ui.part]:(unsigned)(22+bidx());}
static int le_control_set(unsigned p,unsigned voice,unsigned field,unsigned value){
 if(seq.transport_stage||seq.transport_hold||ui_saves_held()||project_write_protected()||external_edit||ui.overlay==O_ASK)return 0;
 if(field==0&&value&&(!poly_expanded((const uint8_t *)&proj.sound)||(voice<22&&!seq.lane_enabled)))return 0;
#ifdef X0X_STAGGERED_MUTATION
 if(field>=33)return sm_control_set(p,voice,field-33,value);
#endif
 return le_history_field(p,voice,field,value);
}
static int le_ui_get(unsigned field);
static const char *le_ui_name(unsigned f){
#ifdef X0X_STAGGERED_MUTATION
if(f>=33)return sm_ui_name(f-33);
#endif
if(f>=5&&(f-5)%7==6&&le_ui_get(f-5)==LE_ROUNDED)return "ROUNDING";static const char *const base[]={"PLAY MODE","HITS","LENGTH","ROTATE","RATE"},*const lfo[]={"LFO ON","SHAPE","PERIOD","PHASE","LOW","HIGH","LEVELS"};return f<5?base[f]:lfo[(f-5)%7];}
static const x0x_param_t *le_ui_desc(unsigned f){
#ifdef X0X_STAGGERED_MUTATION
if(f>=33)return sm_ui_desc(f-33);
#endif

 static const char *const shapes[]={"SQUARE","SAW","STEPPED","SINE","TRIANGLE","ROUND SQ"},*const onoff[]={"OFF","ON"},*const playback[]={"PATTERN","EUCLIDEAN"};
#ifdef X0X_PARAM_DICTIONARY
 static xp_dynamic_t d={{0,255},0,0,0};
#else
 static x0x_param_t d={"",0,0,0};
#endif
 unsigned lo,hi;if(!le_field_bounds(f,&lo,&hi))return 0;
#ifdef X0X_PARAM_DICTIONARY
 d.max=(uint8_t)hi;d.def=(uint8_t)lo;d.names=f==0?playback:(f>=5&&(f-5)%7==0)?onoff:f>=5&&(f-5)%7==1?shapes:0;return &d.base;
#else
 d.max=(uint8_t)hi;d.def=(uint8_t)lo;d.names=f==0?playback:(f>=5&&(f-5)%7==0)?onoff:f>=5&&(f-5)%7==1?shapes:0;return &d;
#endif
}
static int le_ui_get(unsigned field){
#ifdef X0X_STAGGERED_MUTATION
if(field>=33)return stg_get(&proj.pat[seq.ppat[ui.part]],(unsigned)bidx(),field-33);
#endif
le_voice c;return le_runtime_get(seq.ppat[ui.part],le_ui_voice(),&c)?((const uint8_t *)&c)[field]:0;}
