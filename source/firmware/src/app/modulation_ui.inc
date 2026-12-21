/* SPDX-License-Identifier: GPL-3.0-only */
/* Exact decimal components fit the existing uint8 pot descriptor without
 * quantizing saved mHz/ms/Hz values. ENV resets the whole compound field. */
#include "pitch_ui.inc"
static const x0x_param_t *mod_ui_desc(unsigned f,unsigned component){
 static const char *const wave[]={"SINE","TRI","SQR"},*const sync[]={"FREE","1/8","1/4","1/2","1","2","4","8","16"},*const source[]={"LFO1","LFO2","ENV"},*const dest[]={"PITCH","CUT","RES","EMOD","SHAPE","PENV","LEVEL"},*const filter[]={"LP","BP"},*const length[]={"16","32"};
 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t enable={2384,14},waves={2475,120},tri={2510,128},synced={2461,203},free_rate={2496,201},restart[2]={{2468,14},{2503,14}};
#else
x0x_param_t enable={"ENABLE",1,0,ONOFF_N},waves={"L1WAVE",2,0,wave},tri={"L2WAVE",2,1,wave},synced={"L1BEAT",8,6,sync},free_rate={"L2BEAT",8,0,sync},restart[2]={{"L1NOTE",1,0,ONOFF_N},{"L2NOTE",1,0,ONOFF_N}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t rate[2][3]={{{3334,131},{2447,212},{2454,208}},{{3340,131},{2482,211},{2489,208}}};
#else
x0x_param_t rate[2][3]={{{"L1 Hz",20,0,0},{"L1 .01",99,50,0},{"L1.001",9,0,0}},{{"L2 Hz",20,0,0},{"L2 .01",99,23,0},{"L2.001",9,0,0}}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t src[3]={{2657,115},{2678,125},{2699,130}},dst[3]={{2664,187},{2685,189},{2706,187}},depth[3]={{2650,140},{2671,140},{2692,140}};
#else
x0x_param_t src[3]={{"R1 SRC",2,0,source},{"R2 SRC",2,1,source},{"R3 SRC",2,2,source}},dst[3]={{"R1DEST",6,MOD_CUTOFF,dest},{"R2DEST",6,MOD_LEVEL,dest},{"R3DEST",6,MOD_CUTOFF,dest}},depth[3]={{"R1 DEP",254,127,0},{"R2 DEP",254,127,0},{"R3 DEP",254,127,0}};
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t pattern[]={{1341,14},{115,12},{1269,2},{2300,35},{3907,61},{2230,132},{2321,205},{2608,188}};
#else
x0x_param_t pattern[]={ {"FILTER",1,0,ONOFF_N},{"MODE",1,0,filter},{"LENGTH",1,0,length},{"CUT100",100,6,0},{"RESO",127,38,0},{"ATKx10",200,0,0},{"DEC100",80,2,0},{"OCTAVE",6,3,0} };
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t fine[]={{2293,212},{2223,210},{2328,209},{2314,208}};
#else
x0x_param_t fine[]={ {"CUT Hz",99,50,0},{"ATK ms",9,3,0},{"DECx10",9,2,0},{"DEC ms",9,0,0} };
#endif

 static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t steps[32]={{2832,42},{2839,42},{2846,42},{2853,42},{2860,42},{2867,42},{2874,42},{2881,42},{2888,42},{2895,42},{2902,42},{2909,42},{2916,42},{2923,42},{2930,42},{2937,42},{2944,42},{2951,42},{2958,42},{2965,42},{2972,42},{2979,42},{2986,42},{2993,42},{3000,42},{3007,42},{3014,42},{3021,42},{3028,42},{3035,42},{3042,42},{3049,42}};
#else
x0x_param_t steps[32]={
#define MS(n) {"STEP" #n,127,0,0}
 MS(01),MS(02),MS(03),MS(04),MS(05),MS(06),MS(07),MS(08),MS(09),MS(10),MS(11),MS(12),MS(13),MS(14),MS(15),MS(16),MS(17),MS(18),MS(19),MS(20),MS(21),MS(22),MS(23),MS(24),MS(25),MS(26),MS(27),MS(28),MS(29),MS(30),MS(31),MS(32)
#undef MS
 };
#endif

 if(f>=58)return pitch_ui_desc(f-58);if(!f)return &enable;
 if(f<9){unsigned l=(f-1)/4;switch((f-1)%4){case 0:return l?&tri:&waves;case 1:return component<3?&rate[l][component]:0;case 2:return l?&free_rate:&synced;default:return &restart[l];}}
 if(f<18){unsigned r=(f-9)/3;return (f-9)%3==0?&src[r]:(f-9)%3==1?&dst[r]:&depth[r];}
 if(f<26){if(component){if(f==21)return &fine[0];if(f==23)return &fine[1];if(f==24)return component==1?&fine[2]:&fine[3];return 0;}return &pattern[f-18];}
 return &steps[f-26];
}
static int mod_ui_value(unsigned part,unsigned f,unsigned component){
 if(f>=58)return engine_pitch_range_field(part,f-58);
 int v=engine_modulation_field(part,f);if(v< -127)return 0;
 if(f==2||f==6)return component==0?v/1000:component==1?(v/10)%100:v%10;
 if(f==21)return component?v%100:v/100;if(f==23)return component?v%10:v/10;if(f==24)return component==0?v/100:component==1?(v/10)%10:v%10;
 if(f==20)return v==32;if(f>=9&&f<18&&(f-9)%3==2)return v+127;return v;
}
static void mod_ui_set(unsigned part,unsigned f,unsigned component,int value,int reset){
 if(mod_ui_owned()){say("EDITOR BUSY",0);return;}
 if(f>=58){
  unsigned field=f-58;
  if(reset)value=pitch_ui_default(part,field);
  if(engine_pitch_range_field(part,field)==value)return;
  if(engine_pitch_range_set(part,field,value))mark_dirty();else say("RANGE REFUSED / STOP",0);
  return;
 }
 int old=engine_modulation_field(part,f),v=value;
 if(reset)v=engine_modulation_field_default(f);
 else if(f==2||f==6){v=component==0?value*1000+old%1000:component==1?(old/1000)*1000+value*10+old%10:(old/10)*10+value;if(v<20)v=20;if(v>20000)v=20000;}
 else if(f==21){v=component?(old/100)*100+value:value*100+old%100;if(v<30)v=30;if(v>10000)v=10000;}
 else if(f==23){v=component?(old/10)*10+value:value*10+old%10;if(v<1)v=1;if(v>2000)v=2000;}
 else if(f==24){v=component==0?value*100+old%100:component==1?(old/100)*100+value*10+old%10:(old/10)*10+value;if(v<5)v=5;if(v>8000)v=8000;}
 else if(f==20)v=value?32:16;
 else if(f>=9&&f<18&&(f-9)%3==2)v=value-127;
 if(v==old)return;if(engine_modulation_field_set(part,f,v))mark_dirty();else say("STOP / RELEASE SYNTH",0);
}
