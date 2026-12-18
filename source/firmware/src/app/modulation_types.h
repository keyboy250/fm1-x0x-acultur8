/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
enum { MOD_PITCH,MOD_CUTOFF,MOD_RESO,MOD_ENVMOD,MOD_SHAPE,MOD_PHASE_ENV,MOD_LEVEL,MOD_DESTS };
typedef struct {uint16_t mhz;uint8_t wave,sync,retrigger,reserved;} mod_lfo;
typedef struct {uint8_t source,destination;int16_t depth;} mod_route;
typedef struct {uint8_t enabled,mode,length,resonance,step[32];uint16_t cutoff,attack_ms,decay_ms;uint8_t depth,reserved;} mod_pattern;
typedef struct mod_config {uint16_t abi;uint8_t enabled,reserved;mod_lfo lfo[2];mod_route route[3];mod_pattern pattern;} mod_config;
typedef char mod_config_size[(sizeof(mod_config)==72)?1:-1];
void mod_config_defaults(mod_config *c);
int mod_config_valid(const mod_config *c);
int mod_config_is_default(const mod_config *c);
