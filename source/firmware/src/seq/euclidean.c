/* SPDX-License-Identifier: GPL-3.0-only */
#include "euclidean.h"
int ac8_euclidean_mask(uint32_t out[2],unsigned steps,unsigned hits,unsigned rotation)
{
    uint32_t words[2]={0,0};unsigned phase=0;
    if(!out||steps<1||steps>64||hits>steps||rotation>=steps)return 0;
    for(unsigned step=0;step<steps;step++){
        unsigned destination=step+rotation;
        if(destination>=steps)destination-=steps;
        if(phase<hits)words[destination>>5]|=1u<<(destination&31);
        phase+=hits;if(phase>=steps)phase-=steps;
    }
    out[0]=words[0];out[1]=words[1];return 1;
}
