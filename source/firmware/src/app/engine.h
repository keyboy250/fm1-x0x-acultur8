/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine: the five parts, the mixer, the send FX and the master, driven by
 * the sequencer. engine_render() runs in the audio ISR; everything else is called
 * from the main loop and reaches the ISR only through the command queue, so the
 * engines' state is only ever touched by one context.
 *
 * Parameters are addressed as (target, voice, index) -> pot value, the same triple
 * the UI pages, the project file and the command queue use:
 *   T_909 / T_808   voice = track 0..10, or DR_KIT / D8_KIT (= 11) for the kit
 *   T_303           voice = 0 / 1 (303 A / B)
 *   T_BRK           voice 0: breaks.h params (the per-pattern ones live in the pattern)
 *   T_FX            voice 0: fxbus.h params (reverb, delay, master drive / comp)
 *   T_MIX           voice = part 0..4: Level, Rev send, Dly send (drums: on top of the per-voice sends)
 *   T_MST           voice 0: master filter + limiter
 */
#pragma once
#include <stdint.h>
#ifdef X0X_MODULATION_PROTOTYPE
struct mod_config;
/* ABI1; stopped, drained and idle reservation. Optional SYN1v4 persistence.
 * No new CC or physical command binding. */
int engine_modulation_set(unsigned part,const struct mod_config *config);
int engine_modulation_get(unsigned part,struct mod_config *out);
#ifdef X0X_MODULATION_PROJECT
int engine_modulation_ready(unsigned mask);
int engine_modulation_restore(unsigned mask,int force); /* main project owner */
int engine_modulation_field(unsigned part,unsigned field);
int engine_modulation_field_set(unsigned part,unsigned field,int value);
int engine_modulation_field_default(unsigned field);
int engine_modulation_status(unsigned part,uint32_t words[7]);
int engine_modulation_clock_running(void); /* sync-clock eligibility, not audio */
#endif
#endif
#ifdef X0X_AUDIO_STATUS_QUERY
/* Private additive diagnostic payload; no setter and no CC mapping. */
int engine_audio_status_snapshot(uint32_t words[13]);
#endif
#include "slow_block_diag.h"
#include "../dsp/x0x_param.h"
#include "../seq/sequencer.h"
#include "../seq/motion.h"
#include "../dsp/sound_strip.h"
/* Validated producer commands; canonical bytes are published before the queue marker. */
int engine_arrangement_block(song_bar_t *dst, uint8_t *degree, const song_bar_t *src, uint8_t chord);
int engine_arrangement_global(uint8_t *dst, uint8_t value, int stopped_only);
int engine_arrangement_length(uint16_t *dst, uint16_t value);
int engine_arrangement_refresh(const arrangement_settings_t *intent);
int engine_arrangement_queue(uint8_t block);
int engine_lane_set(int pattern,int lane,int index,int value);
int engine_lane_mode(int enabled);
int engine_sync_mode(int lane,int value);
int engine_rate_set(int pattern,int lane,int field,int value);
int engine_lane_break_step(int pattern,int step,int gate,int slice);
int engine_cc_refresh(int reconcile);
/* Main context only. Nested holds permit helper calls after incoming requests defer. */
int engine_transport_reserve(void);
void engine_notes_clear(void);
void engine_transport_release(void);

enum { T_909, T_808, T_303, T_BRK, T_FX, T_MIX, T_MST, NTARGETS };
#define T_PROB NTARGETS                /* a lane's pseudo-target: a step's chance, 5..100 % (not in sound_t);
                                        * voice = part << 4 | drum track (0 on the 303s and the break) */
enum { PART_909, PART_808, PART_303A, PART_303B, PART_BRK, NPARTS };
/* T_MIX, per part: level, reverb send, delay send, pan (64 = centre) */
enum { MX_LEVEL, MX_REV, MX_DLY, MX_PAN, MX_NPARAMS };
#define NVOICES_MAX 12                 /* a drum machine: 11 tracks + the kit */
#define NPARAMS_MAX 16                 /* params per (target, voice) */

/* the sound of a project: every pot of every engine, mirrored here by the main loop */
typedef struct {
    uint8_t v[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
} sound_t;

extern seq_t seq;                      /* the sequencer (its pattern pointer is the project's) */
/* render stages (the PERF screen): 909, 808, 303 A, 303 B, BREAK, FX, MASTER, SEQ */
enum { PR_909, PR_808, PR_303A, PR_303B, PR_BRK, PR_FX, PR_MST, PR_SEQ, ENG_PROF_N };
extern volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
void engine_motion_enable(int on);                          /* off: lanes do not play (the PERF test) */
void engine_motion_reset(void);                             /* lanes replaced (undo): knobs to their own values */
/* overload guard (engine.c): the platform reports each block's load after rendering it */
void engine_load(uint32_t pct, uint32_t frames);           /* ISR, after engine_render */
void engine_guard_enable(int on);                           /* off: full quality always (the PERF test) */
int engine_guard_active(void);
extern volatile uint32_t eng_guard_count;                   /* times it engaged (PERF screen) */
extern volatile uint8_t eng_step[NTRACKS];   /* playheads for the UI */
extern volatile uint16_t eng_peak[NPARTS];   /* part meters, Q15, decaying (UI) */
extern volatile uint8_t eng_hit[NKIT][NDRUM]; /* each drum track's last hit, 255 = full velocity (the UI lets it fall) */
#define SCOPE_N 256u
extern int16_t eng_scope[SCOPE_N];     /* the last output samples, for the screen */
extern volatile uint32_t eng_scope_w;

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base);
void engine_render(int32_t *out_lr, uint32_t n);   /* ISR: n stereo frames, 24-bit in int32 */

/* parameter descriptors (UI) */
int engine_nvoices(int target);
int engine_nparams(int target, int voice);
const x0x_param_t *engine_param(int target, int voice, int i);
const char *engine_voice_name(int target, int voice);

/* main loop -> ISR */
void engine_set(int target, int voice, int i, int value);   /* queued; the sound_t mirror is the caller's */
uint32_t engine_queue_space(void);
uint32_t engine_queue_written(void);
uint32_t engine_queue_read(void);
int engine_strip_set(int strip, int index, int value);     /* 1 queued, 0 full/invalid */
uint32_t engine_strip_processing_mask(void);
const sound_strip_meter_t *engine_strip_meter(int strip); /* audio context only */
const sound_strip_config_t *engine_strip_config(int strip); /* audio context only */
void engine_out_loud(int on);          /* 1: the output at the codec's full scale (6 dB hotter than Felucca's) */
void engine_usb_full(int on);          /* 1: engine_render at full level, engine_volume the MASTER knob after */
void engine_volume(int32_t *out_lr, uint32_t n);   /* ISR, after engine_render (and the USB tap) */
int engine_phase_get(int field);
int engine_phase_set(int field,int value);
int engine_phase_busy(void);
unsigned engine_phase_config(void);
void engine_apply_sound(const sound_t *s);                  /* queue every value (load, init) */
void engine_sound_defaults(sound_t *s);                     /* each engine's power-on values */
void engine_sound_centre_drum_pans(sound_t *s);             /* every drum voice's PAN (its last pot) to centre */
void engine_drum(int kit, int voice, float vel);            /* play now (keys) */
void engine_bass_on(int part, int note, int accent, int slide);
void engine_bass_off(int part);
void engine_brk_live(int key, int down);
void engine_brk_loops(void);                                /* (re)read the A / B loops of the current pattern */
int engine_brk_slice(void);                                 /* slice sounding now, -1 none (UI) */
void engine_brk_state(int *slice, int *bank, int *div, int *running);
int engine_brk_outline(int which, uint8_t *peaks, int n);   /* the loop's peaks for the screen (main loop) */
/* motion (seq/motion.h): lanes play into the engine, never into the sound_t mirror */
int engine_motion_part(int target, int voice);              /* the part a parameter's lane follows */
int engine_motion_value(int lane);                          /* what the lane plays now, -1 none */
void engine_motion_rec(int lane);                           /* record a pass from the next step */
void engine_probability_clear(int lane); /* main, stopped transport reservation only */
void engine_motion_hold(int lane);                          /* the knob wins for a pass */
float engine_gr_db(void);                                   /* master compressor gain reduction (UI meter) */
void engine_master_format(int i, char *buf);                /* a master pot in its unit */
int engine_brk_nslots(void);                                /* built-in loops + user slots */
const char *const *engine_brk_slot_names(void);

int engine_midi_channel_allowed(int channel); /* saved pad channel remains dedicated */

/* Prototype clock API: accepted generation != applied role/status; policy0 is freeze only. */
int engine_clock_request(uint32_t protocol,unsigned role,unsigned source,unsigned policy,uint32_t *generation);
int engine_clock_status(uint32_t protocol,uint32_t words[10]); /* snapshot: protocol,generation,role,source,state,tickLo,tickHi,age,flags,pending */
int engine_clock_source_retire(uint32_t protocol,unsigned source,uint32_t *generation);
#ifdef X0X_FOLLOW_CONTROL
/* Local GLO control. The choice is volatile and the prior clock role is restored on enable. */
int engine_clock_input_set(int enabled);
int engine_clock_input_blocks(unsigned status);
/* Private volatile control; accepts only Legacy and USB Follow while stopped/master0. */
int engine_follow_request(uint32_t generation,uint32_t epoch,unsigned old_role_source,unsigned role,uint32_t *accepted);
void engine_follow_snapshot(uint32_t words[16]);
#endif


int engine_strip_restore(unsigned strip,const sound_strip_config_t *config);
/* Main-only, under an existing transport reservation. Prepare is the acceptance
 * boundary; after it succeeds, finish the journal then commit before releasing
 * the reservation. No other main producer may run between these calls. */
int engine_strip_restore_prepare(unsigned strip,const sound_strip_config_t *config);
void engine_strip_restore_commit(unsigned strip,const sound_strip_config_t *config);

#include "runtime_diagnostics.h"

void engine_timing_init(void);
void engine_timing_status(uint32_t words[10]);
int engine_timing_update(uint32_t rate,uint32_t expected_rate,uint32_t generation,uint32_t old_unit,uint32_t new_unit);

/* Private kick audition: volatile controls, no project/CC address changes. */
int engine_kick_get(int field);
int engine_kick_set(int field,int value);
const x0x_param_t *engine_kick_param(int field);

int engine_kick_restore(void);
int engine_kick_applied(int field);

int engine_kick_step_get(int pattern,int step);
int engine_kick_step_set(int pattern,int step,int tier);

int engine_kick_idle(void);

int engine_kick_recall_commit(void);

int engine_kick_current(int field);

int engine_kick_preset_reserve(void);
void engine_kick_preset_release(void);

#ifdef X0X_SYNTH_FADE_PROTOTYPE
/* Prototype main-producer API only; no existing CC bindings change.
 * op0 manual,1 solo,2 group; index22/23 for synths or0..3 for groups.
 * 1 queued,0 full,-1 invalid,-2 unavailable,-3 transitioning/exhausted. Status8 words snapshots
 * enabled,tick,manual,solo,desired groups,pending groups,written,consumed. */
int engine_performance_request(unsigned op,unsigned index,unsigned state);
int engine_performance_status(uint32_t words[8]);
int engine_performance_invalidate(void); /* reserved/stopped main only */
#endif

#ifdef X0X_DUAL_SYNTH_PROTOTYPE
unsigned engine_synth_config(unsigned synth);
int engine_synth_get(unsigned synth,int field);
int engine_synth_busy(unsigned synth);
int engine_synth_set(unsigned synth,int field,int value);
void engine_synth_refresh(unsigned synth);
#endif

#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
/* Private native fields enabled, low, high, last result.
 * Setter stopped/drained/selected-part idle. Stored in versioned SYN1; last result resets on engine/project reload. */
void engine_fold_reset(void); /* existing stopped project-load reservation only */
int engine_fold_get(unsigned part,int field);
int engine_fold_set(unsigned part,int enabled,int low,int high);
#endif

#ifdef X0X_ARP_PROTOTYPE
/* Versioned four-note source intent. Field5 reads runtime owner, never saved.
 * Stopped/drained/selected-part idle setter. No new CC/wire binding. */
int engine_synth_edit_begin(unsigned mask,int retire); /* retire1: stopped full project replacement only */
void engine_synth_edit_end(unsigned mask);
int engine_arp_get(unsigned part,int field);
int engine_arp_set(unsigned part,int enabled,const uint8_t notes[4]);
void engine_arp_reset(void); /* stopped project-load reservation only */
#endif

#ifdef X0X_NOTE_CONSTRAINTS
#include "../seq/note_constraints.h"
/* Private prototype: stopped, drained, no retained pad ownership.
 * NOTE_CONSTRAINTS_PROJECT stores canonical SYN1 state and publishes it through
 * guarded load/history/default boundaries. Otherwise this is runtime-only.
 * Callers own the UI gesture/dirty notification; no CC/wire/UI address is bound. */
int engine_pad_constraints_get(note_constraint_config *out);
int engine_pad_constraints_set(const note_constraint_config *config);
int engine_pad_constraints_generate(const note_constraint_config *proposal);
#endif

#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
/* Existing stopped load/history reservation; does not alter captured Note Offs. */
int engine_pad_constraints_restore(void);
void engine_pad_constraints_reset(void); /* project_defaults only; leaves captured old Note Off ownership intact */
#endif

#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
/* Private field schema0..6; no CC assignment. Snapshot14 words: seven config,
 * three captured notes, channel, pad status, logical playing, active count. */
int engine_pad_constraint_field(unsigned field,uint32_t *value);
int engine_pad_constraint_field_set(unsigned field,uint32_t value);
int engine_pad_constraint_snapshot(uint32_t words[14]);
#endif

#ifdef X0X_SCOPED_LOCKS_PROJECT
#include "../seq/scoped_notes.h"
enum { GEN_FORCE_KEY=1u, GEN_PLAYBACK_FOLLOW=2u };
int engine_generation_request(unsigned pattern,unsigned bass,unsigned block,unsigned mode,unsigned policy,uint32_t seed,sg_request *out,int *strict);
int engine_legacy_roll(unsigned pattern,unsigned bass,unsigned block,unsigned op,uint32_t seed,uint32_t *rng,bpart_t *out);
int engine_guard_generated(const bpart_t *base,const sg_request *q,const bpart_t *proposal,bpart_t *out);
int engine_generation_status(unsigned bass); /* last automatic roll:0 OK,1 invalid,2 empty,3 locked-note conflict */
int engine_generation_origin(unsigned bass); /* pattern0..31;255 means no automatic result */
#endif

#ifdef X0X_SOUND_RANDOMISATION
int engine_sound_edit_read(unsigned lane,unsigned field,unsigned index);
#endif

#ifdef X0X_ENGINE_PROFILES
int engine_profile_read(unsigned target,unsigned voice,unsigned index);
#endif

#ifdef X0X_STRIP_PROFILES
int engine_strip_profile_read(unsigned lane,sound_strip_config_t *out);
#endif

#ifdef X0X_VOICE_PROFILES
int engine_voice_profile_match(unsigned mask);
void engine_voice_profile_reset(unsigned fold_mask,unsigned arp_mask);
void engine_voice_profile_commit(const void *candidate,unsigned phase_mask,unsigned fold_mask,unsigned arp_mask);
#endif

#ifdef X0X_HYBRID_MOD_PROFILES
int engine_hybrid_mod_snapshot(unsigned mask,int kick,uint32_t words[3]);
void engine_hybrid_mod_commit(const void *candidate,unsigned mask,int kick,uint32_t sample);
#endif

#ifdef X0X_NOTE_DOMAIN_PROFILES
int engine_note_domain_ready(void);
void engine_note_domain_commit(const void *candidate,unsigned constraints,unsigned harmony,uint32_t patterns);
#endif

#ifdef X0X_TIMING_PROFILES
int engine_timing_profile_snapshot(uint32_t words[2]);
void engine_timing_profile_commit(const void *candidate);
#endif

#ifdef X0X_TEMPO_PROFILES
#include "tempo_owner.h"
int engine_tempo_profile_read(tempo_owner *out,uint32_t clock[2],int reserved);
void engine_tempo_profile_commit(const tempo_owner *value);
#endif

#ifdef X0X_ENGINE_SCRATCH_RAMTEXT
void engine_render_scratch_clear(void);
#endif

#ifdef X0X_AUTO_BREAK_PROTOTYPE
#include "auto_break_settings.h"
#endif
