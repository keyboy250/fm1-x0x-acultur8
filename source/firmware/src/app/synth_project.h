/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#ifdef X0X_SCOPED_LOCKS_PROJECT
#if !defined(X0X_SCOPED_LOCKS_PROTOTYPE) || !defined(X0X_NOTE_CONSTRAINTS_PROJECT)
#error Saved scoped locks require dense runtime and saved constraints
#endif
#include "../seq/scoped_locks.h"
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#if !defined(X0X_NOTE_CONSTRAINTS) || !defined(X0X_MODULATION_PROJECT)
#error Saved constraints require native constraints and saved modulation
#endif
#include "../seq/note_constraints_types.h"
#endif
#ifdef X0X_MODULATION_PROJECT
#if !defined(X0X_MODULATION_PROTOTYPE) || !defined(X0X_ARP_PROTOTYPE)
#error Saved modulation requires the runtime and programmed-arp project owner
#endif
#include "modulation_types.h"
#endif
#ifdef X0X_ARP_PROTOTYPE
typedef struct {uint8_t enabled,note[4],reserved;} arp_project;
#endif
typedef struct {uint32_t magic;uint16_t version,bytes,phase_a,reserved;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
 uint16_t fold[2];
#ifdef X0X_ARP_PROTOTYPE
 arp_project arp[2];
#ifdef X0X_MODULATION_PROJECT
 mod_config modulation[2];
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 note_constraint_config constraints;
#ifdef X0X_SCOPED_LOCKS_PROJECT
 sl_table locks;
#endif
#endif
#endif
#endif
#endif
} synth_project;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
int synth_project_v1_valid(const synth_project *p);
#else
static inline int synth_project_v1_valid(const synth_project *p){return p && p->magic==0x314e5953u && p->version==1 && p->bytes==12 && !p->reserved && (!p->phase_a || (p->phase_a&0x8000u));}
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
int synth_fold_valid(unsigned c);
void synth_project_defaults(synth_project *p);
int synth_project_valid(const synth_project *p);
int synth_fold_is_default(const synth_project *p);
int synth_project_is_default(const synth_project *p);
#ifdef X0X_ARP_PROTOTYPE
void synth_arp_defaults(synth_project *p);
int synth_arp_is_default(const synth_project *p);
int synth_project_v2_valid(const synth_project *p);
#ifdef X0X_MODULATION_PROJECT
int synth_project_v3_valid(const synth_project *p);
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
int synth_project_v4_valid(const synth_project *p);
#ifdef X0X_SCOPED_LOCKS_PROJECT
int synth_project_v5_valid(const synth_project *p);
typedef char synth_project_size[(sizeof(synth_project)==896)?1:-1];
#else
typedef char synth_project_size[(sizeof(synth_project)==184)?1:-1];
#endif
#else
typedef char synth_project_size[(sizeof(synth_project)==172)?1:-1];
#endif
#else
typedef char synth_project_size[(sizeof(synth_project)==28)?1:-1];
#endif
#else
typedef char synth_project_size[(sizeof(synth_project)==16)?1:-1];
#endif
#else
static inline void synth_project_defaults(synth_project *p){p->magic=0x314e5953u;p->version=1;p->bytes=sizeof *p;p->phase_a=p->reserved=0;}
static inline int synth_project_valid(const synth_project *p){return synth_project_v1_valid(p);}
static inline int synth_project_is_default(const synth_project *p){return synth_project_valid(p) && !p->phase_a;}
typedef char synth_project_size[(sizeof(synth_project)==12)?1:-1];
#endif
