/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "compact_auto_break.h"
#define AUTO_PROJECT_MAGIC 0x31504241u /* ABP1 */
typedef struct {uint32_t magic;uint16_t version,bytes;uint8_t base_format,reserved[2];cab_config config;} auto_break_project;
typedef char auto_project_size[(sizeof(auto_break_project)==36)?1:-1];
static inline void auto_project_defaults(auto_break_project *p){for(unsigned i=0;i<sizeof *p;i++)((uint8_t *)p)[i]=0;p->magic=AUTO_PROJECT_MAGIC;p->version=1;p->bytes=sizeof *p;p->base_format=14;}
static inline int auto_project_valid(const auto_break_project *p){
 if(!p||p->magic!=AUTO_PROJECT_MAGIC||p->version!=1||p->bytes!=sizeof *p||p->base_format<14||p->base_format>18||p->reserved[0]||p->reserved[1]||p->config.lane[24])return 0;
 for(unsigned lane=0;lane<24;lane++){unsigned v=p->config.lane[lane];if((v&64u)||((v>>4)&3u)>2||(v&15u)>10)return 0;}
 return 1;
}
static inline int auto_project_is_default(const auto_break_project *p){for(unsigned lane=0;lane<CAB_LANES;lane++)if(p->config.lane[lane])return 0;return 1;}
