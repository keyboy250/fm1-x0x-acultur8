#include "../shared_crc32.h"
/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X project: the settings, the sound, the 32 patterns, the song and the motion lanes.
 *
 * The settings and the sound are one storage object each, as they are. The patterns, the song and
 * the lanes (~30 KB, mostly empty steps) are one stream packed with lz.c across the four objects
 * OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION (PROJ_STREAM). The first carries the raw length and a
 * CRC of the raw bytes, so a stream torn by a power cut between two objects, or one that does not
 * unpack, is never loaded as garbage: the objects' previous copies (storage.c keeps two) are tried
 * instead, which give the save before; only when no mix of copies checks out, the defaults. A save packs once to measure (nothing is
 * written if it would not fit: "MEMORY FULL") and once to write; an object whose bytes did not
 * change is not written again.
 *
 * Every object carries its format number. A project saved before the stream (format 1: 16
 * patterns of 32 steps in OBJ_PAT0/1, the song and 32-step lanes in OBJ_SONG/OBJ_MOTION) is
 * converted as it loads: its steps land on steps 1-32, its patterns on 1-16. */
#include "x0x.h"
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#include "../seq/live_euclidean_runtime.h"
#endif
#ifdef X0X_WEB
static int le_last_save_code;
#endif
#include "../dsp/drum909.h"            /* DR_SD (the sound's revisions) */
#include "../dsp/master.h"             /* MST_* (the sound's revisions) */
#include "../seq/long_pattern.h"
#include "../seq/step_timing.h"
/* Save/measure finish compression before readback. Load only decodes. Both
 * operations already own the synchronous project I/O reservation. */
typedef struct { long_bank_t patterns; step_timing_bank_t timing; } pattern_stage_t;
#define LZ_STAGING_TYPE pattern_stage_t
#include "lz.c"
#undef LZ_STAGING_TYPE
#define long_staged (lz_workspace.stage.patterns)
#define timing_staged (lz_workspace.stage.timing)
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_readback.h"
#endif

#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#define PERSIST_COLD POLY_COLD
#else
#define PERSIST_COLD
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
#if !defined(X0X_SCOPED_LOCKS_PROJECT) || !defined(X0X_WIDER_LOCK_STREAM_PROTOTYPE)
#error Wider reference requires the full format14/stream profile
#endif
#include "wide_lock_stream.inc"
#include "wide_project_reference.h"
static void wider_project_publish(const uint8_t *payload,unsigned bytes);
static int wider_project_matches(const uint8_t *payload,unsigned bytes);
static void wider_lock_memory_reset(void);
#ifdef X0X_WIDER_LOCK_UNDO
static uint32_t wider_lock_hash(uint32_t hash);
static int wider_plane_nonzero(void);
#ifdef X0X_HIERARCHY_UNDO
static int hierarchy_nonzero(void);
#ifdef X0X_EXTENDED_HIERARCHY
static int hierarchy_extended_nonzero(void);
#ifdef X0X_SPECIALISED_HIERARCHY
static int hierarchy_specialised_nonzero(void);
static int hierarchy_specialised_valid(void);
#endif
#endif
#endif
#endif
/* No physical owner has been assigned. Tests supply only abstract fake NOR.
 * A descriptor alone never authorizes a flash range or a live project load. */
#ifndef X0X_WIDER_PROJECT_BANK_LOAD
#define X0X_WIDER_PROJECT_BANK_LOAD(ref,payload) (-8)
#endif
#ifdef X0X_RESTORE_SEMANTIC_STAGE
static POLY_COLD int project_restore_payload_valid(const uint8_t *payload,unsigned expected_bytes){
 if(!payload||!wr_version(expected_bytes))return 0;
#ifdef X0X_HIERARCHY_PROJECT
#ifdef X0X_EXTENDED_HIERARCHY
 if(expected_bytes==WR_EXTENDED_PAYLOAD_BYTES&&!mx_wire_valid(payload+WR_PAYLOAD_BYTES,MX_WIRE_BYTES))return 0;
#ifdef X0X_SPECIALISED_HIERARCHY
 if(expected_bytes==WR_SPECIALISED_PAYLOAD_BYTES&&!sx_wire_valid(payload+WR_PAYLOAD_BYTES,SX_WIRE_BYTES))return 0;
#endif
#endif
 if(expected_bytes==WR_HIERARCHY_PAYLOAD_BYTES&&!mh_wire_valid(payload+WR_PAYLOAD_BYTES,MH_WIRE_BYTES))return 0;
#endif
 return 1;
}
#endif
static POLY_COLD int wider_project_stage(const uint8_t *wire,uint8_t *payload,unsigned expected_bytes){
 wt_meta reference;
 if(wr_decode((const wide_project_reference *)wire,&reference)!=WL_OK)return -8;
 if(reference.bytes!=expected_bytes)return -8;
 int rc=X0X_WIDER_PROJECT_BANK_LOAD(&reference,payload);if(rc)return rc;
#ifdef X0X_RESTORE_SEMANTIC_STAGE
 if(!project_restore_payload_valid(payload,expected_bytes))return -8;
#else
#ifdef X0X_HIERARCHY_PROJECT
#ifdef X0X_EXTENDED_HIERARCHY
 if(expected_bytes==WR_EXTENDED_PAYLOAD_BYTES&&!mx_wire_valid(payload+WR_PAYLOAD_BYTES,MX_WIRE_BYTES))return -8;
#ifdef X0X_SPECIALISED_HIERARCHY
 if(expected_bytes==WR_SPECIALISED_PAYLOAD_BYTES&&!sx_wire_valid(payload+WR_PAYLOAD_BYTES,SX_WIRE_BYTES))return -8;
#endif
#endif
 if(expected_bytes==WR_HIERARCHY_PAYLOAD_BYTES&&!mh_wire_valid(payload+WR_PAYLOAD_BYTES,MH_WIRE_BYTES))return -8;
#endif
#endif
 return 0;
}
static POLY_COLD int wider_project_present(const uint8_t *wire){
 unsigned value=0;for(unsigned i=0;i<WR_BYTES;i++)value|=wire[i];return value!=0;
}
#endif
project_t proj;
#include "long_pattern.inc"
#include "step_timing.inc"
#define LONG_STREAM_FLAG UINT32_C(0x80000000)

#define PROJ_STREAM 2u                  /* the format word of the packed objects */
#define PROJ_VARIANT_STREAM 3u
#define PROJ_ARRANGEMENT_STREAM 4u
#define PROJ_LANE_STREAM 5u
#define PROJ_RATE_STREAM 6u
#define PROJ_KICK_STREAM 7u
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#define PROJ_PERFORMANCE_STREAM 8u
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#define PROJ_SYNTH_STREAM 9u
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#define PROJ_FOLD_STREAM 10u
#ifdef X0X_ARP_PROTOTYPE
#define PROJ_ARP_STREAM 11u
#ifdef X0X_MODULATION_PROJECT
#define PROJ_MODULATION_STREAM 12u
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#define PROJ_CONSTRAINT_STREAM 13u
#ifdef X0X_SCOPED_LOCKS_PROJECT
#define PROJ_LOCK_STREAM 14u
#ifdef X0X_WIDER_PROJECT_REFERENCE
#define PROJ_WIDER_STREAM 15u
#ifdef X0X_HIERARCHY_PROJECT
#define PROJ_HIERARCHY_STREAM 16u
#ifdef X0X_EXTENDED_HIERARCHY
#define PROJ_EXTENDED_STREAM 17u
#ifdef X0X_SPECIALISED_HIERARCHY
#define PROJ_SPECIALISED_STREAM 18u
#define WIDER_FORMAT(f) ((f)==PROJ_WIDER_STREAM||(f)==PROJ_HIERARCHY_STREAM||(f)==PROJ_EXTENDED_STREAM||(f)==PROJ_SPECIALISED_STREAM)
#define WIDER_PAYLOAD_BYTES(f) ((f)==PROJ_SPECIALISED_STREAM?WR_SPECIALISED_PAYLOAD_BYTES:(f)==PROJ_EXTENDED_STREAM?WR_EXTENDED_PAYLOAD_BYTES:(f)==PROJ_HIERARCHY_STREAM?WR_HIERARCHY_PAYLOAD_BYTES:WR_PAYLOAD_BYTES)
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_SPECIALISED_STREAM)
#else
#define WIDER_FORMAT(f) ((f)==PROJ_WIDER_STREAM||(f)==PROJ_HIERARCHY_STREAM||(f)==PROJ_EXTENDED_STREAM)
#define WIDER_PAYLOAD_BYTES(f) ((f)==PROJ_EXTENDED_STREAM?WR_EXTENDED_PAYLOAD_BYTES:(f)==PROJ_HIERARCHY_STREAM?WR_HIERARCHY_PAYLOAD_BYTES:WR_PAYLOAD_BYTES)
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_EXTENDED_STREAM)
#endif
#else
#define WIDER_FORMAT(f) ((f)==PROJ_WIDER_STREAM||(f)==PROJ_HIERARCHY_STREAM)
#define WIDER_PAYLOAD_BYTES(f) ((f)==PROJ_HIERARCHY_STREAM?WR_HIERARCHY_PAYLOAD_BYTES:WR_PAYLOAD_BYTES)
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_HIERARCHY_STREAM)
#endif
#else
#define WIDER_FORMAT(f) ((f)==PROJ_WIDER_STREAM)
#define WIDER_PAYLOAD_BYTES(f) WR_PAYLOAD_BYTES
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_WIDER_STREAM)
#endif
#define PERFORMANCE_V6_FORMAT(f) ((f)>=PROJ_LOCK_STREAM)
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_LOCK_STREAM)
#define PERFORMANCE_V6_FORMAT(f) ((f)==PROJ_LOCK_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_CONSTRAINT_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_MODULATION_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_ARP_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_FOLD_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)==PROJ_PERFORMANCE_STREAM || (f)==PROJ_SYNTH_STREAM)
#endif
#define PERFORMANCE_LEGACY_BYTES __builtin_offsetof(project_t,synth)
#define PERFORMANCE_RAW_LEN (PERFORMANCE_LEGACY_BYTES+sizeof(performance_project))
#else
#define PERFORMANCE_FORMAT(f) ((f)==PROJ_PERFORMANCE_STREAM)
#define PERFORMANCE_RAW_LEN (sizeof proj)
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
#define PROJ_AUTO_STREAM 19u
#ifdef X0X_NAMED_GROUPS
#define PROJ_NAMED_STREAM 20u
#ifdef X0X_LE_NATIVE_STORAGE
#define PROJ_LE_STREAM 23u
#define LE_FORMAT(f) ((f)>=21u&&(f)<=PROJ_LE_STREAM)
#define PROJ_NAMED_CONTAINER(f) ((f)==PROJ_NAMED_STREAM||LE_FORMAT(f))
#else
#define PROJ_NAMED_CONTAINER(f) ((f)==PROJ_NAMED_STREAM)
#endif
#define PROJ_AUTO_CONTAINER(f) ((f)==PROJ_AUTO_STREAM||PROJ_NAMED_CONTAINER(f))
#else
#define PROJ_AUTO_CONTAINER(f) ((f)==PROJ_AUTO_STREAM)
#endif
#define AUTO_LEGACY_BYTES __builtin_offsetof(project_t,automatic)
#undef PERFORMANCE_FORMAT
#ifdef X0X_NAMED_GROUPS
#ifdef X0X_LE_NATIVE_STORAGE
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_LE_STREAM)
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_NAMED_STREAM)
#endif
#else
#define PERFORMANCE_FORMAT(f) ((f)>=PROJ_PERFORMANCE_STREAM && (f)<=PROJ_AUTO_STREAM)
#endif
/* Saved format19 carries full v6 synth state plus the explicit base format.
 * The base determines whether/how a wider bank is owned; never infer it from
 * whichever unrelated project happens to be live while staging a restore. */
#else
#define AUTO_LEGACY_BYTES (sizeof proj)
#endif
#define LANE_STAGE_OFF raw_off
#define LANE_FORMAT(f) ((f)==PROJ_LANE_STREAM || (f)==PROJ_RATE_STREAM || (f)==PROJ_KICK_STREAM || PERFORMANCE_FORMAT(f))
#define KICK_CONTAINER(f) ((f)==PROJ_KICK_STREAM || PERFORMANCE_FORMAT(f))
#else
#define LANE_FORMAT(f) ((f)==PROJ_LANE_STREAM || (f)==PROJ_RATE_STREAM || (f)==PROJ_KICK_STREAM)
#define KICK_CONTAINER(f) ((f)==PROJ_KICK_STREAM)
#define LANE_STAGE_OFF LANE_RAW_OFF
#endif
#define LANE_RAW_OFF __builtin_offsetof(project_t,sound)
#define LANE_RAW_LEN (__builtin_offsetof(project_t,kick)-LANE_RAW_OFF)
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#define KICK_RAW_LEN (__builtin_offsetof(project_t,synth)-LANE_RAW_OFF)
#else
#define KICK_RAW_LEN (__builtin_offsetof(project_t,performance)-LANE_RAW_OFF)
#endif
#else
#define KICK_RAW_LEN (sizeof(project_t)-LANE_RAW_OFF)
#endif
static const uint8_t STREAM_OBJ[] = {OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION};
#define NSTREAM ((int)sizeof STREAM_OBJ)
#define STREAM_HDR 16u                  /* in the first object: format, raw length, raw CRC, packed length */
#define STREAM_CAP (NSTREAM * (PLAT_STORE_MAX - 4u) - (STREAM_HDR - 4u))
#define RAW_OFF __builtin_offsetof(project_t, pat)
#define RAW_LEN (__builtin_offsetof(project_t,kick) - RAW_OFF)   /* the patterns and the arrangement, contiguous */
#define LEGACY_RAW_LEN (__builtin_offsetof(project_t, variant) - RAW_OFF)
#define SCHEMA1_RAW_LEN (LEGACY_RAW_LEN + 208u)
typedef char raw_fits[(RAW_LEN < 0xFFFFu) ? 1 : -1];
#ifdef X0X_SYNTH_FADE_PROTOTYPE
typedef char performance_raw_fits[(sizeof(project_t) < 0xFFFFu) ? 1 : -1];
#endif
typedef char raw_contiguous[(__builtin_offsetof(project_t, arr) == RAW_OFF + sizeof proj.pat) ? 1 : -1];
typedef char legacy_prefix_fixed[(__builtin_offsetof(project_t, variant) == 30944u && RAW_OFF == 1372u) ? 1 : -1];

static void arrange_defaults(void);
static uint32_t packed_len;             /* the last save's (or load's) packed stream, bytes */
static uint8_t rejected_save;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
static uint8_t performance_saved_format,performance_upgrade_ack;
#ifdef X0X_LE_NATIVE_STORAGE
static uint8_t le_loaded;
static unsigned le_stage_bytes(unsigned f){return f==PROJ_LE_STREAM?LE_BANK_BYTES:LE_FORMAT(f)?LE_LEGACY_BANK_BYTES:0;}
#else
#define le_stage_bytes(f) 0u
#endif
static uint32_t performance_ack_epoch,performance_ack_witness;
static PERSIST_COLD void performance_settings_snapshot(settings_t *set){
 *set=proj.set;for(int p=0;p<5;p++)set->midi_ch[p]=(uint8_t)(seq.ch[p]==SEQ_CH_OFF?17:seq.ch[p]+1);
 set->bpm_x10=(uint16_t)(seq.bpm*10.0f+0.5f);set->accent_q7=seq.accent_q7;set->clk_out=seq.send_clock;
 set->notes_out=(uint8_t)((proj.variant.arrangement.flags&ARR_NOTES_OUT)!=0);
}
PERSIST_COLD uint32_t project_performance_save_witness(void){
 settings_t set;performance_settings_snapshot(&set);uint32_t hash=2166136261u;
 for(unsigned i=0;i<sizeof set;i++)hash=(hash^((uint8_t *)&set)[i])*16777619u;
 for(unsigned i=sizeof set;i<sizeof proj;i++)hash=(hash^((uint8_t *)&proj)[i])*16777619u;
#ifdef X0X_WIDER_LOCK_UNDO
 hash=wider_lock_hash(hash);
#endif
#ifdef X0X_LE_NATIVE_STORAGE
 hash=le_runtime_hash(hash);
#endif
 return hash;
}
static PERSIST_COLD unsigned project_performance_base_format(void){
#ifdef X0X_SPECIALISED_HIERARCHY
 if(hierarchy_specialised_nonzero()||(wider_project_present(proj.wider_reference)&&proj.wider_reference[4]==4))return PROJ_SPECIALISED_STREAM;
#endif
#ifdef X0X_EXTENDED_HIERARCHY
 if(hierarchy_extended_nonzero()||(wider_project_present(proj.wider_reference)&&proj.wider_reference[4]==3))return PROJ_EXTENDED_STREAM;
#endif
#ifdef X0X_HIERARCHY_PROJECT
 if(hierarchy_nonzero()||(wider_project_present(proj.wider_reference)&&proj.wider_reference[4]==2))return PROJ_HIERARCHY_STREAM;
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
 if(wider_project_present(proj.wider_reference)
#ifdef X0X_WIDER_LOCK_UNDO
 ||wider_plane_nonzero()
#endif
 )return PROJ_WIDER_STREAM;
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 if(!sl_is_default(&proj.synth.locks))return PROJ_LOCK_STREAM;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 if(!nc_is_default(&proj.synth.constraints))return PROJ_CONSTRAINT_STREAM;
#endif
#ifdef X0X_MODULATION_PROJECT
 if(!mod_config_is_default(&proj.synth.modulation[0])||!mod_config_is_default(&proj.synth.modulation[1]))return PROJ_MODULATION_STREAM;
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
 if(!synth_arp_is_default(&proj.synth))return PROJ_ARP_STREAM;
#endif
 if(!synth_fold_is_default(&proj.synth))return PROJ_FOLD_STREAM;
#endif
 if(proj.synth.phase_a)return PROJ_SYNTH_STREAM;
#endif
 return PROJ_PERFORMANCE_STREAM;
}
PERSIST_COLD unsigned project_performance_target_format(void){
#ifdef X0X_LE_NATIVE_STORAGE
 if(le_runtime_revision()!=1||LE_FORMAT(performance_saved_format))return PROJ_LE_STREAM;
#endif
#ifdef X0X_NAMED_GROUPS
 if(!gn_is_default(&proj.group_names))return PROJ_NAMED_STREAM;
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 if(!auto_project_is_default(&proj.automatic))return PROJ_AUTO_STREAM;
#endif
 return project_performance_base_format();
}
PERSIST_COLD int project_performance_upgrade_needed(void){
 unsigned f=project_performance_target_format();
#ifdef X0X_SCOPED_LOCKS_PROJECT
 if(performance_saved_format)return performance_saved_format!=f;
#endif
 return f!=PROJ_PERFORMANCE_STREAM?performance_saved_format!=f:!performance_saved_format && !performance_project_is_default(&proj.performance);
}
PERSIST_COLD int project_performance_allow_save(uint32_t epoch,uint32_t witness){
 performance_readback rb;if(engine_performance_readback(&rb) || rb.epoch!=epoch || witness!=project_performance_save_witness() || rb.playing || seq.req_start || seq.req_cont || seq.req_stop || seq.transport_stage || rejected_save)return -10;
 performance_upgrade_ack=1;performance_ack_epoch=epoch;performance_ack_witness=witness;return 0;
}
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
static POLY_COLD uint32_t performance_pm_offset(uint32_t f){return PERFORMANCE_LEGACY_BYTES+(f==8?0:f==9?12:
#ifdef X0X_ARP_PROTOTYPE
 f==10?16:
#ifdef X0X_MODULATION_PROJECT
 f==11?28:
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 f==12?172:
#ifdef X0X_SCOPED_LOCKS_PROJECT
 f==13?184:
#endif
#endif
#endif
#endif
 sizeof(synth_project));}
static POLY_COLD void performance_pack(uint8_t *raw,uint32_t f){
#ifdef X0X_LE_NATIVE_STORAGE
 if(f==PROJ_LE_STREAM)(void)le_runtime_export(raw+sizeof proj,LE_BANK_BYTES);
#endif
#ifdef X0X_NAMED_GROUPS
 if(PROJ_NAMED_CONTAINER(f))memcpy(raw+__builtin_offsetof(project_t,group_names),&proj.group_names,sizeof proj.group_names);
#endif
 memcpy(raw,&proj,PERFORMANCE_LEGACY_BYTES);
 if(f!=8){unsigned bytes=performance_pm_offset(f)-PERFORMANCE_LEGACY_BYTES;memcpy(raw+PERFORMANCE_LEGACY_BYTES,&proj.synth,bytes);synth_project *v=(synth_project *)(raw+PERFORMANCE_LEGACY_BYTES);v->version=(uint16_t)(
#ifdef X0X_WIDER_PROJECT_REFERENCE
 (WIDER_FORMAT(f)
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 ||PROJ_AUTO_CONTAINER(f)
#endif
 )?6u:
#endif
 f-8u);v->bytes=(uint16_t)bytes;}
 memcpy(raw+performance_pm_offset(f),&proj.performance,sizeof proj.performance);
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 if(PROJ_AUTO_CONTAINER(f)){
  auto_break_project value=proj.automatic;unsigned base=project_performance_base_format();value.base_format=(uint8_t)(base<14?14:base);
  memcpy(raw+AUTO_LEGACY_BYTES,&value,sizeof value);
  memcpy(raw+__builtin_offsetof(project_t,wider_reference),proj.wider_reference,WR_BYTES);
 }
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
 if(WIDER_FORMAT(f))memcpy(raw+__builtin_offsetof(project_t,wider_reference),proj.wider_reference,WR_BYTES);
#endif
}
static POLY_COLD int performance_matches(const uint8_t *raw,uint32_t f){
#ifdef X0X_LE_NATIVE_STORAGE
 if(LE_FORMAT(f)&&!le_runtime_matches(raw+sizeof proj,le_stage_bytes(f)))return 0;
#endif
#ifdef X0X_NAMED_GROUPS
 if(PROJ_NAMED_CONTAINER(f) && memcmp(raw+__builtin_offsetof(project_t,group_names),&proj.group_names,sizeof proj.group_names))return 0;
#endif
 if(memcmp(raw,&proj,PERFORMANCE_LEGACY_BYTES)||memcmp(raw+performance_pm_offset(f),&proj.performance,sizeof proj.performance))return 0;
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 if(PROJ_AUTO_CONTAINER(f)){const auto_break_project *value=(const auto_break_project *)(raw+AUTO_LEGACY_BYTES);unsigned base=project_performance_base_format();
  if(!auto_project_valid(value)||value->base_format!=(base<14?14:base)||memcmp(&value->config,&proj.automatic.config,sizeof value->config)||memcmp(raw+__builtin_offsetof(project_t,wider_reference),proj.wider_reference,WR_BYTES))return 0;
 }
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
 if(WIDER_FORMAT(f) && memcmp(raw+__builtin_offsetof(project_t,wider_reference),proj.wider_reference,WR_BYTES))return 0;
#endif
 const synth_project *v=(const synth_project *)(raw+PERFORMANCE_LEGACY_BYTES);
 unsigned bytes=performance_pm_offset(f)-PERFORMANCE_LEGACY_BYTES;
 return !bytes || (v->magic==proj.synth.magic && v->version==(
#ifdef X0X_WIDER_PROJECT_REFERENCE
 (WIDER_FORMAT(f)
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 ||PROJ_AUTO_CONTAINER(f)
#endif
 )?6u:
#endif
 f-8u) && v->bytes==bytes && !memcmp((const uint8_t *)v+8,(const uint8_t *)&proj.synth+8,bytes-8u));
}
#endif
static PERSIST_COLD uint32_t performance_raw_len(uint32_t f){return
#ifdef X0X_LE_NATIVE_STORAGE
 LE_FORMAT(f)?sizeof proj+le_stage_bytes(f):
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 #ifdef X0X_NAMED_GROUPS
 f==PROJ_NAMED_STREAM?sizeof proj:f==PROJ_AUTO_STREAM?__builtin_offsetof(project_t,group_names):
#else
 f==PROJ_AUTO_STREAM?sizeof proj:
#endif
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
 f==PROJ_LOCK_STREAM?__builtin_offsetof(project_t,wider_reference):
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 f==PROJ_CONSTRAINT_STREAM?PERFORMANCE_LEGACY_BYTES+184u+sizeof(performance_project):
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 f==PROJ_MODULATION_STREAM?PERFORMANCE_LEGACY_BYTES+172u+sizeof(performance_project):
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
 f==PROJ_SYNTH_STREAM?PERFORMANCE_LEGACY_BYTES+12u+sizeof(performance_project):
#ifdef X0X_ARP_PROTOTYPE
 f==PROJ_FOLD_STREAM?PERFORMANCE_LEGACY_BYTES+16u+sizeof(performance_project):
#ifdef X0X_MODULATION_PROJECT
 f==PROJ_ARP_STREAM?PERFORMANCE_LEGACY_BYTES+28u+sizeof(performance_project):
#endif
#endif
#endif
 f==PROJ_PERFORMANCE_STREAM?PERFORMANCE_RAW_LEN:PERFORMANCE_FORMAT(f)?AUTO_LEGACY_BYTES:f==PROJ_STREAM?LEGACY_RAW_LEN:f==PROJ_VARIANT_STREAM?SCHEMA1_RAW_LEN:f==PROJ_KICK_STREAM?KICK_RAW_LEN:LANE_FORMAT(f)?LANE_RAW_LEN:RAW_LEN;}
#endif
#ifdef X0X_RESTORE_SEMANTIC_STAGE
/* Interpret stored wrapper metadata only from the staged candidate. */
static POLY_COLD unsigned project_content_format(const project_t *candidate,unsigned format){
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 if(PROJ_AUTO_CONTAINER(format))return auto_project_valid(&candidate->automatic)?candidate->automatic.base_format:0;
#endif
 return format;
}
static POLY_COLD unsigned project_content_bytes(const project_t *candidate,unsigned format){
 unsigned content=project_content_format(candidate,format);
 return WIDER_FORMAT(content)?WIDER_PAYLOAD_BYTES(content):0;
}
static POLY_COLD int project_portable_format(unsigned format){
 return WIDER_FORMAT(format)
#ifdef X0X_LEGACY_PROJECT_WRAPPER
 ||PROJ_AUTO_CONTAINER(format)
#endif
 ;
}
#endif
static PERSIST_COLD int kick_velocity_valid(const lane_t *L,const kick_settings_t *k){for(int i=0;i<NLANE;i++)if(L[i].used&&L[i].t==MOT_KICK_VELOCITY){if(!k->active||L[i].part!=1||L[i].v||L[i].i||L[i].rsv||L[i].pat>=NPAT)return 0;for(int j=0;j<NSTEPS;j++)if(L[i].val[j]!=MOT_NONE&&(L[i].val[j]<1||L[i].val[j]>3))return 0;for(int j=0;j<i;j++)if(L[j].used&&L[j].t==MOT_KICK_VELOCITY&&L[j].pat==L[i].pat)return 0;}return 1;}
static PERSIST_COLD int phase_saved_valid(const variant_settings_t *v,const song_t *song)
{return v->schema!=6u || (song->rsv[1]&128u)!=0;}
static PERSIST_COLD int arrangement_song_valid(const song_t *song)
{
    int b, p;
    if (song->len > NSONG) return 0;
    for (b = 0; b < NSONG; b++) for (p = 0; p < NTRACKS; p++)
        if (song->bar[b].pat[p] >= NPAT) return 0;
    return 1;
}
int project_write_protected(void) { return rejected_save != 0; }
void project_discard_rejected(void) { rejected_save = 0; }

void project_defaults_into(project_t *destination)
{
    int i;
    destination->set.magic = PROJ_MAGIC;
    destination->set.format = PROJ_FORMAT;
    destination->set.palette = 1;                /* amber */
    destination->set.keyled = 1;
    destination->set.keysound = 0;
    destination->set.autosave_off = 0;
    destination->set.clk_out = 1;
    destination->set.notes_out = 0;
    destination->set.bpm_x10 = 1250;
    destination->set.accent_q7 = 88;
    destination->set.stereo = PROJ_STEREO;
    destination->set.snd_rev = PROJ_SND_REV;
#ifdef X0X_WIDER_PROJECT_REFERENCE
    memset(destination->wider_reference,0,sizeof destination->wider_reference);
#endif
    engine_sound_defaults(&destination->sound);
    variant_defaults(&destination->variant);
    kick_settings_defaults(&destination->kick);
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    performance_project_defaults(&destination->performance);
#ifdef X0X_NAMED_GROUPS
    gn_defaults(&destination->group_names);
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
    auto_project_defaults(&destination->automatic);
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    synth_project_defaults(&destination->synth);
#endif
#endif
    memset(&destination->arr,0,sizeof destination->arr);
    /* the 303 lines start empty, like the drums: OCT+ on TB-3PO (or keyboard mode) writes one */
    for (i = 0; i < NPAT; i++)
        pattern_init(&destination->pat[i], 0x3B0u + (uint32_t)i * 977u, 0x5A1u + (uint32_t)i * 613u);
}

void project_defaults(void)
{
    memset(&long_bank,0,sizeof long_bank);
    memset(&step_timing_bank,0,sizeof step_timing_bank);
    step_timing_count=0;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    performance_saved_format=0;performance_upgrade_ack=0;
#endif
    cc_actions_reset();
    /* A reserved project swap retains explicit Start/Continue received during
     * its hold. Unreserved defaults retire the old session and run intent. */
    if(!seq.transport_hold)seq_transport_retire(&seq);
    engine_notes_clear();
    project_defaults_into(&proj);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    le_runtime_defaults();
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
    wider_lock_memory_reset();
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    engine_pad_constraints_reset();
#endif
}

/* how full the stream's room is, in % (GLO > ABOUT) */
int project_mem_pct(void) { return (int)((packed_len * 100u + STREAM_CAP - 1u) / STREAM_CAP); }

static uint32_t checkpoint_hash;
static uint8_t checkpoint_verified;
uint32_t project_fingerprint(void)
{
    const uint8_t *p=(const uint8_t *)&proj;uint32_t h=2166136261u,i;
    for(i=0;i<sizeof proj;i++)h=(h^p[i])*16777619u;
    p=(const uint8_t *)&long_bank;
    for(i=0;i<sizeof long_bank;i++)if(p[i])h=(h^p[i]^i)*16777619u;
    p=(const uint8_t *)&step_timing_bank;
    for(i=0;i<sizeof step_timing_bank;i++)if(p[i])h=(h^p[i]^(i+sizeof long_bank))*16777619u;
#ifdef X0X_WIDER_LOCK_UNDO
    h=wider_lock_hash(h);
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    h=le_runtime_hash(h);
#endif
    return h;
}
int project_checkpoint_matches(void){return checkpoint_verified && checkpoint_hash==project_fingerprint();}

/* object payload: format word + body */
#ifdef X0X_CANVAS_PROJECT_IO
static uint8_t *project_io_storage;
static uint8_t *project_io_scratch(void);
static int project_io_ready(void){
    project_io_storage=project_io_scratch();
    return project_io_storage!=0;
}
#define io_buf (*(uint8_t (*)[PLAT_STORE_MAX])project_io_storage)
#else
static uint8_t io_buf[PLAT_STORE_MAX] __attribute__((aligned(4)));
#define project_io_ready() 1
#endif

/* what each object last held on the flash (a hash of its payload), so a save writes only the
 * objects that changed: an autosave usually erases one or two sectors, not six */
static uint32_t stored_hash[OBJ_MOTION+1];
static uint8_t stored_known[OBJ_MOTION+1];
static POLY_COLD uint32_t hash_of(const uint8_t *p, uint32_t n)        /* FNV-1a */
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static POLY_COLD uint32_t crc32_of(const uint8_t *p, uint32_t n)       /* zlib CRC-32, 4 bits per step */
{return x0x_crc32_continue(0,p,n);}

/* the object is the n bytes of io_buf, format word included; written only if they changed */
static POLY_COLD int save_buf(uint32_t obj, uint32_t n)
{
    uint32_t h = hash_of(io_buf, n);
    int rc;
    if (stored_known[obj] && stored_hash[obj] == h)
        return 0;                                    /* the flash already holds exactly this */
#ifdef X0X_EMPTY_TAIL_PRESERVATION
    /* Probe one byte past an empty record: storage loads truncate to max.
     * Only an exact current match may keep the previous A/B copy intact. */
    typedef char tail_probe_fits[(PLAT_STORE_MAX >= 9u) ? 1 : -1];
    uint8_t *current = io_buf + PLAT_STORE_MAX - 5u;
    rc = 0;
    if (n != 4u || plat_store_load(obj, current, 5u) != 4 || memcmp(current, io_buf, 4u))
#endif
    rc = plat_store_save(obj, io_buf, n);
    stored_known[obj] = rc == 0;
    stored_hash[obj] = h;
    return rc;
}

#ifdef X0X_EMPTY_TAIL_PRESERVATION
/* Share validation/copy/cache handling; shorter settings retain trailing defaults. */
static POLY_COLD int load_payload(uint32_t obj, void *dst, uint32_t len, uint32_t minimum)
{
    int n = plat_store_load(obj, io_buf, sizeof io_buf);
    if (n < 0 || (uint32_t)n < minimum + 4u || (uint32_t)n > len + 4u ||
        get32(io_buf) != PROJ_FORMAT)
        return -1;
#ifdef X0X_STAGED_LEGACY_LOAD
    if(dst)
#endif
    memcpy(dst, io_buf + 4u, (uint32_t)n - 4u);
    if ((uint32_t)n == len + 4u) {
        stored_known[obj] = 1;
        stored_hash[obj] = hash_of(io_buf, (uint32_t)n);
    }
    return 0;
}
static POLY_COLD int load_obj(uint32_t obj, void *dst, uint32_t len)
{
    return load_payload(obj, dst, len, len);
}
static POLY_COLD int load_settings(settings_t *dst)
{
    return load_payload(OBJ_SET, dst, sizeof *dst, 16u);
}
#else
static POLY_COLD int load_obj(uint32_t obj, void *dst, uint32_t len)
{
    int n = plat_store_load(obj, io_buf, sizeof io_buf);
    uint32_t i;
    if (n < 0 || (uint32_t)n != len + 4u || get32(io_buf) != PROJ_FORMAT)
        return -1;
    for (i = 0; i < len; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    stored_known[obj] = 1;
    stored_hash[obj] = hash_of(io_buf, len + 4u);
    return 0;
}

/* the settings may have grown since they were saved: a shorter payload of this format loads into
 * the front of dst, and the rest keeps what dst held (zeros: the new settings' defaults) */
static POLY_COLD int load_settings(settings_t *dst)
{
    int n = plat_store_load(OBJ_SET, io_buf, sizeof io_buf);
    uint32_t i;
    if (n < 20 || (uint32_t)n > sizeof *dst + 4u || io_buf[0] != (uint8_t)PROJ_FORMAT || io_buf[1] || io_buf[2] || io_buf[3])
        return -1;
    for (i = 0; i + 4u < (uint32_t)n; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    if ((uint32_t)n == sizeof *dst + 4u) {           /* exactly what a save of these settings writes */
        stored_known[OBJ_SET] = 1;
        stored_hash[OBJ_SET] = hash_of(io_buf, (uint32_t)n);
    }
    return 0;
}

#endif

static POLY_COLD int save_obj(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t i;
    if (len + 4u > sizeof io_buf)
        return -1;
    put32(io_buf, PROJ_FORMAT);
    for (i = 0; i < len; i++)
        io_buf[4u + i] = ((const uint8_t *)src)[i];
    return save_buf(obj, len + 4u);
}

typedef char sound_fits[(sizeof(sound_t) + 4u <= PLAT_STORE_MAX) ? 1 : -1];

static void arrange_defaults(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&proj.arr;
    for (i = 0; i < sizeof proj.arr; i++)
        z[i] = 0;
}

/* ---- the packed stream ---------------------------------------------------------------------- */

/* the writer: fills io_buf after the object's header and writes it when full (measure: counts only) */
typedef struct {
    int measure, k, err;
    uint32_t fill, total, format;
} st_out_t;

static int st_flush(st_out_t *o)
{
    int rc = save_buf(STREAM_OBJ[o->k], o->fill);
    o->k++;
    o->fill = 4u;
    put32(io_buf, o->format);
    return rc;
}

static POLY_COLD int st_put(void *ctx, const uint8_t *p, uint32_t n)
{
    st_out_t *o = ctx;
    o->total += n;
    if (o->measure)
        return o->total > STREAM_CAP ? -1 : 0;
    while (n) {
        if (o->fill == PLAT_STORE_MAX) {
            if (o->k + 1 >= NSTREAM || st_flush(o)) {
                o->err = 1;
                return -1;
            }
        }
        io_buf[o->fill++] = *p++;
        n--;
    }
    return 0;
}

#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static int long_present(void)
{
    if(step_timing_count)return 1;
    const uint8_t *bytes=(const uint8_t *)&long_bank;
    for(unsigned i=0;i<sizeof long_bank;i++)if(bytes[i])return 1;
    return 0;
}

static int long_pack(lz_sink_t *sink)
{
    const uint8_t *raw=(const uint8_t *)&long_bank;
    uint8_t stamp[4];
    put32(stamp,crc32_of(raw,sizeof long_bank));
    if(sink->put(sink->ctx,stamp,sizeof stamp)||lz_compress(raw,sizeof long_bank,sink))return -1;
    if(!step_timing_count)return 0;
    raw=(const uint8_t *)&step_timing_bank;
    put32(stamp,crc32_of(raw,sizeof step_timing_bank));
    return sink->put(sink->ctx,stamp,sizeof stamp)||lz_compress(raw,sizeof step_timing_bank,sink);
}

static POLY_COLD int stream_measure_at(const uint8_t *raw,uint32_t raw_len,uint32_t *packed)
#else
static POLY_COLD int stream_measure(uint32_t raw_len, uint32_t raw_off,uint32_t *packed)
#endif
{
    st_out_t o = {1, 0, 0, 0, 0, 0};
    lz_sink_t sink = {st_put, &o};
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    if (lz_compress(raw, raw_len, &sink) || (long_present() && long_pack(&sink))) return -7;
#else
    if (lz_compress((const uint8_t *)&proj + raw_off, raw_len, &sink)) return -7;
#endif
    *packed = o.total;
    return 0;
}

#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static POLY_COLD int save_stream_at(const uint8_t *raw,uint32_t raw_len,uint32_t format,uint32_t measured)
{
#else
static POLY_COLD int save_stream(uint32_t raw_len, uint32_t raw_off,uint32_t format, uint32_t measured)
{
    const uint8_t *raw = (const uint8_t *)&proj + raw_off;
#endif
    int extended=long_present();
    if(extended)format|=LONG_STREAM_FLAG;
    uint32_t crc = crc32_of(raw, raw_len);
    st_out_t o = {0, 0, 0, STREAM_HDR, 0, format};
    lz_sink_t sink = {st_put, &o};
    packed_len = measured;                            /* preflight already ran before any object write */
    put32(io_buf, format);
    put32(io_buf + 4, raw_len);
    put32(io_buf + 8, crc);
    put32(io_buf + 12, packed_len);
    if (lz_compress(raw, raw_len, &sink) || (extended && long_pack(&sink)) || o.err || st_flush(&o))
        return -3;
    while (o.k < NSTREAM)                             /* the objects past the stream: empty */
        if (st_flush(&o))
            return -3;
    return 0;
}

#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#define stream_measure(n,o,p) stream_measure_at((const uint8_t *)&proj+(o),(n),(p))
#define save_stream(n,o,f,m) save_stream_at((const uint8_t *)&proj+(o),(n),(f),(m))
#endif
/* the reader: the objects in turn, from io_buf */
typedef struct {
    int k, n;
    uint32_t pos, left, format, prev;
} st_in_t;

static POLY_COLD int stream_obj_load(int k, uint32_t prev)      /* object k of the stream into io_buf, its copy per prev */
{
    return (prev >> k) & 1u ? plat_store_load_prev(STREAM_OBJ[k], io_buf, sizeof io_buf)
                            : plat_store_load(STREAM_OBJ[k], io_buf, sizeof io_buf);
}

static POLY_COLD int st_get(void *ctx)
{
    st_in_t *s = ctx;
    if (!s->left)
        return -1;
    while (s->pos >= (uint32_t)s->n) {
        if (++s->k >= NSTREAM)
            return -1;
        s->n = stream_obj_load(s->k, s->prev);
        if (s->n < 4 || get32(io_buf) != s->format)
            return -1;
        stored_known[STREAM_OBJ[s->k]] = !((s->prev >> s->k) & 1u);   /* a previous copy: written again next save */
        stored_hash[STREAM_OBJ[s->k]] = hash_of(io_buf, (uint32_t)s->n);
        s->pos = 4u;
    }
    s->left--;
    return io_buf[s->pos++];
}

/* Decode into borrowed staging memory: live project bytes are untouched until fully validated. */
static POLY_COLD int load_stream(int n, uint32_t format, uint8_t *raw, uint32_t raw_len, uint32_t prev)
{
    uint32_t crc = get32(io_buf + 8), plen = get32(io_buf + 12);
    const uint32_t wire_format=get32(io_buf);
    st_in_t s = {0, n, STREAM_HDR, plen, wire_format, prev};
    if((wire_format&~LONG_STREAM_FLAG)!=format)return -1;
    lz_src_t src = {st_get, &s};
    if (n < (int)STREAM_HDR || get32(io_buf + 4) != raw_len || !plen || plen > STREAM_CAP)
        return -1;
    stored_known[STREAM_OBJ[0]] = !(prev & 1u);
    stored_hash[STREAM_OBJ[0]] = hash_of(io_buf, (uint32_t)n);
    if (lz_decompress(&src, raw, raw_len) || crc32_of(raw, raw_len) != crc)return -1;
    memset(&timing_staged,0,sizeof timing_staged);
    if(wire_format&LONG_STREAM_FLAG){
        uint8_t check[4];
        for(unsigned j=0;j<sizeof check;j++){int b=st_get(&s);if(b<0)return -1;check[j]=(uint8_t)b;}
        if(lz_decompress(&src,(uint8_t *)&long_staged,sizeof long_staged) ||
           get32(check)!=crc32_of((const uint8_t *)&long_staged,sizeof long_staged) ||
           !long_bank_valid(&long_staged))return -1;
        if(s.left){
            for(unsigned j=0;j<sizeof check;j++){int b=st_get(&s);if(b<0)return -1;check[j]=(uint8_t)b;}
            if(lz_decompress(&src,(uint8_t *)&timing_staged,sizeof timing_staged) ||
               get32(check)!=crc32_of((const uint8_t *)&timing_staged,sizeof timing_staged) ||
               !step_timing_valid(&timing_staged))return -1;
        }
    }else memset(&long_staged,0,sizeof long_staged);
    if(s.left)return -1;
    packed_len = plen;
    return 0;
}

/* Recover only streams of the recognized format into scratch; live bytes stay untouched.
 * For lane formats the sound object must match the CRC-protected sound in the stream. */
static POLY_COLD int load_stream_recover(uint32_t format, uint8_t *raw, uint32_t raw_len)
{
    uint32_t prev, count;
    int n;
    for (count=0; count<=NSTREAM; count++) for(prev=0;prev<(1u<<NSTREAM);prev++) {
        if((uint32_t)__builtin_popcount(prev)!=count)continue;
        n=stream_obj_load(0,prev);
        if(n<4 || (get32(io_buf)&~LONG_STREAM_FLAG)!=format || load_stream(n,format,raw,raw_len,prev))continue;
        if(LANE_FORMAT(format)
#ifdef X0X_SYNTH_FADE_PROTOTYPE
           && !PERFORMANCE_FORMAT(format)
#endif
        ) {
            uint32_t copy,k; int matched=0;
            for(copy=0;copy<2 && !matched;copy++) {
                n=copy ? plat_store_load_prev(OBJ_SOUND,io_buf,sizeof io_buf) : plat_store_load(OBJ_SOUND,io_buf,sizeof io_buf);
                if(n!=(int)sizeof(sound_t)+4 || get32(io_buf)!=PROJ_FORMAT)continue;
                for(k=0;k<sizeof(sound_t) && io_buf[k+4]==raw[k];k++);
                if(k==sizeof(sound_t)){matched=1;if(copy)project_flash_changed();}
            }
            if(!matched)continue;
        }
        if(prev)project_flash_changed();
        return 0;
    }
    return -1;
}

/* ---- format 1: 16 patterns of 32 steps, 32-step lanes ---------------------------------------- */

#define NSTEPS1 32
#define NPAT1 16
typedef struct {
    uint32_t hit[NDRUM];
    uint32_t accent;
    uint8_t len, rate, rsv[2];
} dpart1_t;
typedef struct {
    bstep_t step[NSTEPS1];
    uint8_t len, rate, dir, transpose;
    tb3po_cfg_t gen;
} bpart1_t;
typedef struct {
    uint32_t steps;
    uint8_t set[BRK_NSET];
    uint8_t slot_a, slot_b, rsv[2];
} brkpart1_t;
typedef struct {
    dpart1_t drum[NKIT];
    bpart1_t bass[NBASS];
    brkpart1_t brk;
    uint8_t swing, rsv[3];
} pattern1_t;
typedef struct {
    uint8_t used, gen, pat, part, t, v, i, rsv;
    uint8_t val[NSTEPS1];
} lane1_t;
#define ARR1_LEN (sizeof(song_t) + NLANE * sizeof(lane1_t))
#define ARR1_A (PLAT_STORE_MAX - 4u)                 /* format 1's arrangement bytes in OBJ_SONG; the rest in OBJ_MOTION */
typedef char arr1_room[(ARR1_LEN <= sizeof(arrange_t)) ? 1 : -1];   /* it unpacks in proj.arr */

static POLY_COLD void pattern_from1(pattern_t *p, const pattern1_t *o)
{
    int k, s, v;
    for (k = 0; k < NKIT; k++) {
        for (v = 0; v < NDRUM; v++)
            p->drum[k].hit[v][0] = o->drum[k].hit[v];
        p->drum[k].accent[0] = o->drum[k].accent;
        p->drum[k].len = o->drum[k].len;
        p->drum[k].rate = o->drum[k].rate;
    }
    for (k = 0; k < NBASS; k++) {
        for (s = 0; s < NSTEPS1; s++)
            p->bass[k].step[s] = o->bass[k].step[s];
        p->bass[k].len = o->bass[k].len;
        p->bass[k].rate = o->bass[k].rate;
        p->bass[k].dir = o->bass[k].dir;
        p->bass[k].transpose = o->bass[k].transpose;
        p->bass[k].gen = o->bass[k].gen;
    }
    p->brk.steps = o->brk.steps;
    for (k = 0; k < BRK_NSET; k++)
        p->brk.set[k] = o->brk.set[k];
    p->brk.slot_a = o->brk.slot_a;
    p->brk.slot_b = o->brk.slot_b;
    p->swing = o->swing;
}

/* OBJ_PAT0 + OBJ_PAT1, format 1 (eight patterns each) onto patterns 1-16 (the defaults are in place) */
#ifdef X0X_STAGED_LEGACY_LOAD
static POLY_COLD int load_patterns1(project_t *destination)
{
    int h, i;
    for (h = 0; h < 2; h++) {
        int n = plat_store_load(h ? OBJ_PAT1 : OBJ_PAT0, io_buf, sizeof io_buf);
        if (n != (int)(8u * sizeof(pattern1_t) + 4u) || get32(io_buf) != PROJ_FORMAT)
            return -1;
        for (i = 0; i < 8; i++) {
            pattern1_t o;
            uint32_t b;
            for (b = 0; b < sizeof o; b++)
                ((uint8_t *)&o)[b] = io_buf[4u + (uint32_t)i * sizeof o + b];
            pattern_from1(&destination->pat[h * 8 + i], &o);
        }
    }
    return 0;
}
#else
static POLY_COLD int load_patterns1(void)
{
    int h, i;
    for (h = 0; h < 2; h++) {
        int n = plat_store_load(h ? OBJ_PAT1 : OBJ_PAT0, io_buf, sizeof io_buf);
        if (n != (int)(8u * sizeof(pattern1_t) + 4u) || get32(io_buf) != PROJ_FORMAT)
            return -1;
        for (i = 0; i < 8; i++) {
            pattern1_t o;
            uint32_t b;
            for (b = 0; b < sizeof o; b++)
                ((uint8_t *)&o)[b] = io_buf[4u + (uint32_t)i * sizeof o + b];
            pattern_from1(&proj.pat[h * 8 + i], &o);
        }
    }
    return 0;
}
#endif

/* OBJ_SONG + OBJ_MOTION, format 1: the song as it is, the lanes widened to 64 steps (in place, last
 * first: lane k's new place never reaches below its old one) */
#ifdef X0X_STAGED_LEGACY_LOAD
static POLY_COLD int load_arrange1(project_t *destination)
{
    uint8_t *a = (uint8_t *)&destination->arr;
    int k, i;
    if (load_obj(OBJ_SONG, a, ARR1_A) || load_obj(OBJ_MOTION, a + ARR1_A, ARR1_LEN - ARR1_A))
        return -1;
    for (k = NLANE - 1; k >= 0; k--) {
        lane1_t o;
        lane_t *l = &destination->arr.lane[k];
        uint32_t b;
        for (b = 0; b < sizeof o; b++)
            ((uint8_t *)&o)[b] = a[sizeof(song_t) + (uint32_t)k * sizeof o + b];
        l->used = o.used;
        l->gen = o.gen;
        l->pat = o.pat;
        l->part = o.part;
        l->t = o.t;
        l->v = o.v;
        l->i = o.i;
        l->rsv = 0;
        for (i = 0; i < NSTEPS; i++)
            l->val[i] = i < NSTEPS1 ? o.val[i] : MOT_NONE;
    }
    stored_known[OBJ_SONG] = stored_known[OBJ_MOTION] = 0;   /* the next save writes the stream */
    return 0;
}
#else
static POLY_COLD int load_arrange1(void)
{
    uint8_t *a = (uint8_t *)&proj.arr;
    int k, i;
    if (load_obj(OBJ_SONG, a, ARR1_A) || load_obj(OBJ_MOTION, a + ARR1_A, ARR1_LEN - ARR1_A))
        return -1;
    for (k = NLANE - 1; k >= 0; k--) {
        lane1_t o;
        lane_t *l = &proj.arr.lane[k];
        uint32_t b;
        for (b = 0; b < sizeof o; b++)
            ((uint8_t *)&o)[b] = a[sizeof(song_t) + (uint32_t)k * sizeof o + b];
        l->used = o.used;
        l->gen = o.gen;
        l->pat = o.pat;
        l->part = o.part;
        l->t = o.t;
        l->v = o.v;
        l->i = o.i;
        l->rsv = 0;
        for (i = 0; i < NSTEPS; i++)
            l->val[i] = i < NSTEPS1 ? o.val[i] : MOT_NONE;
    }
    stored_known[OBJ_SONG] = stored_known[OBJ_MOTION] = 0;   /* the next save writes the stream */
    return 0;
}
#endif

/* ---- load, save ----------------------------------------------------------------------------- */

/* the 909 SD gained DECAY at pot 3: what was 3.. (LEVEL, DRIVE, DIST, REV, DLY, PAN) moves up one,
 * the knobs' motion with it, and DECAY takes its default (9W9's 340 ms) */
#ifdef X0X_STAGED_LEGACY_LOAD
static POLY_COLD void sound_rev1(project_t *destination)
{
    uint8_t *sd = destination->sound.v[T_909][DR_SD];
    int i, n = engine_nparams(T_909, DR_SD);
    for (i = n - 1; i > 3; i--)
        sd[i] = sd[i - 1];
    sd[3] = xp_default(engine_param(T_909, DR_SD, 3));
    for (i = 0; i < NLANE; i++) {
        lane_t *l = &destination->arr.lane[i];
        if (l->used && l->t == T_909 && l->v == DR_SD && l->i >= 3)
            l->i++;
    }
}
#else
static POLY_COLD void sound_rev1(void)
{
    uint8_t *sd = proj.sound.v[T_909][DR_SD];
    int i, n = engine_nparams(T_909, DR_SD);
    for (i = n - 1; i > 3; i--)
        sd[i] = sd[i - 1];
    sd[3] = xp_default(engine_param(T_909, DR_SD, 3));
    for (i = 0; i < NLANE; i++) {
        lane_t *l = &proj.arr.lane[i];
        if (l->used && l->t == T_909 && l->v == DR_SD && l->i >= 3)
            l->i++;
    }
}
#endif

/* the master's one-knob COMP and FILTER and the delay's TAPE arrived: each set to its nearest to what
 * the details say (the details themselves stay, and are applied after: the sound is as it was) */
#ifdef X0X_STAGED_LEGACY_LOAD
static POLY_COLD void sound_rev2(project_t *destination)
{
    uint8_t *m = destination->sound.v[T_MST][0];
    int th = m[MST_THRESH], cut = m[MST_CUTOFF];
    float thr = (float)th * (48.0f / 127.0f) - 48.0f, x = (-thr - 4.0f) / 28.0f;
    m[MST_COMP1] = (uint8_t)(!m[MST_RATIO] ? 0 : x <= 0.0f ? 1 : x >= 1.0f ? 127 : (int)(x * 127.0f + 0.5f));
    m[MST_DJF] = (uint8_t)(m[MST_MODE] == 0 ? 64 : m[MST_MODE] == 3 ? 69 + cut * 58 / 120
                           : (cut < 8 ? 0 : (cut - 8) * 59 / 119));
    destination->sound.v[T_FX][1][0] = (uint8_t)(destination->sound.v[T_FX][0][FX_DL_TYPE] ? 16 + destination->sound.v[T_FX][0][FX_DL_WEAR] * 111 / 127 : 0);
}
#else
static POLY_COLD void sound_rev2(void)
{
    uint8_t *m = proj.sound.v[T_MST][0];
    int th = m[MST_THRESH], cut = m[MST_CUTOFF];
    float thr = (float)th * (48.0f / 127.0f) - 48.0f, x = (-thr - 4.0f) / 28.0f;
    m[MST_COMP1] = (uint8_t)(!m[MST_RATIO] ? 0 : x <= 0.0f ? 1 : x >= 1.0f ? 127 : (int)(x * 127.0f + 0.5f));
    m[MST_DJF] = (uint8_t)(m[MST_MODE] == 0 ? 64 : m[MST_MODE] == 3 ? 69 + cut * 58 / 120
                           : (cut < 8 ? 0 : (cut - 8) * 59 / 119));
    proj.sound.v[T_FX][1][0] = (uint8_t)(proj.sound.v[T_FX][0][FX_DL_TYPE] ? 16 + proj.sound.v[T_FX][0][FX_DL_WEAR] * 111 / 127 : 0);
}
#endif

/* a BD gained REV and DLY before its PAN (909: 8 -> 10, 808: 7 -> 9): the pan and its motion move, the sends start
 * at none (as the kick had) */
#ifdef X0X_STAGED_LEGACY_LOAD
static void sound_bd_sends(project_t *destination, int t, int pan)            /* (rev 3: the 909's at 8; rev 4: the 808's at 7) */
{
    uint8_t *bd = destination->sound.v[t][0];
    int i;
    bd[pan + 2] = bd[pan];
    bd[pan] = bd[pan + 1] = 0;
    /* Arrangement is decoded later in the legacy ordering. */
}
#else
static void sound_bd_sends(int t, int pan)            /* (rev 3: the 909's at 8; rev 4: the 808's at 7) */
{
    uint8_t *bd = proj.sound.v[t][0];
    int i;
    bd[pan + 2] = bd[pan];
    bd[pan] = bd[pan + 1] = 0;
    for (i = 0; i < NLANE; i++) {
        lane_t *l = &proj.arr.lane[i];
        if (l->used && l->t == t && l->v == 0 && l->i == pan)
            l->i = (uint8_t)(pan + 2);
    }
}
#endif

static void patterns_defaults(void)
{
    int i;
    for (i = 0; i < NPAT; i++)
        pattern_init(&proj.pat[i], 0x3B0u + (uint32_t)i * 977u, 0x5A1u + (uint32_t)i * 613u);
}

void project_flash_changed(void)
{
    memset(stored_known,0,sizeof stored_known);
    checkpoint_verified=0;
}

/* Packed streams are validated in synchronized canvas scratch before changing the live project. */
#ifdef X0X_STAGED_LEGACY_LOAD
#if !defined(X0X_CANVAS_PROJECT_IO) || !defined(X0X_WIDER_PROJECT_REFERENCE) || !defined(X0X_ARP_PROTOTYPE)
#error Staged legacy loading requires the full canvas/wider/synth owner profile
#endif
typedef char staged_legacy_and_io_fit[(sizeof(project_t) + WR_STAGE_BYTES + PLAT_STORE_MAX <= sizeof cv_px) ? 1 : -1];
static POLY_COLD void project_load_publish_begin(void)
{
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    engine_performance_invalidate();
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
    engine_fold_reset();
#endif
#ifdef X0X_ARP_PROTOTYPE
    engine_arp_reset();
#endif
    cc_actions_reset();
}
#endif

#ifdef X0X_RESTORE_SEMANTIC_STAGE
static POLY_COLD int project_lane_semantics(const uint8_t *stage,uint32_t format,uint32_t raw_off){
 const variant_settings_t *v=(const variant_settings_t *)(stage+__builtin_offsetof(project_t,variant)-LANE_STAGE_OFF);
 return !(!variant_valid(v) ||
                (KICK_CONTAINER(format)?(!kick_settings_valid((const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF)) || (format==PROJ_KICK_STREAM && !((const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF))->active) || !kick_velocity_valid((const lane_t *)(stage+__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,lane)-LANE_STAGE_OFF),(const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF))):!(v->arrangement.flags&POLY_FLAG)) ||
                ((v->arrangement.flags&POLY_FLAG) && !poly_valid((const pattern_t *)(stage+__builtin_offsetof(project_t,pat)-LANE_STAGE_OFF),stage+__builtin_offsetof(project_t,sound)-LANE_STAGE_OFF)) ||
                (!KICK_CONTAINER(format) && poly_expanded(stage)!=(format==PROJ_RATE_STREAM)) ||
                (!arrangement_song_valid((const song_t *)(stage+__builtin_offsetof(project_t,arr)-LANE_STAGE_OFF)) || !phase_saved_valid(v,(const song_t *)(stage+__builtin_offsetof(project_t,arr)-LANE_STAGE_OFF))));
}
#include "restore_semantic_stage.inc"
#endif

static POLY_COLD int project_load_impl(void)
{
    int bad = 0, i, sound_ok, n;
    uint32_t format = 0, raw_len = 0, loaded_packed = 0,raw_off=RAW_OFF;
    uint8_t *stage = 0;
#ifdef X0X_STAGED_LEGACY_LOAD
    uint8_t *stage_base = 0;
#endif
    settings_t set;
    if (!engine_queue_space()) return -9;
    n = plat_store_load(OBJ_PAT0, io_buf, sizeof io_buf);
    if(n<0)n=plat_store_load_prev(OBJ_PAT0,io_buf,sizeof io_buf);
    if (n >= 4) format = get32(io_buf)&~LONG_STREAM_FLAG;
    if (n < 0) {
        /* A lost first sector must not turn a remaining packed save into fresh defaults. */
        for (i = 1; i < NSTREAM; i++) {
            int tail = plat_store_load(STREAM_OBJ[i], io_buf, sizeof io_buf);
            if (tail >= 4 && get32(io_buf) != PROJ_FORMAT) {
                rejected_save = 1;
                return -8;
            }
        }
    }
    if (n >= 0 && (n < 4 || (format != PROJ_FORMAT && format != PROJ_STREAM &&
        format != PROJ_VARIANT_STREAM && format != PROJ_ARRANGEMENT_STREAM && !LANE_FORMAT(format)))) {
        rejected_save = 1;
        return -8;
    }
    if (format == PROJ_STREAM || format == PROJ_VARIANT_STREAM || format == PROJ_ARRANGEMENT_STREAM || LANE_FORMAT(format)) {
        raw_len = format == PROJ_STREAM ? LEGACY_RAW_LEN : format == PROJ_VARIANT_STREAM ? SCHEMA1_RAW_LEN : format==PROJ_KICK_STREAM?KICK_RAW_LEN:LANE_FORMAT(format)?LANE_RAW_LEN:RAW_LEN;
        if(LANE_FORMAT(format))raw_off=LANE_RAW_OFF;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        if(PERFORMANCE_FORMAT(format)){raw_len=performance_raw_len(format);raw_off=0;}
        stage = ui_project_stage(sizeof proj
#ifdef X0X_WIDER_PROJECT_REFERENCE
            +(le_stage_bytes(format)>WR_STAGE_BYTES?le_stage_bytes(format):WR_STAGE_BYTES)
#endif
        );
#else
        stage = ui_project_stage(raw_len);
#endif
        if (!stage) return -9;
#ifdef X0X_STAGED_LEGACY_LOAD
        stage_base=stage;
        if(!PERFORMANCE_FORMAT(format)){
            memcpy(stage_base,&proj,sizeof proj);
            project_defaults_into((project_t *)stage_base);
            stage=stage_base+raw_off;
        }
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        int stream_error=load_stream_recover(format,stage,raw_len);
        if(stream_error){
            int prior_n=stream_obj_load(0,1u);uint32_t prior=prior_n>=4?(get32(io_buf)&~LONG_STREAM_FLAG):0;
            if(prior!=format && (prior==PROJ_STREAM || prior==PROJ_VARIANT_STREAM || prior==PROJ_ARRANGEMENT_STREAM || LANE_FORMAT(prior))){
                format=prior;raw_len=performance_raw_len(format);raw_off=PERFORMANCE_FORMAT(format)?0:LANE_FORMAT(format)?LANE_RAW_OFF:RAW_OFF;
#ifdef X0X_STAGED_LEGACY_LOAD
                stage=stage_base;
                if(!PERFORMANCE_FORMAT(format)){
                    memcpy(stage_base,&proj,sizeof proj);
                    project_defaults_into((project_t *)stage_base);
                    stage=stage_base+raw_off;
                }
#endif
                stream_error=load_stream_recover(format,stage,raw_len);
            }
        }
#define PERFORMANCE_LOAD_FAILURE stream_error
#else
#define PERFORMANCE_LOAD_FAILURE load_stream_recover(format, stage, raw_len)
#endif
        if (PERFORMANCE_LOAD_FAILURE ||
            (format == PROJ_VARIANT_STREAM && !variant_schema1_valid((const variant_settings_t *)(stage + LEGACY_RAW_LEN))) ||
            (format == PROJ_ARRANGEMENT_STREAM &&
             ((!variant_saved_valid((const variant_settings_t *)(stage + LEGACY_RAW_LEN)) || ((const variant_settings_t *)(stage+LEGACY_RAW_LEN))->arrangement.flags&POLY_FLAG) ||
              (!arrangement_song_valid((const song_t *)(stage + __builtin_offsetof(project_t,arr) - RAW_OFF)) || !phase_saved_valid((const variant_settings_t *)(stage+LEGACY_RAW_LEN),(const song_t *)(stage+__builtin_offsetof(project_t,arr)-RAW_OFF)))))) {
            ui_project_stage_finish(0);
            rejected_save = 1;
            return -8;
        }
#ifdef X0X_RESTORE_SEMANTIC_STAGE
        if(LANE_FORMAT(format)&&!WIDER_FORMAT(format)
#ifdef X0X_LEGACY_PROJECT_WRAPPER
#ifdef X0X_NAMED_GROUPS
 &&!PROJ_AUTO_CONTAINER(format)
#else
 &&format!=PROJ_AUTO_STREAM
#endif
#endif
 &&!project_lane_semantics(stage,format,raw_off)){
            ui_project_stage_finish(0);rejected_save=1;return -8;
        }
#else
        if(LANE_FORMAT(format)){
            const variant_settings_t *v=(const variant_settings_t *)(stage+__builtin_offsetof(project_t,variant)-LANE_STAGE_OFF);

            if(!variant_valid(v) ||
                (KICK_CONTAINER(format)?(!kick_settings_valid((const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF)) || (format==PROJ_KICK_STREAM && !((const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF))->active) || !kick_velocity_valid((const lane_t *)(stage+__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,lane)-LANE_STAGE_OFF),(const kick_settings_t *)(stage+__builtin_offsetof(project_t,kick)-LANE_STAGE_OFF))):!(v->arrangement.flags&POLY_FLAG)) ||
                ((v->arrangement.flags&POLY_FLAG) && !poly_valid((const pattern_t *)(stage+__builtin_offsetof(project_t,pat)-LANE_STAGE_OFF),stage+__builtin_offsetof(project_t,sound)-LANE_STAGE_OFF)) ||
                (!KICK_CONTAINER(format) && poly_expanded(stage)!=(format==PROJ_RATE_STREAM)) ||
                (!arrangement_song_valid((const song_t *)(stage+__builtin_offsetof(project_t,arr)-LANE_STAGE_OFF)) || !phase_saved_valid(v,(const song_t *)(stage+__builtin_offsetof(project_t,arr)-LANE_STAGE_OFF)))){ui_project_stage_finish(0);rejected_save=1;return -8;}
        }
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        if(PERFORMANCE_FORMAT(format)){
            const project_t *candidate=(const project_t *)stage;
            unsigned content_format=format;
#ifdef X0X_NAMED_GROUPS
            if(PROJ_NAMED_CONTAINER(format)&&!gn_valid(&candidate->group_names)){ui_project_stage_finish(0);rejected_save=1;return -8;}
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
            if(PROJ_AUTO_CONTAINER(format)){
             if(!auto_project_valid(&candidate->automatic)){ui_project_stage_finish(0);rejected_save=1;return -8;}
             content_format=candidate->automatic.base_format;
             if(!project_lane_semantics(stage,content_format,0)){ui_project_stage_finish(0);rejected_save=1;return -8;}
             if(!WIDER_FORMAT(content_format))for(unsigned i=0;i<WR_BYTES;i++)if(candidate->wider_reference[i]){ui_project_stage_finish(0);rejected_save=1;return -8;}
            }
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
            #ifdef X0X_OCTAVE_FOLD_PROTOTYPE
            const performance_project *pm=(const performance_project *)(stage+performance_pm_offset(format));
            if((format==PROJ_SYNTH_STREAM && !synth_project_v1_valid(&candidate->synth)) ||
#ifdef X0X_ARP_PROTOTYPE
               (format==PROJ_FOLD_STREAM && !synth_project_v2_valid(&candidate->synth)) ||
#ifdef X0X_MODULATION_PROJECT
               (format==PROJ_ARP_STREAM && !synth_project_v3_valid(&candidate->synth)) || (format==PROJ_MODULATION_STREAM && !
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 synth_project_v4_valid(&candidate->synth)) || (format==PROJ_CONSTRAINT_STREAM && !
#ifdef X0X_SCOPED_LOCKS_PROJECT
 synth_project_v5_valid(&candidate->synth)) || (PERFORMANCE_V6_FORMAT(format) && !
#endif
#endif
 synth_project_valid(&candidate->synth))
#else
               (format==PROJ_ARP_STREAM && !synth_project_valid(&candidate->synth))
#endif
#else
               (format==PROJ_FOLD_STREAM && !synth_project_valid(&candidate->synth))
#endif
            ){ui_project_stage_finish(0);rejected_save=1;return -8;}
#else
            const performance_project *pm=(const performance_project *)(stage+(format==PROJ_PERFORMANCE_STREAM?PERFORMANCE_LEGACY_BYTES:__builtin_offsetof(project_t,performance)));
            if(format==PROJ_SYNTH_STREAM && !synth_project_valid(&candidate->synth)){ui_project_stage_finish(0);rejected_save=1;return -8;}
#endif
#else
            const performance_project *pm=&candidate->performance;
#endif
            if(!performance_project_valid(pm) || candidate->set.magic!=PROJ_MAGIC || candidate->set.format!=PROJ_FORMAT || candidate->set.notes_out>1 || candidate->set.snd_rev!=PROJ_SND_REV || candidate->set.stereo!=PROJ_STEREO){ui_project_stage_finish(0);rejected_save=1;return -8;}
#ifdef X0X_WIDER_PROJECT_REFERENCE
#ifdef X0X_LE_NATIVE_STORAGE
            if(LE_FORMAT(format)&&WIDER_FORMAT(content_format)){ui_project_stage_finish(0);rejected_save=1;return -8;}
#endif
            if(WIDER_FORMAT(content_format) && (wider_project_stage(candidate->wider_reference,stage+sizeof proj+le_stage_bytes(format),WIDER_PAYLOAD_BYTES(content_format))
#ifdef X0X_RESTORE_SEMANTIC_STAGE
                || project_restore_semantics(candidate,performance_raw_len(PROJ_NAMED_CONTAINER(format)?PROJ_NAMED_STREAM:format),PROJ_NAMED_CONTAINER(format)?PROJ_NAMED_STREAM:format,stage+sizeof proj+le_stage_bytes(format),WIDER_PAYLOAD_BYTES(content_format))
#endif
            )){
                ui_project_stage_finish(0);rejected_save=1;return -8;
            }
#endif
#ifdef X0X_LE_NATIVE_STORAGE
            if(LE_FORMAT(format)){le_bank_view v;if(!le_bank_open(&v,stage+sizeof proj,le_stage_bytes(format))){ui_project_stage_finish(0);rejected_save=1;return -8;}}
#endif
#ifdef X0X_STAGED_LEGACY_LOAD
            project_load_publish_begin();
#endif
            project_defaults();
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
            memcpy(&proj,candidate,PERFORMANCE_LEGACY_BYTES);memcpy(&proj.performance,pm,sizeof *pm);
#ifdef X0X_ARP_PROTOTYPE
            if(format>=PROJ_SYNTH_STREAM)proj.synth.phase_a=candidate->synth.phase_a;
            if(format>=PROJ_FOLD_STREAM)memcpy(proj.synth.fold,candidate->synth.fold,sizeof proj.synth.fold);
#ifdef X0X_MODULATION_PROJECT
            if(format>=PROJ_ARP_STREAM)memcpy(proj.synth.arp,candidate->synth.arp,sizeof proj.synth.arp);
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
            if(format>=PROJ_MODULATION_STREAM)memcpy(proj.synth.modulation,candidate->synth.modulation,sizeof proj.synth.modulation);
            #ifdef X0X_SCOPED_LOCKS_PROJECT
            if(format>=PROJ_CONSTRAINT_STREAM)memcpy(&proj.synth.constraints,&candidate->synth.constraints,sizeof proj.synth.constraints);
            if(PERFORMANCE_V6_FORMAT(format))proj.synth=candidate->synth;
#else
            if(format==PROJ_CONSTRAINT_STREAM)proj.synth=candidate->synth;
#endif
#else
            if(format==PROJ_MODULATION_STREAM)proj.synth=candidate->synth;
#endif
#else
            if(format==PROJ_ARP_STREAM)proj.synth=candidate->synth;
#endif
#else
            if(format==PROJ_SYNTH_STREAM)proj.synth.phase_a=candidate->synth.phase_a;
            if(format==PROJ_FOLD_STREAM)proj.synth=candidate->synth;
#endif
#else
            if(format==PROJ_PERFORMANCE_STREAM){memcpy(&proj,candidate,PERFORMANCE_LEGACY_BYTES);memcpy(&proj.performance,pm,sizeof *pm);}else
#endif
#endif
#ifndef X0X_OCTAVE_FOLD_PROTOTYPE
            memcpy(&proj,candidate,sizeof proj);
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
            if(WIDER_FORMAT(content_format)){
                memcpy(proj.wider_reference,candidate->wider_reference,WR_BYTES);
                wider_project_publish(stage+sizeof proj+le_stage_bytes(format),WIDER_PAYLOAD_BYTES(content_format));
            }
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
            if(PROJ_AUTO_CONTAINER(format))proj.automatic=candidate->automatic;
#endif
#ifdef X0X_NAMED_GROUPS
            if(PROJ_NAMED_CONTAINER(format))proj.group_names=candidate->group_names;
#endif
#ifdef X0X_LE_NATIVE_STORAGE
            if(LE_FORMAT(format))le_loaded=(uint8_t)le_runtime_import(stage+sizeof proj,le_stage_bytes(format));
#endif
            performance_saved_format=(uint8_t)format;rejected_save=0;
            engine_arrangement_refresh(&proj.variant.arrangement);ui_project_stage_finish(1);return 0;
        }
#endif
        loaded_packed = packed_len;
    }
#ifdef X0X_STAGED_LEGACY_LOAD
    /* Packed legacy bytes already occupy their final offsets in one candidate. */
    if (!stage_base) {
        stage_base=ui_project_stage(sizeof proj);
        if(!stage_base)return -9;
        memcpy(stage_base,&proj,sizeof proj);
        project_defaults_into((project_t *)stage_base);
    }
    project_t *candidate=(project_t *)stage_base;
    set = candidate->set;
    if (load_settings(&set) == 0 && set.magic == PROJ_MAGIC && set.notes_out<=1)
        candidate->set = set;
    else
        bad = 1;
    if(candidate->set.notes_out && (!raw_len || format==PROJ_STREAM))candidate->variant.arrangement.flags|=ARR_NOTES_OUT;
    int embedded_sound=raw_len && raw_off<=__builtin_offsetof(project_t,sound);
    sound_ok = load_obj(OBJ_SOUND, embedded_sound?0:&candidate->sound, sizeof candidate->sound) == 0;
    if (!sound_ok)
        bad = 1;
    if (sound_ok && !embedded_sound && candidate->set.snd_rev < 3)             /* before the 909 BD's sends: its pan moves up two */
        sound_bd_sends(candidate, T_909, 8);                     /* (first: the pans' own fixes below see the new place) */
    if (sound_ok && !embedded_sound && candidate->set.snd_rev < 4)             /* the 808 BD's, the same */
        sound_bd_sends(candidate, T_808, 7);
    if (!embedded_sound && candidate->set.stereo < 1)                          /* saved mono: no pans there (zeros = hard left) */
        for (i = 0; i < NPARTS; i++)
            candidate->sound.v[T_MIX][i][MX_PAN] = 64;
    if (!embedded_sound && candidate->set.stereo < 2)                          /* saved before the drum voices had pans */
        engine_sound_centre_drum_pans(&candidate->sound);
    candidate->set.stereo = PROJ_STEREO;
    if (raw_len) {
        /* Raw bytes decoded directly into candidate storage. */
        if (format == PROJ_VARIANT_STREAM || format == PROJ_ARRANGEMENT_STREAM || LANE_FORMAT(format)) {
            if(candidate->variant.schema<4){candidate->variant.arrangement.pad_channel=255;
                candidate->variant.arrangement.flags=(uint8_t)((candidate->variant.arrangement.flags&~ARR_NOTES_OUT)|(candidate->set.notes_out?ARR_NOTES_OUT:0));}
            if(candidate->variant.schema!=6u)candidate->variant.schema = VARIANT_SCHEMA;
            candidate->variant.bytes = sizeof candidate->variant;
        }
    } else {
        if (load_patterns1(candidate)) {                       /* half a set is no set: the defaults */
            /* The failed candidate is never published. */
            bad = 1;
        }
        /* the song and the lanes: absent in a project saved before they existed, which is no fault */
        if (load_arrange1(candidate))
            memset(&candidate->arr, 0, sizeof candidate->arr);
        stored_known[OBJ_PAT0] = stored_known[OBJ_PAT1] = 0;
    }
    if (candidate->arr.song.len > NSONG)
        candidate->arr.song.len = NSONG;
    if (sound_ok && candidate->set.snd_rev < 1)             /* saved before the 909 SD's DECAY: its pots move up one */
        sound_rev1(candidate);
    if (sound_ok && candidate->set.snd_rev < 2)             /* before the one-knob COMP, FILTER, TAPE */
        sound_rev2(candidate);
    candidate->set.snd_rev = PROJ_SND_REV;
    /* Retain the legacy path's write-policy result, including a blank cold boot. */
    if (bad) { ui_project_stage_finish(0); rejected_save=0; return -1; }
    project_load_publish_begin();
    project_defaults();
    memcpy(&proj, candidate, sizeof proj);
    packed_len = loaded_packed;
    rejected_save = 0;
    engine_arrangement_refresh(&proj.variant.arrangement);
    ui_project_stage_finish(1);
    return 0;
#else
    project_defaults();
    packed_len = loaded_packed;
    set = proj.set;
    if (load_settings(&set) == 0 && set.magic == PROJ_MAGIC && set.notes_out<=1)
        proj.set = set;
    else
        bad = 1;
    if(proj.set.notes_out)proj.variant.arrangement.flags|=ARR_NOTES_OUT;
    sound_ok = load_obj(OBJ_SOUND, &proj.sound, sizeof proj.sound) == 0;
    if (!sound_ok)
        bad = 1;
    if (sound_ok && proj.set.snd_rev < 3)             /* before the 909 BD's sends: its pan moves up two */
        sound_bd_sends(T_909, 8);                     /* (first: the pans' own fixes below see the new place) */
    if (sound_ok && proj.set.snd_rev < 4)             /* the 808 BD's, the same */
        sound_bd_sends(T_808, 7);
    if (proj.set.stereo < 1)                          /* saved mono: no pans there (zeros = hard left) */
        for (i = 0; i < NPARTS; i++)
            proj.sound.v[T_MIX][i][MX_PAN] = 64;
    if (proj.set.stereo < 2)                          /* saved before the drum voices had pans */
        engine_sound_centre_drum_pans(&proj.sound);
    proj.set.stereo = PROJ_STEREO;
    if (stage) {
        uint32_t b;
        for (b = 0; b < raw_len; b++) ((uint8_t *)&proj)[raw_off + b] = stage[b];
        if (format == PROJ_VARIANT_STREAM || format == PROJ_ARRANGEMENT_STREAM || LANE_FORMAT(format)) {
            if(proj.variant.schema<4){proj.variant.arrangement.pad_channel=255;
                proj.variant.arrangement.flags=(uint8_t)((proj.variant.arrangement.flags&~ARR_NOTES_OUT)|(proj.set.notes_out?ARR_NOTES_OUT:0));}
            if(proj.variant.schema!=6u)proj.variant.schema = VARIANT_SCHEMA;
            proj.variant.bytes = sizeof proj.variant;
        }
    } else {
        if (load_patterns1()) {                       /* half a set is no set: the defaults */
            patterns_defaults();
            bad = 1;
        }
        /* the song and the lanes: absent in a project saved before they existed, which is no fault */
        if (load_arrange1())
            arrange_defaults();
        stored_known[OBJ_PAT0] = stored_known[OBJ_PAT1] = 0;
    }
    if (proj.arr.song.len > NSONG)
        proj.arr.song.len = NSONG;
    if (sound_ok && proj.set.snd_rev < 1)             /* saved before the 909 SD's DECAY: its pots move up one */
        sound_rev1();
    if (sound_ok && proj.set.snd_rev < 2)             /* before the one-knob COMP, FILTER, TAPE */
        sound_rev2();
    proj.set.snd_rev = PROJ_SND_REV;
    rejected_save = 0;
    engine_arrangement_refresh(&proj.variant.arrangement);
    ui_project_stage_finish(1);
    return bad ? -1 : 0;
#endif
}

int project_load(void)
{
    int rc;
#ifdef X0X_STAGED_LEGACY_LOAD
    uint32_t prior_packed=packed_len;
#endif
    if (seq.song_audition || !engine_transport_reserve()) return -9;
    if (!project_io_ready()) { engine_transport_release(); return -9; }
#ifdef X0X_ARP_PROTOTYPE
#ifdef X0X_STAGED_LEGACY_LOAD
    if(!engine_synth_edit_begin(3,2)){engine_transport_release();return -9;}
#else
    if(!engine_synth_edit_begin(3,1)){engine_transport_release();return -9;}
#endif
#endif
#ifdef X0X_MODULATION_PROJECT
    if(!engine_modulation_ready(3)){engine_synth_edit_end(3);engine_transport_release();return -9;}
#endif
#ifndef X0X_STAGED_LEGACY_LOAD
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    engine_performance_invalidate();
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
    engine_fold_reset();
#endif
#ifdef X0X_ARP_PROTOTYPE
    engine_arp_reset();
#endif
    cc_actions_reset();
#endif
#ifdef X0X_PROJECT_BANK_BEGIN
    X0X_PROJECT_BANK_BEGIN();
#endif
#ifdef X0X_LE_NATIVE_STORAGE
    le_loaded=0;
#endif
    memset(&long_staged,0,sizeof long_staged);
    memset(&timing_staged,0,sizeof timing_staged);
    rc = project_load_impl();
    if(!rc){long_bank=long_staged;step_timing_install(&timing_staged);}
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(!rc){
#ifdef X0X_LE_NATIVE_STORAGE
        if(!le_loaded){le_runtime_defaults();
#ifdef X0X_LE_NATIVE_MIGRATE
        X0X_LE_NATIVE_MIGRATE();
#endif
        }
#else
#ifdef X0X_LE_LOAD
        X0X_LE_LOAD();
#else
        le_runtime_defaults();
#endif
#endif
    }
#endif
#ifdef X0X_MODULATION_PROJECT
    if(!rc&&!engine_modulation_restore(3,1))rc=-8;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(!rc&&!engine_pad_constraints_restore())rc=-8;
#endif
    #ifdef X0X_STAGED_LEGACY_LOAD
    if(rc)packed_len=prior_packed;
    #endif
#ifdef X0X_PROJECT_BANK_LOAD_FINISH
    X0X_PROJECT_BANK_LOAD_FINISH(rc);
#endif
    checkpoint_verified=(uint8_t)(rc==0);if(!rc){checkpoint_hash=project_fingerprint();cc_actions_reset();}
#ifdef X0X_ARP_PROTOTYPE
    engine_synth_edit_end(3);
#endif
    engine_transport_release();
    return rc;
}

void project_apply_io(void)
{
    static const uint8_t DEF[5] = {9, 10, 1, 2, 3};   /* 909 10, 808 11, 303s 2 / 3, break 4 */
    int p;
    seq.send_clock = proj.set.clk_out;
    proj.set.notes_out=(uint8_t)((proj.variant.arrangement.flags&ARR_NOTES_OUT)!=0);
    seq.send_notes = proj.set.notes_out;
    for (p = 0; p < 5; p++) {
        int v = proj.set.midi_ch[p];
        seq.ch[p] = (uint8_t)(!v ? DEF[p] : v > 16 ? SEQ_CH_OFF : v - 1);
    }
    engine_out_loud(proj.set.out_loud);
    engine_usb_full(proj.set.usb_full);
}

/* 0 = saved and verified; -7 = the patterns, song and motion do not fit (nothing was written) */
static POLY_COLD int project_save_impl(void)
{
    int p;
    uint32_t raw_len, format, measured,raw_off=RAW_OFF;
#ifdef X0X_SPECIALISED_HIERARCHY
    if(!hierarchy_specialised_valid())return -8;
#endif
#if defined(X0X_HIERARCHY_UNDO) && !defined(X0X_HIERARCHY_PROJECT)
    if(hierarchy_nonzero())return -8; /* No hierarchy-capable saved format is bound yet. */
#endif
    if (!long_bank_valid(&long_bank) || !step_timing_valid(&step_timing_bank))return -8;
    if (rejected_save || !variant_valid(&proj.variant) || !phase_saved_valid(&proj.variant,&proj.arr.song)) return -8;
    format = variant_is_default(&proj.variant) ? PROJ_STREAM : PROJ_ARRANGEMENT_STREAM;
    raw_len = format == PROJ_STREAM ? LEGACY_RAW_LEN : RAW_LEN;
    if(proj.variant.arrangement.flags&POLY_FLAG){if(!poly_valid(proj.pat,(const uint8_t *)&proj.sound))return -8;format=poly_expanded((const uint8_t *)&proj.sound)?PROJ_RATE_STREAM:PROJ_LANE_STREAM;raw_off=LANE_RAW_OFF;raw_len=LANE_RAW_LEN;}
    if(!kick_settings_valid(&proj.kick)||!kick_velocity_valid(proj.arr.lane,&proj.kick))return -8;
    if(proj.kick.active){format=PROJ_KICK_STREAM;raw_off=LANE_RAW_OFF;raw_len=KICK_RAW_LEN;}
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_WIDER_LOCK_UNDO
#ifndef X0X_BROWSER_PROJECT_BANK_PREPARE
    if((wider_plane_nonzero()
#ifdef X0X_HIERARCHY_PROJECT
       ||hierarchy_nonzero()
#endif
       )&&!wider_project_present(proj.wider_reference))return -8;
#endif /* unbound owner refuses; browser preparation runs below after confirmation */
#endif
    if(!performance_project_valid(&proj.performance))return -8;
#ifdef X0X_NAMED_GROUPS
    if(!gn_valid(&proj.group_names))return -8;
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
    if(!auto_project_valid(&proj.automatic))return -8;
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    if(!synth_project_valid(&proj.synth))return -8;
#endif
    if(
#ifdef X0X_LE_NATIVE_STORAGE
       project_performance_target_format()==PROJ_LE_STREAM ||
#endif
       !performance_project_is_default(&proj.performance)
#ifdef X0X_NAMED_GROUPS
       || !gn_is_default(&proj.group_names)
#endif
#ifdef X0X_LEGACY_PROJECT_WRAPPER
       || !auto_project_is_default(&proj.automatic)
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
       || wider_project_present(proj.wider_reference)
#ifdef X0X_BROWSER_PROJECT_BANK_PREPARE
       || wider_plane_nonzero()
#endif
#ifdef X0X_HIERARCHY_PROJECT
       || hierarchy_nonzero()
#endif
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
       || !synth_project_is_default(&proj.synth)
#endif
    ){
        performance_readback rb;engine_performance_readback(&rb);
        if(project_performance_upgrade_needed() && (!performance_upgrade_ack || performance_ack_epoch!=rb.epoch || performance_ack_witness!=project_performance_save_witness()))return -10;
        if(!arrangement_song_valid(&proj.arr.song))return -8;
        settings_t old=proj.set;performance_settings_snapshot(&proj.set);
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
        format=project_performance_target_format();raw_len=performance_raw_len(format);
        unsigned content_format=project_performance_base_format();
#ifdef X0X_LEGACY_PROJECT_WRAPPER
        if(PROJ_AUTO_CONTAINER(format)&&content_format<14)content_format=14;
#endif
#ifdef X0X_LE_NATIVE_STORAGE
        if(LE_FORMAT(format)&&WIDER_FORMAT(content_format)){proj.set=old;return -11;}
#endif
        uint8_t *verify=ui_project_stage(sizeof proj
#ifdef X0X_WIDER_PROJECT_REFERENCE
          +(le_stage_bytes(format)>WR_STAGE_BYTES?le_stage_bytes(format):WR_STAGE_BYTES)
#endif
        );if(!verify){proj.set=old;return -9;}
#ifdef X0X_BROWSER_PROJECT_BANK_PREPARE
        if(WIDER_FORMAT(content_format)){
            int prepared=X0X_BROWSER_PROJECT_BANK_PREPARE(content_format,verify+sizeof proj+le_stage_bytes(format));
            if(prepared){proj.set=old;ui_project_stage_finish(0);return prepared;}
        }
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
        if(WIDER_FORMAT(content_format) && (
#ifdef X0X_PROJECT_BANK_PLANNED
            !X0X_PROJECT_BANK_PLANNED() &&
#endif
            (wider_project_stage(proj.wider_reference,verify+sizeof proj+le_stage_bytes(format),WIDER_PAYLOAD_BYTES(content_format))||!wider_project_matches(verify+sizeof proj+le_stage_bytes(format),WIDER_PAYLOAD_BYTES(content_format))))){
            proj.set=old;ui_project_stage_finish(0);return -8;
        }
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
        performance_pack(verify,format);
#else
        if(format==PROJ_PERFORMANCE_STREAM){memcpy(verify,&proj,PERFORMANCE_LEGACY_BYTES);memcpy(verify+PERFORMANCE_LEGACY_BYTES,&proj.performance,sizeof proj.performance);}else memcpy(verify,&proj,sizeof proj);
#endif
        if(stream_measure_at(verify,raw_len,&measured)){proj.set=old;ui_project_stage_finish(0);return -7;}
#ifdef X0X_PROJECT_BANK_COMMIT
        if(WIDER_FORMAT(content_format)){
            int committed=X0X_PROJECT_BANK_COMMIT(verify+sizeof proj+le_stage_bytes(format));
            if(committed){proj.set=old;ui_project_stage_finish(0);return committed;}
        }
#endif
        performance_upgrade_ack=0;int result=save_stream_at(verify,raw_len,format,measured);
        if(!result && (load_stream_recover(format,verify,raw_len) ||
           memcmp(&long_bank,&long_staged,sizeof long_bank) ||
           memcmp(&step_timing_bank,&timing_staged,sizeof step_timing_bank)))result=-3;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
        if(!result && !performance_matches(verify,format))result=-3;
#else
        if(!result && (format==PROJ_PERFORMANCE_STREAM?(memcmp(verify,&proj,PERFORMANCE_LEGACY_BYTES)||memcmp(verify+PERFORMANCE_LEGACY_BYTES,&proj.performance,sizeof proj.performance)):memcmp(verify,&proj,sizeof proj)))result=-3;
#endif
#else
        if(stream_measure(sizeof proj,0,&measured)){proj.set=old;return -7;}
        uint8_t *verify=ui_project_stage(sizeof proj);if(!verify){proj.set=old;return -9;}
        performance_upgrade_ack=0;format=PROJ_PERFORMANCE_STREAM;
        int result=save_stream(sizeof proj,0,format,measured);
        if(!result && (load_stream_recover(format,verify,sizeof proj) || memcmp(verify,&proj,sizeof proj)))result=-3;
#endif
        ui_project_stage_finish(0);
        if(!result && save_obj(OBJ_SET,&proj.set,sizeof proj.set))result=-1;
        if(!result && save_obj(OBJ_SOUND,&proj.sound,sizeof proj.sound))result=-2;
        if(result){rejected_save=1;return result;}
        performance_saved_format=(uint8_t)format;return 0;
    }
#endif
    /* Preflight before settings/sound writes, so a full project cannot partly replace a save. */
    if (stream_measure(raw_len,raw_off, &measured)) return -7;
    if ((format == PROJ_ARRANGEMENT_STREAM || LANE_FORMAT(format)) && !arrangement_song_valid(&proj.arr.song)) return -8;
    for (p = 0; p < 5; p++)
        proj.set.midi_ch[p] = (uint8_t)(seq.ch[p] == SEQ_CH_OFF ? 17 : seq.ch[p] + 1);
    proj.set.bpm_x10 = (uint16_t)(seq.bpm * 10.0f + 0.5f);
    proj.set.accent_q7 = seq.accent_q7;
    proj.set.clk_out = seq.send_clock;
    proj.set.notes_out=(uint8_t)((proj.variant.arrangement.flags&ARR_NOTES_OUT)!=0);
    if (save_obj(OBJ_SET, &proj.set, sizeof proj.set))
        return -1;
    if (save_obj(OBJ_SOUND, &proj.sound, sizeof proj.sound))
        return -2;
    return save_stream(raw_len,raw_off, format, measured);
}

int project_save(void)
{
    int rc;
    if (ui_saves_held() || !engine_transport_reserve()) return -9;
#ifdef X0X_PROJECT_RESTORE_WRITE_ALLOWED
    if(!X0X_PROJECT_RESTORE_WRITE_ALLOWED()){engine_transport_release();return -8;}
#endif
    if (!project_io_ready()) { engine_transport_release(); return -9; }
#ifdef X0X_PROJECT_BANK_BEGIN
    X0X_PROJECT_BANK_BEGIN();
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#ifdef X0X_LE_SAVE_PREPARE
    if(!X0X_LE_SAVE_PREPARE()){engine_transport_release();return -10;}
#elif !defined(X0X_LE_NATIVE_STORAGE)
    /* Native persistence provider is not qualified yet. Refuse before any
     * original objects are written, including edits to a disabled LFO. */
    if(le_runtime_revision()!=1){engine_transport_release();return -10;}
#endif
#endif
    rc = project_save_impl();
#ifdef X0X_WEB
    le_last_save_code=rc;
#endif
#ifdef X0X_LE_SAVE_FINISH
    X0X_LE_SAVE_FINISH(rc);
#endif
#ifdef X0X_BROWSER_PROJECT_BANK_FINISH
    X0X_BROWSER_PROJECT_BANK_FINISH(rc);
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    /* A failed format8-to-legacy export may already have published objects.
     * Preserve both copies until an explicit reload resolves the commit. */
    if(performance_saved_format && rc<=-1 && rc>=-3)rejected_save=1;
#endif
    checkpoint_verified=(uint8_t)(rc==0);if(!rc){checkpoint_hash=project_fingerprint();cc_actions_reset();
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        if(performance_project_is_default(&proj.performance)
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
           && synth_project_is_default(&proj.synth)
#endif
#ifdef X0X_LE_NATIVE_STORAGE
           && !LE_FORMAT(performance_saved_format)
#endif
        )performance_saved_format=0;
#endif
    }
    engine_transport_release();
    return rc;
}

/* Reusable per-sound defaults are independent of projects/undo. No resident bank:
 * stopped main-thread operations reuse the existing project I/O buffer. */
#define STRIP_DEFAULT_MAGIC 0x31464453u /* SDF1 */
typedef struct {uint32_t magic;uint16_t schema,bytes;uint32_t mask;sound_strip_config_t strip[VARIANT_STRIPS];} strip_default_bank_t;
typedef struct { uint32_t magic; uint16_t schema,bytes; uint32_t mask;
    sound_strip_config_t strip[VARIANT_STRIPS]; uint16_t kick_mask,kick_reserved; kick_preset_t kick[KICK_PRESET_SLOTS]; } kick_default_bank_t;
#define STRIP_LEGACY_BYTES sizeof(strip_default_bank_t)
typedef char strip_default_bank_fits[(sizeof(kick_default_bank_t)+1u <= sizeof io_buf) ? 1 : -1];
static POLY_COLD int strip_default_bank_load(void)
{
    kick_default_bank_t *bank=(kick_default_bank_t *)io_buf;
    /* Storage returns a truncated length. Read one sentinel byte beyond the
     * schema so a larger/future object cannot masquerade as a valid prefix. */
    int n=plat_store_load(OBJ_STRIP_DEFAULTS,io_buf,sizeof *bank+1u);unsigned i;
    if(n==-1)return VR_MISSING;
    if(bank->magic!=STRIP_DEFAULT_MAGIC || bank->mask&~0x01ffffffu)return VR_UNSUPPORTED;
    if(n==(int)STRIP_LEGACY_BYTES && bank->schema==1 && bank->bytes==STRIP_LEGACY_BYTES){memset(io_buf+STRIP_LEGACY_BYTES,0,sizeof *bank-STRIP_LEGACY_BYTES);}
    else if(n!=(int)sizeof *bank || bank->schema!=2 || bank->bytes!=sizeof *bank || bank->kick_reserved)return VR_UNSUPPORTED;
    for(i=0;i<VARIANT_STRIPS;i++)if((bank->mask&(1u<<i))&&!sound_strip_config_valid(&bank->strip[i]))return VR_UNSUPPORTED;
    for(i=0;i<KICK_PRESET_SLOTS;i++)if(bank->kick_mask&(1u<<i)){
        const kick_preset_t *k=&bank->kick[i];if(!kick_settings_valid(&k->kick)||!k->kick.active||!sound_strip_config_valid(&k->strip))return VR_UNSUPPORTED;
        for(int f=0;f<16;f++){const x0x_param_t *d=f<engine_nparams(T_808,0)?engine_param(T_808,0,f):0;if(d?k->base[f]>xp_max(d):k->base[f]!=0)return VR_UNSUPPORTED;}
    }
    return VR_OK;
}
POLY_COLD int project_strip_default_save(unsigned strip)
{
    kick_default_bank_t *bank=(kick_default_bank_t *)io_buf;
    int rc; sound_strip_config_t config;
    if(strip>=VARIANT_STRIPS)return VR_INVALID;
    config=proj.variant.strip[strip];if(!sound_strip_config_valid(&config))return VR_INVALID;
    rc=strip_default_bank_load();
    if(rc==VR_MISSING){memset(bank,0,sizeof *bank);bank->magic=STRIP_DEFAULT_MAGIC;bank->schema=1;bank->bytes=STRIP_LEGACY_BYTES;}
    else if(rc!=VR_OK)return rc;
    if((bank->mask&(1u<<strip))&&!memcmp(&config,&bank->strip[strip],sizeof config))return VR_OK;
    bank->mask|=1u<<strip;bank->strip[strip]=config;
    if(plat_store_save(OBJ_STRIP_DEFAULTS,bank,bank->bytes))return VR_IO;
    if(strip_default_bank_load()!=VR_OK || !(bank->mask&(1u<<strip)) ||
       memcmp(&config,&bank->strip[strip],sizeof config))return VR_IO;
    return VR_OK;
}
POLY_COLD int project_strip_default_get(unsigned strip,sound_strip_config_t *config)
{
    kick_default_bank_t *bank=(kick_default_bank_t *)io_buf;
    int rc;if(strip>=VARIANT_STRIPS||!config)return VR_INVALID;
    rc=strip_default_bank_load();if(rc!=VR_OK)return rc;
    if(!(bank->mask&(1u<<strip)))return VR_MISSING;
    *config=bank->strip[strip];return VR_OK;
}

POLY_COLD int project_kick_preset_save(unsigned slot){
 kick_default_bank_t *bank=(kick_default_bank_t *)io_buf;kick_preset_t current;int rc;
 if(slot>=KICK_PRESET_SLOTS)return VR_INVALID;
 memset(&current,0,sizeof current);current.kick=proj.kick;current.kick.active=1;current.strip=proj.variant.strip[11];
 for(int f=0;f<engine_nparams(T_808,0);f++)current.base[f]=proj.sound.v[T_808][0][f];
 if(!kick_settings_valid(&current.kick)||!sound_strip_config_valid(&current.strip))return VR_INVALID;
 if(current.kick.cfg[HK_SOURCE]==4 && current.kick.sample_fingerprint!=engine_kick_sample_fingerprint())return VR_MISSING;
 rc=strip_default_bank_load();if(rc==VR_MISSING){memset(bank,0,sizeof *bank);bank->magic=STRIP_DEFAULT_MAGIC;}else if(rc!=VR_OK)return rc;
 if((bank->kick_mask&(1u<<slot))&&!memcmp(&bank->kick[slot],&current,sizeof current))return VR_OK;
 bank->schema=2;bank->bytes=sizeof *bank;bank->kick_mask|=(uint16_t)(1u<<slot);bank->kick[slot]=current;
 if(plat_store_save(OBJ_STRIP_DEFAULTS,bank,sizeof *bank))return VR_IO;
 if(strip_default_bank_load()!=VR_OK || !(bank->kick_mask&(1u<<slot)) || memcmp(&bank->kick[slot],&current,sizeof current))return VR_IO;
 return VR_OK;
}
POLY_COLD int project_kick_preset_get(unsigned slot,kick_preset_t *preset){
 kick_default_bank_t *bank=(kick_default_bank_t *)io_buf;int rc;
 if(slot>=KICK_PRESET_SLOTS||!preset)return VR_INVALID;
 rc=strip_default_bank_load();if(rc!=VR_OK)return rc;if(!(bank->kick_mask&(1u<<slot)))return VR_MISSING;
 *preset=bank->kick[slot];return VR_OK;
}

int project_save_settings(void)
{
    /* Core recovery may persist settings before audio starts, but must not
     * overwrite metadata belonging to a rejected/future project or backup. */
    if (rejected_save) return -8;
    if (ui_saves_held()) return -9;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    /* Format8 owns settings in the CRC snapshot as well. Keep recovery/core
     * settings durable through that same stopped, verified save path. */
    if (performance_saved_format) return project_save();
#endif
    if (!project_io_ready()) return -9;
    return save_obj(OBJ_SET, &proj.set, sizeof proj.set);
}

int project_checkpoint_read(uint32_t *hash){*hash=checkpoint_hash;return checkpoint_verified;}

void project_live_runtime_settings(uint32_t *out){performance_settings_snapshot((settings_t *)out);}
