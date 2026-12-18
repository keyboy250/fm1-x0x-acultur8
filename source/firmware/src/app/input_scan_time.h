/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define INPUT_SCAN_KEYS 27u
/* Producer edges belong to the scan context. Snapshot fields belong to main;
 * the platform excludes the producer while copying changed keys. */
typedef struct {
 uint32_t last[INPUT_SCAN_KEYS],generation[INPUT_SCAN_KEYS];
 uint32_t seen_ms[INPUT_SCAN_KEYS],seen_generation[INPUT_SCAN_KEYS];
 uint32_t producer_keys,up_valid,seen_keys,seen_valid;
} input_scan_time_t;
static void input_scan_reset(volatile input_scan_time_t *s){
 for(unsigned i=0;i<INPUT_SCAN_KEYS;i++)s->last[i]=s->generation[i]=s->seen_ms[i]=s->seen_generation[i]=0;
 s->producer_keys=s->up_valid=s->seen_keys=s->seen_valid=0;
}
static void input_scan_edge(volatile input_scan_time_t *s,unsigned key,int down,uint32_t ms){
 if(key>=INPUT_SCAN_KEYS)return;
 uint32_t bit=1u<<key;if(!!(s->producer_keys&bit)==!!down)return;
 s->last[key]=ms;
 if(down){
  uint32_t g=s->generation[key]+1u;s->generation[key]=g?g:1u;
  s->up_valid&=~bit;s->producer_keys|=bit;
 }else{
  s->up_valid|=bit;s->producer_keys&=~bit;
 }
}
static void input_scan_snapshot(volatile input_scan_time_t *s,uint32_t keys){
 keys&=(1u<<INPUT_SCAN_KEYS)-1u;uint32_t changed=keys^s->seen_keys;
 for(unsigned i=0;i<INPUT_SCAN_KEYS;i++)if(changed&(1u<<i)){
  uint32_t bit=1u<<i;int down=!!(keys&bit);
  s->seen_ms[i]=s->last[i];s->seen_generation[i]=s->generation[i];
  if(s->generation[i] && (down || (s->up_valid&bit)))s->seen_valid|=bit;else s->seen_valid&=~bit;
 }
 s->seen_keys=keys;
}
static int input_scan_event(const volatile input_scan_time_t *s,unsigned key,int down,uint32_t *ms,uint32_t *generation){
 if(key>=INPUT_SCAN_KEYS || !ms || !generation)return 0;
 uint32_t bit=1u<<key;if(!(s->seen_valid&bit)||!!(s->seen_keys&bit)!=!!down)return 0;
 *ms=s->seen_ms[key];*generation=s->seen_generation[key];return 1;
}
