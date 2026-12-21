/* SPDX-License-Identifier: GPL-3.0-only */
#include "pitch_lfo_range.h"
extern int engine_pitch_range_note(unsigned part,unsigned high);
extern int engine_pitch_range_field(unsigned part,unsigned field);
extern int engine_pitch_range_set(unsigned part,unsigned field,int value);

static const x0x_param_t *pitch_ui_desc(unsigned field)
{
    static const char *const modes[]={"LEGACY","FIXED","KEY"};
    static const char *const sources[]={"LFO1","LFO2"};
    static const char *const steps[]={"SMOOTH","SEMI","SCALE"};
#ifdef X0X_PARAM_DICTIONARY
    static const xp_dynamic_t params[] = {
        {{0,255},2,0,modes},{{0,255},1,0,sources},{{0,255},2,0,steps},
        {{0,255},127,0,0},{{0,255},127,0,0},{{0,255},10,4,0},
    };
    return field<6 ? &params[field].base : 0;
#else
    static const x0x_param_t params[] = {
        {"MODE",2,0,modes},{"SOURCE",1,0,sources},{"STEPS",2,0,steps},
        {"LOW",127,0,0},{"HIGH",127,0,0},{"OCTAVE",10,4,0},
    };
    return field<6 ? &params[field] : 0;
#endif
}

static int pitch_ui_default(unsigned part,unsigned field)
{
    int mode=engine_pitch_range_field(part,0);
    if(field==2)return mode==2 ? 2 : mode==1;
    if(field==3)return mode==1 ? 58 : 0;
    if(field==4)return mode==1 ? 82 : mode==2 ? 14 : 0;
    return field==5 && mode==2 ? 4 : 0;
}
