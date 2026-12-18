/* SPDX-License-Identifier: GPL-3.0-only */
#include "pattern_nrpn.h"
static void cancel(le_nrpn_state *s){s->parameter=s->data=0;s->stage=s->data_valid=0;s->target_pattern=s->pattern;}
void le_nrpn_reset(le_nrpn_state *s){if(s){s->pattern=0;cancel(s);}}
int le_nrpn_receive(le_nrpn_state *s,unsigned channel,unsigned cc,unsigned value,le_nrpn_value *out){
 if(!s||!out||channel>15||cc>127||value>127)return -1;
 if(channel!=LE_NRPN_CHANNEL)return 0;
 if(cc==101||cc==100){cancel(s);return 1;}
 if(cc==99){s->parameter=(uint16_t)(value<<7);s->stage=1;s->data_valid=0;return 1;}
 if(cc==98){if(s->stage!=1)return 1;s->parameter|=(uint16_t)value;unsigned n=s->parameter-LE_NRPN_FIRST;
  if(s->parameter!=4095&&(s->parameter<LE_NRPN_FIRST||n>=LE_NRPN_VOICES*LE_NRPN_STRIDE||n%LE_NRPN_STRIDE>=LE_NRPN_FIELDS||(n%LE_NRPN_STRIDE>=33u&&n/LE_NRPN_STRIDE<22u))){cancel(s);return 1;}
  s->stage=2;s->target_pattern=s->pattern;return 1;
 }
 if(cc!=6&&cc!=38)return 0;
 if(s->stage!=2)return 1;
 if(cc==6){s->data=(uint16_t)(value<<7);s->data_valid=1;}else{if(!s->data_valid)return 1;s->data=(uint16_t)((s->data&16256u)|value);}
 if(s->parameter==4095){s->pattern=(uint8_t)(((uint32_t)s->data*31u+8191u)/16383u);le_nrpn_value next={s->data,255,255,s->pattern,0};*out=next;return 3;}
 unsigned n=s->parameter-LE_NRPN_FIRST;le_nrpn_value next={s->data,(uint8_t)(n/LE_NRPN_STRIDE),(uint8_t)(n%LE_NRPN_STRIDE),s->target_pattern,0};*out=next;return 2;
}
