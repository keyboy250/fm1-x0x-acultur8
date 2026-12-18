/* Private caller-owned diagnostics. No saved state, CC or wire assignments.
 * A trace is an explicit output: it can describe a refused pure plan. Native
 * callers must stage it and prove capture coherence before exposing its rows. */
#pragma once
#include <stdint.h>
enum {PD_NOTE=1,PD_TIMING,PD_VOICE,PD_HYBRID,PD_ENGINE,PD_STRIP,PD_GENERATOR,PD_PROGRESSION,PD_TEMPO,PD_CONTENT,PD_FINAL};
enum {PD_LOCKED=1,PD_POLICY,PD_BUDGET,PD_UNAVAILABLE,PD_BUSY,PD_CONFLICT,PD_CHANGED,PD_UNCHANGED,PD_INVALID,PD_SCOPE,PD_CONTEXT,PD_REASONS};
enum {PD_MAX_ROWS=16};
enum {PD_OWNER_GLOBAL=1,PD_OWNER_SPECIAL,PD_OWNER_EXTENDED,PD_OWNER_PROGRESSION,PD_OWNER_TEMPO};
enum {PD_FINAL_SCHEMA=32,PD_FINAL_LOCK_IMAGE,PD_FINAL_POLY,PD_FINAL_ADMISSION,PD_FINAL_RECIPE,PD_FINAL_SOURCE,PD_FINAL_OWNER_INPUT};
/* Detail zero remains the legacy generic result; IDs are local to control. */
enum {PD_SCHEMA_SYNTH=1,PD_SCHEMA_MUSICAL,PD_SCHEMA_PHASE,PD_SCHEMA_KICK,PD_SCHEMA_SONG};
enum {PD_IMAGE_SETTINGS=1,PD_IMAGE_SYNTH_LOCKS,PD_IMAGE_NOTE_LOCKS};
enum {PD_POLY_DISABLED=1,PD_POLY_UNSYNCED,PD_POLY_INVALID};
enum {PD_ADMIT_SYNTH=1,PD_ADMIT_KICK,PD_ADMIT_VOICE_MATCH,PD_ADMIT_HYBRID,PD_ADMIT_NOTE,PD_ADMIT_TIMING,PD_ADMIT_TEMPO};
enum {PD_RECIPE_VERSION=1,PD_RECIPE_BUDGET,PD_RECIPE_DOMAINS,PD_RECIPE_STRIP_FIELDS,PD_RECIPE_GENERATOR_FIELDS,PD_RECIPE_PROGRESSION_FIELDS,PD_RECIPE_RESERVED,PD_RECIPE_NOTE,PD_RECIPE_TIMING,PD_RECIPE_VOICE,PD_RECIPE_HYBRID,PD_RECIPE_ENGINE,PD_RECIPE_TEMPO,PD_RECIPE_STRIP,PD_RECIPE_GENERATOR,PD_RECIPE_PROGRESSION,PD_RECIPE_SELECTION};
enum {PD_SOURCE_HIERARCHY=1,PD_SOURCE_SYNTH,PD_SOURCE_MUSICAL,PD_SOURCE_SONG};
enum {PD_INPUT_ENGINE=1,PD_INPUT_STRIP,PD_INPUT_TEMPO};
#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
enum {PD_FINAL_OUTER_RECIPE=39,PD_FINAL_CONTENT_RECIPE};
enum {PD_OUTER_RIGHTS=1,PD_OUTER_DOMAINS,PD_OUTER_RESERVED_A,PD_OUTER_RESERVED_B};
enum {PD_CONTENT_BUDGET=1,PD_CONTENT_FLAGS,PD_CONTENT_LANES,PD_CONTENT_NOTE_MODE,PD_CONTENT_BASS_MODE,PD_CONTENT_AMOUNT,PD_CONTENT_FORCE_KEY,PD_CONTENT_RESERVED,PD_CONTENT_ALL_BLOCKS,PD_CONTENT_BLOCK_RANGE,PD_CONTENT_DRUM_BASE=16};
#endif
enum {PD_VALUE=1,PD_COMPANION_LOCK=2,PD_PROTECTED_NOTE=4,PD_LEVEL=8,PD_SAMPLE=16,PD_ALIAS=32,PD_RANGE=64,PD_KEY=128,PD_NO_ALTERNATIVE=256,PD_PITCH_CONTEXT=512};
typedef struct {uint32_t control,detail;uint16_t domain,reason,pattern,block;} pd_event;
typedef struct {pd_event *rows;uint32_t offset,capacity,total,count[PD_REASONS];} pd_trace;
typedef char pd_event_size[(sizeof(pd_event)==16)?1:-1];
static void pd_emit(pd_trace *t,unsigned domain,unsigned control,unsigned reason,uint32_t detail,unsigned pattern,unsigned block){
 if(!t)return;unsigned index=t->total++;t->count[reason]++;
 if(t->rows&&index>=t->offset&&index-t->offset<t->capacity)t->rows[index-t->offset]=(pd_event){control,detail,(uint16_t)domain,(uint16_t)reason,(uint16_t)pattern,(uint16_t)block};
}
static int pd_valid(const pd_trace *t){return !t||(t->capacity<=PD_MAX_ROWS&&(!t->capacity||t->rows));}
