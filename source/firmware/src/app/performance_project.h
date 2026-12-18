/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mute_control.h"
#define PERFORMANCE_PROJECT_MAGIC 0x3150474du /* MGP1 */
typedef struct {uint32_t magic;uint16_t version,bytes;mc_config config;uint8_t enabled,reserved;} performance_project;
typedef char performance_project_size[(sizeof(performance_project)==68)?1:-1];
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
void performance_project_defaults(performance_project *p);
#else
static inline void performance_project_defaults(performance_project *p){for(unsigned i=0;i<sizeof *p;i++)((uint8_t *)p)[i]=0;p->magic=PERFORMANCE_PROJECT_MAGIC;p->version=1;p->bytes=sizeof *p;mc_config_defaults(&p->config);}
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
int performance_project_valid(const performance_project *p);
#else
static inline int performance_project_valid(const performance_project *p){return p && p->magic==PERFORMANCE_PROJECT_MAGIC && p->version==1 && p->bytes==sizeof *p && p->enabled<=1 && !p->reserved && mc_config_valid(&p->config) && !p->config.group[24] && !p->config.lane_fade[24];}
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
int performance_project_is_default(const performance_project *p);
#else
static inline int performance_project_is_default(const performance_project *p){performance_project d;performance_project_defaults(&d);for(unsigned i=0;i<sizeof d;i++)if(((const uint8_t *)p)[i]!=((const uint8_t *)&d)[i])return 0;return 1;}
#endif
