/* SPDX-License-Identifier: GPL-3.0-only */
#include "../../firmware/src/seq/live_euclidean_runtime.h"
static uint8_t web_le_saved[LE_BANK_BYTES],web_le_transfer[LE_BANK_BYTES];
static unsigned web_le_has_saved;
static int web_le_save_prepare(void){return le_runtime_export(web_le_transfer,sizeof web_le_transfer);}
static void web_le_save_finish(int rc){
#ifdef X0X_LE_NATIVE_STORAGE
 if(!rc)web_le_has_saved=0;
#else
 if(!rc){memcpy(web_le_saved,web_le_transfer,sizeof web_le_saved);web_le_has_saved=1;store_writes++;}
#endif
}
static void web_le_load_saved(void){if(web_le_has_saved){(void)le_runtime_import(web_le_saved,sizeof web_le_saved);
#ifdef X0X_LE_NATIVE_STORAGE
 le_runtime_touch();
#endif
 }else le_runtime_defaults();}
#define LE_EXPORT __attribute__((used,visibility("default")))
LE_EXPORT unsigned web_le_version(void){return 1;}
LE_EXPORT uint8_t *web_le_buffer(void){return web_le_transfer;}
LE_EXPORT int web_le_saved_export(void){if(!web_le_has_saved)return 0;memcpy(web_le_transfer,web_le_saved,sizeof web_le_transfer);return sizeof web_le_transfer;}
LE_EXPORT int web_le_saved_import(unsigned n){
le_bank_view view;if(browser_wider_booted||!le_bank_open(&view,web_le_transfer,n))return -1;memcpy(web_le_saved,web_le_transfer,n);web_le_has_saved=1;return 0;}
LE_EXPORT int web_le_get(unsigned p,unsigned v){le_voice c;if(!le_runtime_get(p,v,&c))return 0;memcpy(web_le_transfer,&c,sizeof c);return sizeof c;}
LE_EXPORT int web_le_set(unsigned p,unsigned v,unsigned field,unsigned value){
 if(field==0&&value&&(!poly_expanded((const uint8_t *)&proj.sound)||(v<22&&!seq.lane_enabled)))return -4;
 return le_control_set(p,v,field,value)?0:-3;
}
LE_EXPORT int web_le_cc(unsigned packet,unsigned source){return cc_message(packet,(uint8_t)source);}
LE_EXPORT int web_le_effective(unsigned p,unsigned v){const le_voice_result *x=le_runtime_effective(p,v);if(!x)return 0;memcpy(web_le_transfer,x,sizeof *x);return sizeof *x;}

LE_EXPORT unsigned web_le_base_hash(void){const uint8_t *p=(const uint8_t *)proj.pat;unsigned h=2166136261u;for(unsigned i=0;i<sizeof proj.pat;i++)h=(h^p[i])*16777619u;return h;}
LE_EXPORT unsigned web_le_context(void){return poly_expanded((const uint8_t *)&proj.sound)&&seq.lane_enabled?1:0;}

LE_EXPORT int web_le_save_result(void){return le_last_save_code;}
LE_EXPORT unsigned web_le_sizes(unsigned q){return q==0?sizeof proj:q==1?WR_STAGE_BYTES:q==2?sizeof cv_px:0;}

LE_EXPORT int web_le_curve(unsigned p,unsigned v,unsigned q){le_voice c;if(q>=4||!le_runtime_get(p,v,&c))return 0;uint32_t *out=(uint32_t *)web_le_transfer;for(unsigned i=0;i<=32;i++)out[i]=le_lfo_wave(c.lfo[q].shape,c.lfo[q].levels,i==32?65535:i*2048);return 33;}
LE_EXPORT unsigned web_le_phase(unsigned p,unsigned v,unsigned q){le_voice c;return q<4&&le_runtime_get(p,v,&c)?le_lfo_phase(&c.lfo[q],le_runtime_position(),384):0;}
LE_EXPORT unsigned web_le_playing(void){return seq.playing!=0;}

/* Read-only, emulator-only ABI. Position is the actual current local lane step,
 * not a host-time extrapolation. Inactive pattern and unstarted clocks invalidate
 * the cursor while preserving the raw state for diagnostic tests. */
LE_EXPORT int web_le_position(unsigned p,unsigned v){
 if(p>=32||v>=24)return 0;
 unsigned part=v<22?v/11:v-20,pos=(unsigned)seq_lane_position(&seq,(int)v);
 unsigned length=(unsigned)seq_lane_length(&seq,(int)v),rate=(unsigned)seq_lane_rate(&seq,(int)v);
 web_le_transfer[0]=1;web_le_transfer[1]=seq.playing!=0;
 web_le_transfer[2]=seq.ppat[part];web_le_transfer[3]=(uint8_t)pos;
 web_le_transfer[4]=(uint8_t)length;web_le_transfer[5]=(uint8_t)rate;
 web_le_transfer[6]=seq.lane_enabled!=0;
 web_le_transfer[7]=(seq.ppat[part]==p&&length>=1&&length<=64&&pos<length&&(v>=22||seq.lane_enabled))?1:0;
 return 8;
}



LE_EXPORT unsigned web_le_point(unsigned p,unsigned v,unsigned q){le_voice c;return q<4&&le_runtime_get(p,v,&c)?le_lfo_wave(c.lfo[q].shape,c.lfo[q].levels,le_lfo_phase(&c.lfo[q],le_runtime_position(),384)):0;}

#ifdef X0X_STAGGERED_MUTATION
/* Stagger settings use the same native control admission as the device. */
LE_EXPORT int web_sm_get(unsigned p,unsigned b){if(p>=32||b>=2)return 0;for(unsigned f=0;f<5;f++)web_le_transfer[f]=(uint8_t)stg_get(&proj.pat[p],b,f);return 5;}
LE_EXPORT int web_sm_set(unsigned p,unsigned b,unsigned f,unsigned value){return b<2&&sm_control_set(p,22+b,f,value)?0:-3;}
LE_EXPORT unsigned web_sm_stage(unsigned p,unsigned b){return p<32&&b<2&&seq.stagger_owner[b]==p?stg_stage(&proj.pat[p],b,(uint32_t)le_runtime_position()-seq.stagger_origin[b]):0;}

#endif
