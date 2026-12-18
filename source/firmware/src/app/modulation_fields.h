/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "modulation_types.h"
#define MOD_FIELDS 58u
/* Private native field schema, not MIDI CC assignments. Rates are exact mHz,
 * attack/decay exact ms, routes signed -127..127; all32 strengths retained. */
static int mod_field_get(const mod_config *c,unsigned f){
 if(!c||f>=MOD_FIELDS)return -2147483647;
 if(!f)return c->enabled;
 if(f<9){const mod_lfo *l=&c->lfo[(f-1)/4];switch((f-1)%4){case 0:return l->wave;case 1:return l->mhz;case 2:return l->sync;default:return l->retrigger;}}
 if(f<18){const mod_route *r=&c->route[(f-9)/3];return (f-9)%3==0?r->source:(f-9)%3==1?r->destination:r->depth;}
 switch(f){case 18:return c->pattern.enabled;case 19:return c->pattern.mode;case 20:return c->pattern.length;case 21:return c->pattern.cutoff;case 22:return c->pattern.resonance;case 23:return c->pattern.attack_ms;case 24:return c->pattern.decay_ms;case 25:return c->pattern.depth;default:return c->pattern.step[f-26];}
}
static int mod_field_valid(unsigned f,int v){
 if(f>=MOD_FIELDS)return 0;
 if(!f||f==18||f==19)return v>=0&&v<=1;
 if(f<9){switch((f-1)%4){case 0:return v>=0&&v<=2;case 1:return v>=20&&v<=20000;case 2:return v>=0&&v<=8;default:return v>=0&&v<=1;}}
 if(f<18)return (f-9)%3==0?v>=0&&v<=2:(f-9)%3==1?v>=0&&v<MOD_DESTS:v>=-127&&v<=127;
 if(f==20)return v==16||v==32;if(f==21)return v>=30&&v<=10000;if(f==23)return v>=1&&v<=2000;if(f==24)return v>=5&&v<=8000;if(f==25)return v>=0&&v<=6;return v>=0&&v<=127;
}
static void mod_field_put(mod_config *c,unsigned f,int v){
 if(!f)c->enabled=(uint8_t)v;
 else if(f<9){mod_lfo *l=&c->lfo[(f-1)/4];switch((f-1)%4){case 0:l->wave=(uint8_t)v;break;case 1:l->mhz=(uint16_t)v;break;case 2:l->sync=(uint8_t)v;break;default:l->retrigger=(uint8_t)v;break;}}
 else if(f<18){mod_route *r=&c->route[(f-9)/3];if((f-9)%3==0)r->source=(uint8_t)v;else if((f-9)%3==1)r->destination=(uint8_t)v;else r->depth=(int16_t)v;}
 else switch(f){case 18:c->pattern.enabled=(uint8_t)v;break;case 19:c->pattern.mode=(uint8_t)v;break;case 20:c->pattern.length=(uint8_t)v;break;case 21:c->pattern.cutoff=(uint16_t)v;break;case 22:c->pattern.resonance=(uint8_t)v;break;case 23:c->pattern.attack_ms=(uint16_t)v;break;case 24:c->pattern.decay_ms=(uint16_t)v;break;case 25:c->pattern.depth=(uint8_t)v;break;default:c->pattern.step[f-26]=(uint8_t)v;break;}
}
