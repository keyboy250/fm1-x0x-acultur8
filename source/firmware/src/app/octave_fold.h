/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Return 1 with the closest octave equivalent, 0 if none, -1 for invalid
 * input. Refusals leave the caller's output untouched. */
static inline int octave_fold_note(int source,int low,int high,int enabled,uint8_t *out)
{
    if(!out || source<0 || source>127 || low<0 || high>127 || low>high || (enabled!=0 && enabled!=1))return -1;
    int n=source;
    if(enabled){
        if(n<low)n+=((low-n+11)/12)*12;
        else if(n>high)n-=((n-high+11)/12)*12;
        if(n<low || n>high)return 0;
    }
    *out=(uint8_t)n;return 1;
}
