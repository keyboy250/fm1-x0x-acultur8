#include "../dsp/control_size.h"
/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X user interface v2 (docs/plans/2026-10-03-ui.md): panel input, screens, the knob strip,
 * lists, questions, the readout, and the key lights.
 *
 * Grammar: ALGORITHM = part, PRESETS = pattern, SELECT = move (page / list row), KNOB 1-4 =
 * the four values in the knob strip (on every screen), SEL = open / run / yes, HOME = back.
 *
 * The screen is four bands (header, main top, main bottom, knob strip), each drawn into
 * Felucca's canvas and blitted only when its pixels changed: SPI time is the scarce thing.
 *
 * Keys: F3..G5; the 16 white keys are steps (HOME: patterns), the 11 black keys a drum
 * machine's tracks or the break's slice pads (HOME: part mutes). */
#include "x0x.h"
#ifdef X0X_808_RESTORE_OWNER
#include "../dsp/drum808.h"
#endif
#include "cc.h"
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_settings.h"
#include "performance_readback.h"
#endif
#include "../seq/rate_families.h"
#ifdef X0X_ARP_PROTOTYPE
#define ARP_UI_COLD POLY_COLD
#else
#define ARP_UI_COLD
#endif
#include "../dsp/fastmath.h"
#include "../dsp/hybrid_kick.h"
#include "../dsp/master.h"
#include "../dsp/bass303.h"                    /* BASS303_* (the 303's pages) */
#include "undo.c"

/* ================================================================ model === */
static const int8_t KEY_WHITE[NKEYS] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
static const int8_t KEY_BLACK[NKEYS] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9, -1, -1, 10, -1};
static uint8_t WHITE_KEY[16], BLACK_KEY[11];

enum { V_HOME, V_PART, V_GEN, V_FX, V_MIX, V_GLO, V_SONG, V_PERF, V_SEQ,
#ifdef X0X_MODULATION_PROJECT
 V_MOD,
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 V_CNST,
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 V_RLOCK,
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
 V_REVIEW,
#endif
 NVIEWS };
static const char *const VIEW_N[NVIEWS] = {"HOME", "", "TB-3PO", "FX", "MIX", "GLOBAL", "SONG", "PERF", "SEQ"
#ifdef X0X_MODULATION_PROJECT
 ,"MODULATION"
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 ,"PAD LIMITS"
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,"303 LOCKS"
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
 ,"COMPOSITION"
#endif
};
static const uint16_t PART_COL[NPARTS] = {RGB(255, 150, 40), RGB(255, 72, 64), RGB(130, 240, 90), RGB(70, 205, 255),
                                          RGB(214, 120, 255)};
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static const char *const PART_N[NPARTS] = {"PS-909", "PS-808", "SYNTH 1", "SYNTH 2", "BREAK"};
#else
static const char *const PART_N[NPARTS] = {"PS-909", "PS-808", "303A", "303B", "BREAK"};
#endif
/* Visible parts only. NPARTS and every saved/wire ID remain unchanged. */
#ifdef X0X_SYNTH_DRUM_FIRMWARE
#define UI_PARTS PART_BRK
#define UI_SAMPLER_IF if (UI_PARTS > PART_BRK)
#define UI_SAMPLER_AND UI_PARTS > PART_BRK &&
#else
#define UI_PARTS NPARTS
#define UI_SAMPLER_IF
#define UI_SAMPLER_AND
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static const char *const PART_S[NPARTS] = {"PS-909", "PS-808", "Syn1", "Syn2", "BRK"};
#else
static const char *const PART_S[NPARTS] = {"PS-909", "PS-808", "303A", "303B", "BRK"};   /* 4 chars: lane labels */
#endif

/* overlays drawn over the main area */
enum { O_NONE, O_LIST, O_ASK };
enum { ACT_NONE, ACT_SAVE, ACT_CLEAR_PART, ACT_CLEAR_PAT, ACT_COPY, ACT_RESET, ACT_ABOUT, ACT_SONG_INS,
       ACT_SONG_DEL, ACT_SONG_CLR, ACT_PERF, ACT_PERF_TEST, ACT_BLOCK_DUP, ACT_BLOCK_NOTES, ACT_BLOCK_QUEUE, ACT_BLOCK_DEL, ACT_UNDO, ACT_SCOPED_PASTE, ACT_COPY_SEQUENCES, ACT_GENERATE_CONSTRAINED, ACT_GENERATE_DRUM, ACT_VARIATION_ARM, ACT_VARIATION_OFF, ACT_FREEZE_COMMIT,ACT_KICK_STORE,ACT_KICK_RECALL
#ifdef X0X_SYNTH_FADE_PROTOTYPE
, ACT_MUTES, ACT_MUTES_UNDO, ACT_MUTES_REDO, ACT_MUTES_SAVE
#endif
#ifdef X0X_MODULATION_PROJECT
 ,ACT_MODULATION
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 ,ACT_CONSTRAINTS
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,ACT_RLOCK
#endif
#ifdef X0X_EUCLIDEAN_PROJECT
 ,ACT_EUCLIDEAN
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 ,ACT_AUTOMATIC,ACT_AUTOMATIC_UNDO,ACT_AUTOMATIC_REDO
#endif
#ifdef X0X_NAMED_GROUPS
 ,ACT_MNAME,ACT_MNAME_APPLY,ACT_MNAME_CANCEL
#endif
};

enum { ACT_INTRO_128 = 120, ACT_FREEZE_VOICE, ACT_FREEZE_ALL };
extern int engine_intro_128_load(void);

#ifdef X0X_COMPOSITION_REVIEW_UI
enum {ACT_REVIEW=128,ACT_REVIEW_PREVIEW,ACT_REVIEW_CHANGES,ACT_REVIEW_REASONS,ACT_REVIEW_APPLY,ACT_REVIEW_PREV,ACT_REVIEW_NEXT,ACT_REVIEW_CAUSE,ACT_REVIEW_UNDO,ACT_REVIEW_REDO,ACT_REVIEW_CLOSE};
#endif
typedef struct {
    uint8_t view, part, prev_view;
    uint8_t sel[NKIT];
    uint8_t page[NVIEWS][NPARTS];
    uint8_t spage;                     /* the 16 steps the white keys show: 0 = 1-16 .. 3 = 49-64 */
    uint8_t pbank;                     /* the 16 patterns HOME's white keys choose: 0 = 1-16, 1 = 17-32 */
    uint8_t mixsel;                    /* MIX's PARTS: the part the knobs set (black keys 1-5) */
    int8_t oct;
    uint8_t rec;
    uint8_t freeplay[NBASS];           /* SEQ > FREE PLAY: the keys play the 303, nothing written (not saved) */
    uint8_t wpos[NBASS];
    int8_t held_step;
    uint8_t step_edited;
    uint8_t live_overlay;              /* session-only switch; fills existing alignment padding */
    #ifdef X0X_INPUT_SCAN_TIMING
    uint32_t step_generation;
    #ifdef X0X_INPUT_EVENT_DELIVERY
    uint32_t step_generation_owner[4];
    #endif
    #endif
    uint32_t step_t0;                  /* when the held 303 step went down: a tap toggles, a hold does not */
    uint8_t step_preview;              /* the held step is sounding (only while stopped) */
    uint8_t step_created;              /* the press turned the held step on (its release keeps it) */
    int8_t brk_held;                   /* BREAK: the white key (16th) held, -1 none */
    int8_t hold_step;                  /* a drum machine: the step (white key) held, -1 none */
    uint8_t hold_created, hold_used, cc_mode; /* CC diagnostics uses existing alignment padding */   /* drums / BREAK: the press turned the step on; a knob or a slice used it */
    #ifdef X0X_INPUT_SCAN_TIMING
    uint32_t hold_generation;
    #ifdef X0X_INPUT_EVENT_DELIVERY
    uint32_t hold_generation_owner[4];
    #endif
    #endif
    uint32_t hold_t0;                  /* when it went down (a tap takes an old step off) */
    uint16_t brk_pinkeys;              /* BREAK: black keys used to give a held step its slice (their release is not live) */
    uint8_t gen_stale[NBASS];          /* TB-3PO's knobs changed since the line was written */
    uint32_t btn, keys, btn_used;
    int8_t chain_first;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* quick detents in a row (acceleration waits for a spin) */
    char msg[28];
    uint32_t msg_until;
    int8_t touched;                    /* knob cell being turned (4 = tempo), -1 none */
    uint32_t touch_until;
    uint8_t overlay;
    uint8_t list_sel, list_top, list_n;
    uint8_t ask_act;
    uint32_t ask_arg;
    char ask_q[2][28];
    uint32_t frame;
    uint32_t dirty;
    uint32_t act_t;                    /* the last time anything was touched (autosave waits for quiet) */
    uint32_t saved_t;                  /* the last autosave */
    uint8_t last_autosave;             /* AUTOSAVE was just switched off: one more, which keeps that */
    uint8_t help;                      /* the help card on screen: its button + 1, 0 none */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last encoder turn */
#ifndef X0X_MAIN_SAMPLER_SEPARATION
    uint8_t outline[232];              /* the break loop's outline */
    uint8_t outline_ok, outline_slot;
#endif
    uint8_t song_sel;                  /* the SONG screen's bar */
#ifdef X0X_EUCLIDEAN_PROJECT
    uint8_t euclidean[3]; /* transient Hits, Rotation, Scope; not stored */
#endif
    uint8_t drum_gen[4];                 /* density, positions, anchor, seed index; transient */
    uint8_t gen_mode[NBASS];           /* constrained generation page; transient, not project data */
} ui_t;
static ui_t ui;
#ifdef X0X_MAIN_SAMPLER_SEPARATION
#define UI_OUTLINE_INVALIDATE() ((void)0)
#else
#define UI_OUTLINE_INVALIDATE() (ui.outline_ok = 0)
#endif

static uint8_t copy_config[4] = {0,1,0,0}; /* source/destination patterns and parts; UI only */
static uint32_t edit_fingerprint,edit_epoch;
static POLY_COLD void copy_native_action(int confirm,int arg);
static POLY_COLD void generate_native_action(int confirm,int arg);
static POLY_COLD void drum_generate_native_action(int confirm,int arg);
#ifdef X0X_EUCLIDEAN_PROJECT
static uint32_t euclidean_revision,euclidean_queue;
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
#ifndef X0X_MAIN_SAMPLER_SEPARATION
#error Main Euclidean scope requires main sampler separation
#endif
#define EUCLIDEAN_SCOPE_MAX 4
#define EUCLIDEAN_SCOPE_HELP "24 MAIN SOUND LANES"
static const char *const euclidean_scopes[]={"ONE","PS-909","PS-808","SYNTHS","ALL"};
static const char *const euclidean_scope_help[]={"HITS ROTATE LENGTH RATE","NEXT PAGE: SOUND SCOPE","24 MAIN SOUND LANES","CONFIRM REPLACEMENT; HOME: NO","C L T: CHANGES LOCK TIES"};
#else
#define EUCLIDEAN_SCOPE_MAX 5
#define EUCLIDEAN_SCOPE_HELP "ALL+U1: USER1 GATES TOO"
static const char *const euclidean_scopes[]={"ONE","PS-909","PS-808","SYNTHS","ALL","ALL+U1"};
#endif
static POLY_COLD void euclidean_native_action(int confirm,int arg);
static int euclidean_page(void);
#ifdef X0X_EUCLIDEAN_LIVE_UI
#ifndef X0X_EUCLIDEAN_LIVE
#error Private live UI requires the live scheduler
#endif
static int euclidean_live_ui_button(int b);
static void euclidean_live_ui_poll(void);
static void euclidean_live_ui_reset(void);
static void euclidean_live_ui_footer(const char **a,const char **b,const char **c);
static const char *const euclidean_live_help[]={"HITS ROTATE LENGTH RATE","NEXT PAGE: SOUND SCOPE",EUCLIDEAN_SCOPE_HELP,"OCT-: BEAT / OCT+: BAR","SEL: ARM READY PREVIEW","HOME: CANCEL LIVE EDIT","C L T: CHANGES LOCK TIES"};
#endif

#else
#define euclidean_page() 0
#endif
static POLY_COLD void variation_native_action(int confirm,int off,int arg);
static int variation_control(int field);
static int variation_set_control(int field,int value);
static void capture_native_action(int commit,int confirm,int arg);
#ifdef X0X_COMPOSITION_REVIEW_UI
static const x0x_param_t *review_desc(unsigned field);
static int review_get(unsigned field);
static void review_set(unsigned field,int value);
static int review_action(int act);
static void review_pages(void);
static void review_tick(void);
static void review_reset(void);
static void review_draw(int band);
static unsigned review_speak(unsigned first);
static int review_announce(int where,uint32_t now);
static uint32_t review_revision(void);
#ifdef X0X_COMPOSITION_STAGING
static void review_stage_reset(void);
#endif
#endif
static int capture_page(void);
static uint8_t any_button;             /* a button has been pressed since power-on (the footer's first line) */
#define FOOT_GAP 7                     /* between the footer's parts */
#ifdef X0X_HELP_TEXT_PACK
static uint16_t footer_text(char rows[3][40],const char **a,const char **b,const char **c);
#define FOOTER_STORAGE(a,b,c) char footer_rows[3][40];const char *a,*b,*c
#define FOOTER_TEXT(a,b,c) footer_text(footer_rows,&a,&b,&c)
#define FOOTER_KEY(a,b,c) footer_text_key(a,b,c)
#else
static uint16_t footer_text(const char **a, const char **b, const char **c);
#define FOOTER_STORAGE(a,b,c) const char *a,*b,*c
#define FOOTER_TEXT(a,b,c) footer_text(&a,&b,&c)
#define FOOTER_KEY(a,b,c) ((uintptr_t)(a)^((uintptr_t)(b)<<3)^((uintptr_t)(c)<<7))
#endif

/* something the project keeps changed: SAVE (or the autosave) has work to do */
#ifdef X0X_INPUT_EVENT_DELIVERY
static volatile uint32_t ui_input_epoch;
static void ui_input_retire(void){if(ui_input_epoch!=UINT32_MAX)ui_input_epoch++;plat_input_events_retire();}
#endif
static void mark_dirty(void) { ui.dirty = 1; variant_changed(); }

/* the encoders, read for the UI: a turn counts as being touched (the autosave waits for quiet) */
static int32_t enc(int role)
{
    int32_t v = plat_enc(role);
    if (v) {
#ifdef X0X_COMPOSITION_STAGING
        review_stage_reset();
#endif
        ui.act_t = ui.turn_t = plat_ms();
    }
    return v;
}

/* PERF (the performance screen and its test; see "performance" below) */
enum { PT_IDLE = -1, PT_DONE = 3 };
static struct {
    uint32_t t_ms, ticks, cyc, frames, prof[ENG_PROF_N], st[3];
    uint16_t mhz10;                    /* the CPU clock x 10; 0 = not known (no cycle counter) */
    uint8_t load, peak, stalls_on, have;
    uint16_t stage[ENG_PROF_N];        /* each stage's share of the CPU, x 10 (%) */
    uint16_t cps;                      /* the render's cycles per sample (cycle counter only) */
    uint8_t stall[3];                  /* fetch / read / write stall cycles, % */
    int8_t test, phase;                /* test: PT_IDLE, a scenario 0..2, PT_DONE (when phase is 4);
                                        * phase: 0 stop, 1 settle, 2 measure, 3 put back, 4 done */
    uint32_t test_t0;
    uint32_t cc_stop_epoch;            /* main-owned CC job guard; MAX = legacy/no CC job */
    uint16_t res_load[3], res_cps[3];  /* per scenario: the render's share x 10, cycles per sample */
    uint8_t res_peak[3];
    pattern_t *pat;                    /* what the test changes, to put back */
    uint8_t ppat[NPARTS], song_on, ca, cb;
    uint32_t mute;
    float bpm;
} perf = {.test = PT_IDLE, .cc_stop_epoch = UINT32_MAX};

static pattern_t *pat_of(int part) { return &proj.pat[seq.ppat[part]]; }
static pattern_t *cur_pat(void) { return pat_of(ui.part); }    /* the pattern the part on screen plays */
static bstep_t ui_bass_at(const bpart_t *bp,int step)
{unsigned b=ui.part==PART_303B;return long_bass_at(bp,seq.ppat[NKIT+b],b,(unsigned)step);}
static int ui_bass_store(bpart_t *bp,int step,bstep_t value)
{
    unsigned b=ui.part==PART_303B;
    if((unsigned)step<NSTEPS){bp->step[step]=value;return 1;}
    return !seq.playing && long_bass_put(seq.ppat[NKIT+b],b,(unsigned)step,value);
}
static int ui_bass_length(int b){return (int)long_length(seq.ppat[NKIT+b],NKIT+b,pat_of(NKIT+b)->bass[b].len);}
static POLY_COLD int ui_drum_length(const pattern_t *p,int kit,int voice)
{unsigned pattern=(unsigned)(p-proj.pat);
 return (int)long_length(pattern,kit,(proj.variant.arrangement.flags&POLY_FLAG)?
  poly_length(proj.pat,(const uint8_t *)&proj.sound,pattern,kit*11+voice):p->drum[kit].len);}
static POLY_COLD int ui_break_slice(const brkpart_t *bp,int step)
{return (proj.variant.arrangement.flags&POLY_FLAG)?poly_break_slice(proj.pat,(const uint8_t *)&proj.sound,seq.ppat[TRK_BRK],step):bp->slice[step];}

static int part_view(void) { return ui.view == V_PART || ui.view == V_SEQ || ui.view == V_GEN
#ifdef X0X_MODULATION_PROJECT
 ||ui.view==V_MOD
#endif
; }
static int steps_view(void) { return ui.view == V_PART || ui.view == V_SEQ; }   /* the keys are the part's steps */
static song_t *song(void) { return &proj.arr.song; }
static int is_303(void) { return ui.part == PART_303A || ui.part == PART_303B; }
static int is_drum(void) { return ui.part == PART_909 || ui.part == PART_808; }
static int bidx(void) { return ui.part == PART_303B ? 1 : 0; }
static int kbd_on(void) { return is_303() &&
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 ui.view!=V_CNST &&
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ui.view!=V_RLOCK &&
#endif
#endif
#ifdef X0X_MODULATION_PROJECT
 ui.view!=V_MOD &&
#endif
 (ui.rec || ui.freeplay[bidx()]); }   /* the keys a keyboard */
static uint8_t kbd_held_note[NBASS];
static int held_note_of(const bpart_t *bp, int s);
static void sp_step(int s, int accent);       /* a step put on / off, to a screen reader */

/* ============================================================ text helpers === */
/* Share this cold text-copy loop across drawing/control paths to conserve XIP. */
static POLY_COLD char *put_s(char *b, const char *s)
{
    while (*s)
        *b++ = *s++;
    *b = 0;
    return b;
}
static ARP_UI_COLD char *put_i(char *b, int v)
{
    char t[12];
    int n = 0, neg = v < 0;
    uint32_t u = (uint32_t)(neg ? -v : v);
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}
static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static POLY_COLD char *put_note(char *b, int n)
{
    b = put_s(b, NOTE_N[(n % 12 + 12) % 12]);
    return put_i(b, n / 12 - 1);
}
static ARP_UI_COLD char *put_hex(char *b, uint32_t v, int digits)
{
    int i;
    for (i = digits - 1; i >= 0; i--)
        *b++ = "0123456789ABCDEF"[(v >> (4 * i)) & 15u];
    *b = 0;
    return b;
}

static POLY_COLD void say_as(const char *a, const char *b, uint32_t flags)
{
    char *q = ui.msg, *end = ui.msg + sizeof(ui.msg) - 1;
    const char *read = a;
    while (*read && q < end)
        *q++ = *read++;
    if (b) {
        read = b;
        while (*read && q < end)
            *q++ = *read++;
    }
    *q = 0;
    ui.msg_until = plat_ms() + 1300u;
    ann_say(a, b, flags);                         /* and to a screen reader (announce.c) */
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }

static int arrangement_panel_locked(void)
{
    return ((proj.variant.arrangement.flags | seq.arrangement.flags) & ARR_ENABLED) != 0;
}
static int bridge_native_block(int kind,int value,int part);
static void bridge_native_action(int act);
static void bridge_history_remap(unsigned structural,int redo);
static int arrangement_panel_refuse(void)
{
    if (!arrangement_panel_locked()) return 0;
    say("ARRANGEMENT: EDIT IN LAB", 0);
    return 1;
}

/* =============================================================== param refs === */
enum { R_NONE, R_ENG, R_SWING, R_DLEN, R_DRATE, R_BLEN, R_BRATE, R_BDIR, R_BTRANS, R_GEN, R_BRKSET,
       R_BRKSLOT, R_TEMPO, R_ACCENT, R_CLKOUT, R_NOTEOUT, R_PALETTE, R_KEYLED, R_KEYSOUND, R_AUTOSAVE, R_ACT, R_SBAR, R_SPAT,
       R_SLEN, R_STALLS, R_HDR, R_TAPE, R_MIDICH, R_OUTLOUD, R_SREP, R_BATT, R_USBFULL, R_FREEPLAY, R_RATEENABLE, R_RATEFAMILY, R_RATEBOUNDARY, R_RATEHYST, R_RATEEXACT, R_STRIP, R_STRIPFLAG, R_STRIPDEFAULT, R_CORES, R_BMODE, R_BDEGREE, R_BMUTE, R_AKEY, R_ASCALE, R_AFOLLOW, R_COPYCFG, R_NEWGEN, R_DRUMGEN, R_VARIATION, R_CAPTURE, R_RANDOM, R_SYNCMODE, R_SYNCLOCAL, R_CCMODE, R_PHASE, R_KICK, R_KPRESET, R_KVEL, R_CLKIN
#ifdef X0X_SYNTH_FADE_PROTOTYPE
, R_MCFG, R_MSTATE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
, R_FOLD
#ifdef X0X_ARP_PROTOTYPE
, R_ARP
#endif
#endif
#endif
#ifdef X0X_MODULATION_PROJECT
 ,R_MOD,R_MODSTAT
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 ,R_CNST
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,R_RLOCK
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
 ,R_REVIEW
#endif
#ifdef X0X_EUCLIDEAN_PROJECT
 ,R_EUCLIDEAN
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 ,R_AUTOMATIC
#endif
#ifdef X0X_NAMED_GROUPS
 ,R_MNAME
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 ,R_LEVOICE
#endif
#ifdef X0X_HOME_FILTER_FINE
 ,R_FINECLICKS
#endif
 ,R_SACTIVE
};   /* R_TAPE: FX's one-knob TAPE (DIGI .. worn tape) */          /* R_HDR: a list's section header (a = its group), never selected */
/* Four logical bytes; scalar helper ABI avoids aggregate copy temporaries.
 * Explicit unsigned casts preserve the original uint8_t initializer behavior. */
typedef uint32_t pref_t;
#define PR(k,a,b,c) ((pref_t)(uint8_t)(k) | ((pref_t)(uint8_t)(a)<<8) | ((pref_t)(uint8_t)(b)<<16) | ((pref_t)(uint8_t)(c)<<24))
#define P_KIND(r) ((uint8_t)(r))
#define P_A(r) ((uint8_t)((r)>>8))
#define P_B(r) ((uint8_t)((r)>>16))
#define P_C(r) ((uint8_t)((r)>>24))
typedef char pref_reference_size_4[(sizeof(pref_t)==4)?1:-1];
#define NONE PR(R_NONE, 0, 0, 0)

static const char *const RATE_N[] = {"1/16", "1/16T", "1/32", "1/8T", "1/4", "1/8", "1/4T", "1/32T"};
static const char *const EXP_RATE_N[]={"1/16","1/16T","1/32","1/8T","1/4","1/8","1/4T","1/32T","1/1","1/2","1/64","1/1D","1/2D","1/4D","1/8D","1/16D","1/32D","1/64D","1/1T","1/2T","1/64T","2/1","3/1","4/1","6/1","8/1","12/1","16/1","32/1"};
static const char *const RATE_FAMILY_N[]={"STRAIGHT","STR+DOTTED","STR+TRIPLET","ALL"},*const RATE_BOUNDARY_N[]={"STEP","BAR+STEP"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t RATE_CONFIG_P[]={{2398,26},{2412,160},{1258,20},{1684,123}};
#else
x0x_param_t RATE_CONFIG_P[]={{"EXPAND",1,0,0},{"FAMILY",3,0,RATE_FAMILY_N},{"BOUNDARY",1,0,RATE_BOUNDARY_N},{"HYST CC",2,0,0}};
#endif

static const char *const SYNC_MODE_N[]={"ALL","STRAIGHT"},*const SYNC_LOCAL_N[]={"GLOBAL","STRAIGHT","STR+TRIPLET","ALL"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t SYNC_MODE_P={105,6},SYNC_LOCAL_P={110,154};
#else
x0x_param_t SYNC_MODE_P={"SYNC RATE MODE",1,0,SYNC_MODE_N},SYNC_LOCAL_P={"RATE MODE",3,0,SYNC_LOCAL_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t EXP_RATE_P={777,148};
#else
x0x_param_t EXP_RATE_P={"RATE",RF_COUNT-1,0,EXP_RATE_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t POLY_RATE_P={777,196};
#else
x0x_param_t POLY_RATE_P={"RATE",7,0,RATE_N};
#endif

static const char *const DIR_N[] = {"FWD", "REV", "PING", "RND"};
static const char *const CCMODE_N[]={"FULL","SIMPLE","OFF"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t CCMODE_P={1580,114};
#else
x0x_param_t CCMODE_P={"CC MODE",2,0,CCMODE_N};
#endif

static const char *const ONOFF_N[] = {"OFF", "ON"};
static const char *const ROOT_N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const THEME_N[] = {"GREEN", "AMBER", "CYAN", "RED", "MONO"};
enum { GEN_SCALE, GEN_KEY, GEN_CHORD, GEN_BOTH, GEN_FREE, GEN_MODES };
static const char *const GEN_MODE_N[]={"GEN","KEY","CHORD","BOTH","FREE"};
static const char *const GEN_MODE_LONG[]={"GENERATOR SCALE","PROJECT KEY/SCALE","BLOCK CHORD","SCALE + BLOCK CHORD","FREE CHROMATIC"};
static const char *const DR_POS_N[]={"ALL","EVEN","ODD","OFFBT"};
static const char *const DR_AN_N[]={"NONE","BEAT","BACK","KEEP","B.LCK","S.LCK"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t DRUMGEN_P[]={{3737,33},{3502,150},{2216,180},{1073,141}};
#else
x0x_param_t DRUMGEN_P[]={{"DENS",100,50,0},{"STEPS",DR_POS_COUNT-1,0,DR_POS_N},
    {"ANCHOR",DR_AN_COUNT-1,0,DR_AN_N},{"SEED",255,0,0}};
#endif

static const char *const VAR_EVERY_N[]={"2","4","8"},*const VAR_LOCK_N[]={"NONE","BEAT","BACK","BOTH"};
static const char *const VAR_MODE_N[]={"TOGGL","ADD","DROP"},*const VAR_SHAPE_N[]={"SAME","EVOLV","NATRL"},*const VAR_RANGE_N[]={"ALL","LAST4","LAST8","LAST16"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t VAR_P[]={{3316,124},{2279,202},{276,162},{1073,141},{115,122},{1112,19},{1710,151}};
#else
x0x_param_t VAR_P[]={{"EVERY",2,1,VAR_EVERY_N},{"CHANGE",8,2,0},{"LOCK",3,3,VAR_LOCK_N},{"SEED",255,0,0},
    {"MODE",2,0,VAR_MODE_N},{"SHAPE",2,0,VAR_SHAPE_N},{"RANGE",3,0,VAR_RANGE_N}};
#endif

#ifdef X0X_PARAM_DICTIONARY
static const xp_dynamic_t VAR_SHAPE_P={{1112,255},2,0,VAR_SHAPE_N};
#endif
static const char *const BVAR_MODE_N[]={"NEAR","UP","DOWN"};
static uint8_t kick_slot X0X_POOL;
static void ask(int act,int arg,const char *q1,const char *q2);
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t KPRESET_P[]={{1018,103},{815,26},{501,26}};
#else
x0x_param_t KPRESET_P[]={{"KICK SLOT",15,0,0},{"STORE KICK",1,0,0},{"RECALL KICK",1,0,0}};
#endif

#ifdef X0X_HOME_FILTER_FINE
/* Tagged use of the retired brightness byte: legacy values retain default1;
 * no project size, offsets or pattern contents change. */
static const uint8_t fine_steps[]={1,2,5,10};
static POLY_COLD unsigned fine_index(void){unsigned n=(unsigned)proj.set.rsv_bright-160u;return n<4?n:0;}
static int8_t fine_clicks;
static POLY_COLD int fine_active(void){return ui.view==V_HOME&&ui.overlay==O_NONE&&ui.btn==(1u<<B_SEL);}
#endif
static const char *const KVEL_N[]={"AUTO","LOW","MID","HIGH"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t KVEL_P={1510,152};
#else
x0x_param_t KVEL_P={"STEP VEL",3,0,KVEL_N};
#endif

static uint8_t random_opts[2] X0X_POOL; /* length0=KEEP; step0=ALL; stopped confirmation only */
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t RANDOM_P[]={{3502,193},{1253,193}};
#else
x0x_param_t RANDOM_P[]={{"STEPS",NSTEPS,0,0},{"STEP",NSTEPS,0,0}};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t CAPTURE_P={1519,166};
#else
x0x_param_t CAPTURE_P={"STORE TO",NPAT-1,6,0};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t BVAR_MODE_P={1974,116};
#else
x0x_param_t BVAR_MODE_P={"PITCH",2,0,BVAR_MODE_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t NEWGEN_P[]={{68,168},{275,111}};
#else
x0x_param_t NEWGEN_P[]={{"NOTES",GEN_MODES-1,0,GEN_MODE_N},{"BLOCK",NSONG-1,0,0}};
#endif

enum { G_DENS, G_ACC, G_SLIDE, G_OCTS, G_ROOT, G_SCALE, G_BASE, G_MUT, NGEN };
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t GEN_P[NGEN] ={{3737,36},{2195,32},{3490,30},{3872,129},{3912,38},{1012,179},{2608,174},{2566,105}};
#else
x0x_param_t GEN_P[NGEN] = {
    {"DENS", 100, 70, 0}, {"ACCENT", 100, 40, 0}, {"SLIDE", 100, 25, 0}, {"OCTS", 2, 1, 0},
    {"ROOT", 11, 9, ROOT_N}, {"SCALE", TB3PO_NSCALES - 1, 0, TB3PO_SCALE_NAMES}, {"OCTAVE", 4, 1, 0},
    {"MUTATE", 16, 0, 0},
};
#endif

enum { SQ_SWING, SQ_DLEN, SQ_DRATE, SQ_BLEN, SQ_BRATE, SQ_BDIR, SQ_BTRANS, SQ_TEMPO, SQ_ACCENT, SQ_CLK, SQ_NOTES,
       SQ_THEME, SQ_KEYLED, SQ_KEYSOUND, SQ_AUTOSAVE, NSQ };
static const char *const KEYSOUND_N[] = {"STOPPED", "ALWAYS"};
static const char *const LIGHTS_N[] = {"OFF", "ON", "KEYS"};   /* ON: the keys, and the unlit buttons glow */
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t SEQ_P[NSQ] ={{3520,28},{1269,192},{777,149},{1269,192},{777,149},{4089,153},{3084,177},{3544,143},{2195,96},{918,27},{1098,14},{3550,172},{2531,126},{998,21},{1240,27}};
#else
x0x_param_t SEQ_P[NSQ] = {
    {"SWING", 100, 0, 0}, {"LENGTH", NSTEPS - 1, 15, 0}, {"RATE", 3, 0, RATE_N}, {"LENGTH", NSTEPS - 1, 15, 0},
    {"RATE", 3, 0, RATE_N}, {"DIR", 3, 0, DIR_N}, {"TRANSP", 48, 24, 0}, {"TEMPO", 255, 105, 0},
    {"ACCENT", 127, 88, 0}, {"CLOCK OUT", 1, 1, ONOFF_N}, {"NOTES OUT", 1, 0, ONOFF_N}, {"THEME", 4, 1, THEME_N},
    {"LIGHTS", 2, 1, LIGHTS_N}, {"KEY SOUND", 1, 0, KEYSOUND_N},
    {"AUTOSAVE", 1, 1, ONOFF_N},
};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t ACT_P[] ={{21,1},{320,1},{74,1},{148,1},{255,1},{162,1},{888,1},{672,1},{639,1},{628,1},{465,1},{176,1},{40,1},{57,1},{489,1},{268,1},{3952,1},{22,1},{1,1}};
#else
x0x_param_t ACT_P[] = {
    {"", 0, 0, 0}, {"SAVE PROJECT", 0, 0, 0}, {"CLEAR THIS PART", 0, 0, 0}, {"CLEAR PATTERN", 0, 0, 0},
    {"COPY PATTERN", 0, 0, 0}, {"FACTORY RESET", 0, 0, 0}, {"ABOUT X0X", 0, 0, 0}, {"INSERT BAR", 0, 0, 0},
    {"DELETE BAR", 0, 0, 0}, {"CLEAR SONG", 0, 0, 0}, {"PERFORMANCE", 0, 0, 0}, {"RUN PERF TEST", 0, 0, 0},
    {"DUP AS VARIATION",0,0,0}, {"EDIT BLOCK NOTES",0,0,0}, {"QUEUE BLOCK",0,0,0}, {"DELETE BLOCK",0,0,0},
    {"UNDO",0,0,0}, {"PASTE KEEP ACC/SW",0,0,0}, {"COPY/PASTE SEQUENCES",0,0,0},
};
#endif

/* Scope IDs are transient UI choices, never stored or sent over MIDI. */
enum { PCOPY_303A=23, PCOPY_303B, PCOPY_COUNT };
static const char *const COPY_SCOPE_N[] = {
    "ALL PARTS",
    "PS-909 KICK","PS-909 SNARE","PS-909 LOW TOM","PS-909 MID TOM","PS-909 HIGH TOM",
    "PS-909 RIMSHOT","PS-909 CLAP","PS-909 CL HAT","PS-909 OP HAT","PS-909 CRASH","PS-909 RIDE",
    "PS-808 KICK","PS-808 SNARE","PS-808 LOW TOM","PS-808 MID TOM","PS-808 HIGH TOM",
    "PS-808 RS/CLAVE","PS-808 CP/MARACAS","PS-808 COWBELL","PS-808 CYMBAL","PS-808 OP HAT","PS-808 CL HAT",
    "303 A","303 B"
};
static int pc_scope_part(int scope)
{return scope<PCOPY_303A?(scope-1)/NDRUM:scope-21;}
static int pc_scope_voice(int scope)
{return scope<PCOPY_303A?(scope-1)%NDRUM:scope-PCOPY_303A;}
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t COPY_P[] ={{928,164},{760,165},{537,136}};
#else
x0x_param_t COPY_P[] = {{"COPY FROM",31,0,0},{"PASTE INTO",31,1,0},{"SOURCE PART",PCOPY_COUNT-1,0,COPY_SCOPE_N}};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t COPY_DST_P[] ={{938,0},{938,134},{938,3}};
#else
x0x_param_t COPY_DST_P[] = {{"DEST PART",0,0,COPY_SCOPE_N},{"DEST PART",21,0,COPY_SCOPE_N+1},{"DEST PART",1,0,COPY_SCOPE_N+PCOPY_303A}};
#endif

static int pc_group(int scope){return !scope?0:scope<PCOPY_303A?1:2;}
static int pc_first(int scope){return !scope?0:scope<PCOPY_303A?1:PCOPY_303A;}
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static const char *const COPY_SHORT_N[]={"ALL","PS-909 BD","PS-909 SD","PS-909 LT","PS-909 MT","PS-909 HT","PS-909 RS","PS-909 CP","PS-909 CH","PS-909 OH","PS-909 CR","PS-909 RD","PS-808 BD","PS-808 SD","PS-808 LT","PS-808 MT","PS-808 HT","PS-808 RS","PS-808 CP","PS-808 CB","PS-808 CY","PS-808 OH","PS-808 CH","SYNTH 1","SYNTH 2"};
#else
static const char *const COPY_SHORT_N[]={"ALL","PS-909 BD","PS-909 SD","PS-909 LT","PS-909 MT","PS-909 HT","PS-909 RS","PS-909 CP","PS-909 CH","PS-909 OH","PS-909 CR","PS-909 RD","PS-808 BD","PS-808 SD","PS-808 LT","PS-808 MT","PS-808 HT","PS-808 RS","PS-808 CP","PS-808 CB","PS-808 CY","PS-808 OH","PS-808 CH","303 A","303 B"};
#endif
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t STALLS_P ={2818,14};
#else
x0x_param_t STALLS_P = {"STALLS", 1, 0, ONOFF_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MIDICH_P[NPARTS] ={{429,106},{393,107},{190,108},{203,109},{134,110}};
#else
x0x_param_t MIDICH_P[NPARTS] = {   /* 0 = OFF (no notes in or out), 1-16 */
    {"PS-909 MIDI CH", 16, 10, 0}, {"PS-808 MIDI CH", 16, 11, 0}, {"303A MIDI CH", 16, 2, 0}, {"303B MIDI CH", 16, 3, 0},
    {"BREAK MIDI CH", 16, 4, 0}};
#endif

static const char *const OUT_N[] = {"NORMAL", "LOUD"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t OUT_P ={2615,13};
#else
x0x_param_t OUT_P = {"OUTPUT", 1, 0, OUT_N};
#endif

static const char *const USBA_N[] = {"FOLLOWS KNOB", "FULL"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t USBA_P ={1138,10};
#else
x0x_param_t USBA_P = {"USB AUDIO", 1, 0, USBA_N};
#endif

static const char *const CORES_N[] = {"ON", "OFF"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t CORES_P ={1186,15};
#else
x0x_param_t CORES_P = {"2ND CORE", 1, 0, CORES_N};
#endif
   /* proj.set.one_core: at the next power-on */
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t LIVE_OVERLAY_P ={1780,14};
#else
x0x_param_t LIVE_OVERLAY_P = {"OVERLAY", 1, 0, ONOFF_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t FREEPLAY_P ={958,14};
#else
x0x_param_t FREEPLAY_P = {"FREE PLAY", 1, 0, ONOFF_N};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t SREP_P ={2720,200};
#else
x0x_param_t SREP_P = {"REPEAT", 7, 0, 0};
#endif
    /* the bar plays 1-8 times */
static const char *const BATT_N[] = {"EMPTY", "1/3", "2/3", "FULL", "USB POWER", "..."};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t BATT_P ={1572,178};
#else
x0x_param_t BATT_P = {"BATTERY", 5, 0, BATT_N};
#endif
   /* read only (plat_battery) */
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t SONG_P[] ={{4069,164},{4061,164},{3682,164},{3687,164},{3226,164},{1269,112}};
#else
x0x_param_t SONG_P[] = {
    {"PS-909", NPAT - 1, 0, 0}, {"PS-808", NPAT - 1, 0, 0}, {"303A", NPAT - 1, 0, 0}, {"303B", NPAT - 1, 0, 0},
    {"BREAK", NPAT - 1, 0, 0},
    {"LENGTH", NSONG, 0, 0},
};
#endif


/* the song's bar k exists from here on: a new bar repeats the one before (the first: what plays) */
static POLY_COLD void song_fill(int k)
{
    song_t *sg = song();
    if (arrangement_panel_refuse()) return;
    while (sg->len <= k && sg->len < NSONG) {
        song_bar_t *b = &sg->bar[sg->len];
        int p;
        if (sg->len)
            *b = sg->bar[sg->len - 1];
        else {
            for (p = 0; p < NPARTS; p++)
                b->pat[p] = seq.ppat[p];
            b->mute = 0;
        }
        sg->len++;
    }
}

/* Explicit pattern/bass context; callers retain their own journal/refresh/stale policy. */
static POLY_COLD uint8_t *canonical_gen_byte(pattern_t *pattern,int bass,int field)
{
    return ((uint8_t *)&pattern->bass[bass].gen)+field;
}
typedef char canonical_gen_byte_layout[
    (__builtin_offsetof(tb3po_cfg_t,density)==0 && __builtin_offsetof(tb3po_cfg_t,accent)==1 &&
     __builtin_offsetof(tb3po_cfg_t,slide)==2 && __builtin_offsetof(tb3po_cfg_t,oct_range)==3 &&
     __builtin_offsetof(tb3po_cfg_t,root)==4 && __builtin_offsetof(tb3po_cfg_t,scale)==5 &&
     __builtin_offsetof(tb3po_cfg_t,base_oct)==6 && __builtin_offsetof(tb3po_cfg_t,mutate_bars)==7)?1:-1];
static POLY_COLD void canonical_tape_set(unsigned value)
{
    uint8_t type=value>=16,wear=type?(uint8_t)((value-16)*127/111):proj.sound.v[T_FX][0][FX_DL_WEAR];
    proj.sound.v[T_FX][1][0]=(uint8_t)value;
    proj.sound.v[T_FX][0][FX_DL_TYPE]=type;proj.sound.v[T_FX][0][FX_DL_WEAR]=wear;
    engine_set(T_FX,0,FX_DL_TYPE,type);engine_set(T_FX,0,FX_DL_WEAR,wear);
}

#ifdef X0X_SYNTH_FADE_PROTOTYPE
static uint8_t mutes_active,mutes_lane,mutes_group;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
static uint8_t automatic_active,automatic_lane;
#endif
#ifdef X0X_NAMED_GROUPS
static struct {uint32_t epoch,clock;uint8_t active,pos,group,name[8];} name_edit;
int ui_group_name_editing(void){return name_edit.active;}
static const
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MNAME_P[]={{4309,200},{4318,213},{4323,1},{4336,1},{4347,1}};
#else
x0x_param_t MNAME_P[]={{"NAME POS",7,0,0},{"CHAR",94,0,0},{"RENAME GROUP",0,0,0},{"APPLY NAME",0,0,0},{"CANCEL NAME",0,0,0}};
#endif
#endif
static uint32_t mutes_save_epoch;
static const char *const MUTE_GROUP_N[]={"NONE","GROUP 1","GROUP 2","GROUP 3","GROUP 4"};
static const char *const MUTE_FADE_N[]={"INSTANT","1/4 NOTE","1/2 NOTE","1 BAR","2 BARS"};
static const char *const MUTE_LAUNCH_N[]={"NOW","BEAT","BAR"};
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MUTE_CONFIG_P[]={{2552,170},{804,169},{650,169},{2524,118},{281,14},{721,135},{710,155}};
#else
x0x_param_t MUTE_CONFIG_P[]={
 {"MEMBER",4,0,MUTE_GROUP_N},{"SOUND FADE",4,0,MUTE_FADE_N},{"GROUP FADE",4,0,MUTE_FADE_N},{"LAUNCH",2,0,MUTE_LAUNCH_N},
 {"ENABLE MUTES",1,0,ONOFF_N},{"SOUND",23,0,COPY_SHORT_N+1},{"GROUP",3,0,MUTE_GROUP_N+1}};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MUTE_STATE_P[]={{716,14},{793,14},{705,14}};
#else
x0x_param_t MUTE_STATE_P[]={{"MUTE SOUND",1,0,ONOFF_N},{"SOLO SOUND",1,0,ONOFF_N},{"MUTE GROUP",1,0,ONOFF_N}};
#endif

static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MUTE_ACTION_P[]={{288,1},{561,1},{513,1},{320,1}};
#else
x0x_param_t MUTE_ACTION_P[]={{"MUTES",0,0,0},{"UNDO CONFIG",0,0,0},{"REDO CONFIG",0,0,0},{"SAVE PROJECT",0,0,0}};
#endif

#ifdef X0X_AUTO_BREAK_PROTOTYPE
#include "automatic_ui.inc"
#endif
static void mutes_notice(int rc){say(rc==PCS_OK?"GROUP CONFIG UPDATED":rc==PCS_EMPTY?"NO CONFIG HISTORY":rc==PCS_STALE?"SETTINGS CHANGED: RETRY":rc==PCS_EXHAUSTED?"CONFIG LIMIT REACHED":"STOP / FINISH FADE",0);}
static void mutes_value(unsigned field,unsigned value){
 if(field==5){mutes_lane=(uint8_t)value;return;}if(field==6){mutes_group=(uint8_t)value;return;}
 mc_config config;performance_config_info info;performance_readback rb;
 if(engine_performance_config_read(&config,&info) || engine_performance_readback(&rb) || info.epoch!=rb.epoch){say("SETTINGS CHANGED: RETRY",0);return;}
 if(field==4){mutes_notice(engine_performance_enable(value,rb.epoch,rb.clock));return;}
 if(field==0)config.group[mutes_lane]=(uint8_t)value;
 else if(field==1)config.lane_fade[mutes_lane]=(uint8_t)value;
 else if(field==2)config.group_fade[mutes_group]=(uint8_t)value;
 else if(field==3)config.group_launch[mutes_group]=(uint8_t)value;
 else return;
 mutes_notice(engine_performance_config_apply(&config,rb.epoch,rb.clock));
}

#endif
#ifdef X0X_MODULATION_PROJECT
static int mod_ui_owned(void);
#include "modulation_ui.inc"
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#include "constraint_fields.h"
#include "constraint_ui.inc"
#ifdef X0X_SCOPED_LOCKS_PROJECT
#include "scoped_lock_ui.inc"
#endif
#endif
static uint8_t external_edit;
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
static int le_history_field(unsigned,unsigned,unsigned,unsigned);
#include "live_euclidean_ui.inc"
#endif
static POLY_COLD const x0x_param_t *pref_desc(pref_t r)
{
    if(P_KIND(r)==R_DLEN || P_KIND(r)==R_BLEN){
#ifdef X0X_PARAM_DICTIONARY
        static const xp_dynamic_t length={{0,255},127,15,0};return &length.base;
#else
        static const x0x_param_t length={"LENGTH",127,15,0};return &length;
#endif
    }
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(P_KIND(r)==R_LEVOICE)return le_ui_desc(P_A(r));
#endif
    int kind=P_KIND(r);
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(kind==R_REVIEW)return review_desc(P_A(r));
    if(kind==R_ACT&&P_A(r)>=ACT_REVIEW&&P_A(r)<=ACT_REVIEW_CLOSE)return review_desc(32+P_A(r)-ACT_REVIEW);
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(kind==R_RLOCK)return sl_ui_desc(P_C(r));
    if(kind==R_ACT&&P_A(r)==ACT_RLOCK){static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={848,1};
#else
x0x_param_t p={"303 LOCKS",0,0,0};
#endif
return &p;}
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(kind==R_CNST)return nc_ui_desc(P_C(r),P_B(r));
    if(kind==R_ACT&&P_A(r)==ACT_CONSTRAINTS){static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={749,1};
#else
x0x_param_t p={"PAD LIMITS",0,0,0};
#endif
return &p;}
#endif
#ifdef X0X_MODULATION_PROJECT
    if(kind==R_MOD)return mod_ui_desc(P_C(r),P_B(r));
    if(kind==R_MODSTAT){static const char *const state[]={"READY","WAIT"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{518,17},{1253,167}};
#else
x0x_param_t p[]={{"CONFIG",1,0,state},{"STEP",32,0,0}};
#endif
return P_C(r)<2?&p[P_C(r)]:0;}
    if(kind==R_ACT&&P_A(r)==ACT_MODULATION){static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={694,1};
#else
x0x_param_t p={"MODULATION",0,0,0};
#endif
return &p;}
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(kind==R_ACT && P_A(r)>=ACT_MUTES && P_A(r)<=ACT_MUTES_SAVE)return &MUTE_ACTION_P[P_A(r)-ACT_MUTES];
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(kind==R_AUTOMATIC)return P_A(r)<6?automatic_desc(P_A(r)):0;
    if(kind==R_ACT&&P_A(r)>=ACT_AUTOMATIC&&P_A(r)<=ACT_AUTOMATIC_REDO)return &MUTE_ACTION_P[P_A(r)==ACT_AUTOMATIC?0:P_A(r)==ACT_AUTOMATIC_UNDO?1:2];
#endif
#ifdef X0X_NAMED_GROUPS
    if(kind==R_MNAME)return P_A(r)<2?&MNAME_P[P_A(r)]:0;
    if(kind==R_ACT&&P_A(r)>=ACT_MNAME&&P_A(r)<=ACT_MNAME_CANCEL)return &MNAME_P[2+P_A(r)-ACT_MNAME];
#endif
    if(kind==R_MCFG)return P_A(r)<7?&MUTE_CONFIG_P[P_A(r)]:0;
    if(kind==R_MSTATE)return P_A(r)<3?&MUTE_STATE_P[P_A(r)]:0;
#endif
    if(kind==R_SYNCMODE)return &SYNC_MODE_P;
    if(kind==R_SYNCLOCAL)return &SYNC_LOCAL_P;
    if(kind==R_KPRESET)return P_C(r)<3?&KPRESET_P[P_C(r)]:0;
    if(kind==R_KVEL
#ifdef X0X_HOME_FILTER_FINE
       ||kind==R_FINECLICKS /* Same four-choice domain; custom label/value below. */
#endif
      )return &KVEL_P;
    if(kind==R_KICK)return engine_kick_param(P_C(r));
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
    if(kind==R_ARP){static const char *const source[]={"PATTERN","ARP 4"},*const owner[]={"NONE","SEQ","MIDI","PLAY"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{782,16},{2580,60},{2587,65},{2594,69},{2601,73},{837,156}};
#else
x0x_param_t p[]={{"SEQ SOURCE",1,0,source},{"NOTE 1",127,36,0},{"NOTE 2",127,43,0},{"NOTE 3",127,48,0},{"NOTE 4",127,55,0},{"VOICE FROM",3,0,owner}};
#endif
return P_C(r)<6?&p[P_C(r)]:0;}
#endif
    if(kind==R_FOLD){static const char *const states[]={"NONE","PLAYED","SKIPPED"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{1420,14},{1366,69},{978,87},{1038,117}};
#else
x0x_param_t p[]={{"OCT FOLD",1,0,ONOFF_N},{"LOW MIDI",127,48,0},{"HIGH MIDI",127,71,0},{"LAST NOTE",2,0,states}};
#endif
return P_C(r)<4?&p[P_C(r)]:0;}
#endif
    if(kind==R_PHASE){static const char *const engines[]={"303","PHASE"};static const char *const waves[]={"SAW","SQUARE","PULSE","DBL SINE","SAW PLS","RES SAW","RES TRI","RES TRAP"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[]={{2391,4},{1456,199},{1108,80},{1788,104}};
#else
x0x_param_t p[]={{"ENGINE",1,0,engines},{"PHS WAVE",7,0,waves},{"PHS SHAPE",127,64,0},{"PHS ENV",15,8,0}};
#endif
return P_C(r)<4?&p[P_C(r)]:0;}
    if(kind==R_RATEEXACT)return &EXP_RATE_P;
    if(kind>=R_RATEENABLE && kind<=R_RATEHYST)return &RATE_CONFIG_P[kind-R_RATEENABLE];
    if(kind>=R_SWING && kind<=R_BTRANS){
        if((proj.variant.arrangement.flags&POLY_FLAG) && (kind==R_DRATE || kind==R_BRATE))return poly_expanded((const uint8_t *)&proj.sound)?&EXP_RATE_P:&POLY_RATE_P;
        return &SEQ_P[kind-R_SWING];
    }
    if(kind>=R_TEMPO && kind<=R_AUTOSAVE)return &SEQ_P[SQ_TEMPO+kind-R_TEMPO];
    switch (kind) {
    case R_STRIP: {
        static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t params[]={{988,40},{1375,41},{3220,137},{1588,176},{1828,139}};
#else
x0x_param_t params[]={{"HIGH PASS",120,0,0},{"LOW PASS",120,120,0},
            {"BOOST",24,0,0},{"CEILING",48,0,0},{"RELEASE",250,80,0}};
#endif

        return P_C(r)<5?&params[P_C(r)]:0;
    }
    case R_STRIPFLAG: {
        static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t params[]={{3508,14},{988,14},{1375,14},{1716,14}};
#else
x0x_param_t params[]={{"STRIP",1,0,ONOFF_N},{"HIGH PASS",1,0,ONOFF_N},
            {"LOW PASS",1,0,ONOFF_N},{"LIMITER",1,0,ONOFF_N}};
#endif

        return P_C(r)<4?&params[P_C(r)]:0;
    }
    case R_STRIPDEFAULT: {
        static const char *const names[]={"KEEP","YES"};
        static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t params[]={{307,11},{120,11}};
#else
x0x_param_t params[]={{"SAVE DEFAULT",1,0,names},{"APPLY DEFAULT",1,0,names}};
#endif

        return &params[P_C(r)?1:0];
    }
    case R_ENG: return engine_param(P_A(r), P_B(r), P_C(r));
#ifdef X0X_FOLLOW_CONTROL
    case R_CLKIN: {
#ifdef X0X_PARAM_DICTIONARY
#ifdef X0X_NAMED_GROUPS
        static const x0x_param_t p={4359,27};
#else
        static const x0x_param_t p={4309,27};
#endif
#else
        static const x0x_param_t p={"CLOCK IN",1,1,ONOFF_N};
#endif
        return &p;
    }
#endif
    case R_CCMODE: return &CCMODE_P;
    case R_RANDOM: return &RANDOM_P[P_C(r)&1];
    case R_CAPTURE: return &CAPTURE_P;
    case R_VARIATION: if(P_C(r)==7)return &LIVE_OVERLAY_P;
#ifdef X0X_PARAM_DICTIONARY
        if(P_C(r)==5)return &VAR_SHAPE_P.base;
#endif
        return P_A(r) && P_C(r)==4?&BVAR_MODE_P:&VAR_P[P_C(r)%7];
#ifdef X0X_EUCLIDEAN_PROJECT
    case R_EUCLIDEAN:{
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
if(P_C(r)%3==2){
#ifdef X0X_PARAM_DICTIONARY
 static const xp_dynamic_t scope={{3484,255},EUCLIDEAN_SCOPE_MAX,0,euclidean_scopes};
 return &scope.base;
#else
 static const x0x_param_t scope={"SCOPE",EUCLIDEAN_SCOPE_MAX,0,euclidean_scopes};
 return &scope;
#endif
}
#endif
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t q[]={{3807,194},{2727,191},{3484,181}};
#else
x0x_param_t q[]={{"HITS",64,5,0},{"ROTATE",63,0,0},{"SCOPE",5,0,euclidean_scopes}};
#endif
return &q[P_C(r)%3];}
#endif
    case R_DRUMGEN: return &DRUMGEN_P[P_C(r)%4];
    case R_NEWGEN: return &NEWGEN_P[P_C(r)==1];
    case R_GEN: return &GEN_P[P_C(r) % NGEN];
    case R_BRKSET: return 0;
    case R_BRKSLOT: {
        static 
#ifdef X0X_PARAM_DICTIONARY
xp_dynamic_t d ={{3837,255},0,0,0};
#else
x0x_param_t d = {"LOOP", 0, 0, 0};
#endif

        xp_set_max(xp_dynamic_base(&d),(uint8_t)(engine_brk_nslots() - 1));
        xp_set_names(xp_dynamic_base(&d),engine_brk_slot_names());
        return xp_dynamic_base(&d);
    }
    case R_COPYCFG: return P_A(r)<3?&COPY_P[P_A(r)]:P_A(r)==3?&COPY_DST_P[pc_group(copy_config[2])]:0;
    case R_ACT: return &ACT_P[P_A(r)>=ACT_FREEZE_VOICE?ACT_NONE:P_A(r)==ACT_INTRO_128?ACT_SONG_INS:P_A(r)];
    case R_SBAR: {
        static 
#ifdef X0X_PARAM_DICTIONARY
xp_dynamic_t d ={{646,255},0,0,0};
#else
x0x_param_t d = {"BAR", 0, 0, 0};
#endif

        xp_set_bar_block(xp_dynamic_base(&d),arrangement_panel_locked());
        xp_set_max(xp_dynamic_base(&d),(uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1));
        return xp_dynamic_base(&d);
    }
    case R_SPAT: return &SONG_P[P_A(r) % NPARTS];
    case R_MIDICH: return &MIDICH_P[P_A(r) % NPARTS];
    case R_OUTLOUD: return &OUT_P;
    case R_USBFULL: return &USBA_P;
    case R_CORES: return &CORES_P;
    case R_FREEPLAY: return &FREEPLAY_P;
    case R_BMODE: { static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={453,14};
#else
x0x_param_t p={"ARRANGEMENT",1,0,ONOFF_N};
#endif
 return &p; }
    case R_BDEGREE: { static const char *const n[]={"NONE","I","II","III","IV","V","VI","VII"}; static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={2335,197};
#else
x0x_param_t p={"DEGREE",7,0,n};
#endif
 return &p; }
    case R_AKEY: {static const char *const n[]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={4121,37};
#else
x0x_param_t p={"KEY",11,0,n};
#endif
return &p;}
    case R_ASCALE: {static const char *const n[]={"IONIAN","DORIAN","PHRYGIAN","LYDIAN","MIXOLYDIAN","AEOLIAN","LOCRIAN","MAJ PENT","MIN PENT","CHROMATIC"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p={1012,207};
#else
x0x_param_t p={"SCALE",9,0,n};
#endif
return &p;}
    case R_AFOLLOW: {static const char *const n[]={"OFF","ROOT","CHORD","SCALE"};static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t p[2]={{333,158},{345,158}};
#else
x0x_param_t p[2]={{"303A ADHERE",3,0,n},{"303B ADHERE",3,0,n}};
#endif
return &p[P_A(r)&1];}
    case R_SREP: {static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t bars={2022,164};
#else
x0x_param_t bars={"BARS",31,0,0};
#endif
 return arrangement_panel_locked()?&bars:&SREP_P;}
    case R_BATT: return &BATT_P;
    case R_SLEN: return &SONG_P[5];
    case R_STALLS: return &STALLS_P;
    case R_TAPE: {
        static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t d ={3937,88};
#else
x0x_param_t d = {"TAPE", 127, 72, 0};
#endif

        return &d;
    }
    default: return 0;
    }
}

/* Native filter pots use twelve subdivisions per octave; snapshots retain exact Hz. */
static POLY_COLD unsigned strip_pot_hz(unsigned v)
{ unsigned hz=((20u*(12u+v%12u))<<(v/12u))/12u;return hz>20000u?20000u:hz; }
static POLY_COLD int strip_hz_pot(unsigned hz)
{ unsigned lo=0,hi=120;while(lo<hi){unsigned m=(lo+hi)/2u;if(strip_pot_hz(m)<hz)lo=m+1u;else hi=m;}
  return lo&&hz-strip_pot_hz(lo-1u)<strip_pot_hz(lo)-hz?(int)lo-1:(int)lo; }
static POLY_COLD int pref_get(pref_t r)
{
#ifdef X0X_HOME_FILTER_FINE
    if(P_KIND(r)==R_FINECLICKS)return (int)fine_index();
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(P_KIND(r)==R_LEVOICE)return le_ui_get(P_A(r));
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(P_KIND(r)==R_REVIEW)return review_get(P_A(r));
#endif
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(P_KIND(r)==R_CNST)return nc_ui_value(P_C(r),P_B(r));
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(P_KIND(r)==R_RLOCK)return sl_ui_value(P_C(r));
#endif
#endif
    if(P_KIND(r)==R_MOD)return mod_ui_value(P_A(r),P_C(r),P_B(r));
    if(P_KIND(r)==R_MODSTAT){uint32_t w[7];if(!engine_modulation_status(P_A(r),w))return 0;return P_C(r)?(w[2]==32?0:(int)w[2]+1):w[0]!=w[1];}
#endif
    pattern_t *p = cur_pat();
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(P_KIND(r)==R_AUTOMATIC)return automatic_get(P_A(r));
#endif
#ifdef X0X_NAMED_GROUPS
    if(P_KIND(r)==R_MNAME)return P_A(r)?name_edit.name[name_edit.pos]-32:name_edit.pos;
#endif
    if(P_KIND(r)==R_MCFG){switch(P_A(r)){case 0:return proj.performance.config.group[mutes_lane];case 1:return proj.performance.config.lane_fade[mutes_lane];case 2:return proj.performance.config.group_fade[mutes_group];case 3:return proj.performance.config.group_launch[mutes_group];case 4:return proj.performance.enabled;case 5:return mutes_lane;case 6:return mutes_group;default:return 0;}}
    if(P_KIND(r)==R_MSTATE){performance_readback rb;engine_performance_readback(&rb);return P_A(r)==0?(rb.manual_mask>>mutes_lane)&1u:P_A(r)==1?(rb.solo_mask>>mutes_lane)&1u:(rb.desired_groups>>mutes_group)&1u;}
#endif
    if(P_KIND(r)==R_KPRESET)return P_C(r)?0:kick_slot;
    if(P_KIND(r)==R_KVEL)return ui.hold_step>=0?engine_kick_step_get(seq.ppat[1],ui.hold_step):0;
    if(P_KIND(r)==R_KICK)return engine_kick_get(P_C(r));
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
    if(P_KIND(r)==R_ARP)return engine_arp_get(P_A(r),P_C(r));
#endif
    if(P_KIND(r)==R_FOLD)return engine_fold_get(P_A(r),P_C(r));
#endif
    if(P_KIND(r)==R_PHASE)return engine_synth_get(P_A(r)?0:1,P_C(r));
#else
    if(P_KIND(r)==R_PHASE)return engine_phase_get(P_C(r));
#endif
    if(P_KIND(r)==R_SYNCMODE)return poly_sync_mode(proj.pat,(const uint8_t *)&proj.sound);
    if(P_KIND(r)==R_SYNCLOCAL)return poly_sync_override(proj.pat,(const uint8_t *)&proj.sound,P_A(r));
    if(P_KIND(r)==R_RATEEXACT)return (proj.variant.arrangement.flags&POLY_FLAG)?poly_rate(proj.pat,(const uint8_t *)&proj.sound,seq.ppat[poly_part(P_A(r))],P_A(r)):0;
    if(P_KIND(r)>=R_RATEENABLE && P_KIND(r)<=R_RATEHYST)return P_KIND(r)==R_RATEENABLE?poly_expanded((const uint8_t *)&proj.sound):poly_rate_config(proj.pat,(const uint8_t *)&proj.sound,P_A(r),P_KIND(r)-R_RATEFAMILY);
    switch (P_KIND(r)) {
    case R_STRIP: {int value=variant_field_get(&proj.variant.strip[P_A(r)],P_C(r));return P_C(r)<2?strip_hz_pot((unsigned)value):value;}
    case R_STRIPFLAG:return !!(proj.variant.strip[P_A(r)].flags&(1u<<P_C(r)));
    case R_STRIPDEFAULT:return 0;

    case R_ENG: return proj.sound.v[P_A(r)][P_B(r)][P_C(r)];
    case R_SWING: return pat_of(PART_909)->swing;
    case R_DLEN: return ui_drum_length(pat_of(P_A(r)),P_A(r),ui.sel[P_A(r)])-1;
    case R_DRATE: return (proj.variant.arrangement.flags&POLY_FLAG)?poly_rate(proj.pat,(const uint8_t *)&proj.sound,seq.ppat[P_A(r)],P_A(r)*11+ui.sel[P_A(r)]):pat_of(P_A(r))->drum[P_A(r)].rate;
    case R_BLEN: return ui_bass_length(P_A(r))-1;
    case R_BRATE: return pat_of(NKIT + P_A(r))->bass[P_A(r)].rate;
    case R_BDIR: return pat_of(NKIT + P_A(r))->bass[P_A(r)].dir;
    case R_BTRANS: return pat_of(NKIT + P_A(r))->bass[P_A(r)].transpose;
    case R_CCMODE: return ui.cc_mode;
    case R_RANDOM: return random_opts[P_C(r)&1];
    case R_CAPTURE: return seq.freeze?seq.freeze->destination:0;
    case R_VARIATION: return P_C(r)==7?ui.live_overlay:variation_control(P_C(r)%7);
#ifdef X0X_EUCLIDEAN_PROJECT
    case R_EUCLIDEAN:return ui.euclidean[P_C(r)%3];
#endif
    case R_DRUMGEN: return ui.drum_gen[P_C(r)%4];
    case R_NEWGEN: return P_C(r)?ui.song_sel:ui.gen_mode[P_A(r)];
    case R_GEN: return *canonical_gen_byte(p,P_A(r),P_C(r)<NGEN?P_C(r):G_MUT)-(P_C(r)==G_OCTS);
    case R_BRKSET: return p->brk.set[P_C(r)];
    case R_BRKSLOT: return P_A(r) ? p->brk.slot_b : p->brk.slot_a;
    case R_TEMPO: return (int)(seq.bpm + 0.5f) - 20;
    case R_ACCENT: return seq.accent_q7;
#ifdef X0X_FOLLOW_CONTROL
    case R_CLKIN: return !seq.clock_input_off;
#endif
    case R_CLKOUT: return seq.send_clock;
    case R_NOTEOUT: return seq.send_notes;
    case R_PALETTE: return proj.set.palette;
    case R_KEYLED: return proj.set.keyled;
    case R_KEYSOUND: return proj.set.keysound;
    case R_AUTOSAVE: return !proj.set.autosave_off;
    case R_BMODE: return (proj.variant.arrangement.flags&ARR_ENABLED)!=0;
    case R_AKEY: return proj.variant.arrangement.key;
    case R_ASCALE: return proj.variant.arrangement.mode;
    case R_AFOLLOW: return arrangement_bass_mode(proj.variant.arrangement.flags,P_A(r));
    case R_BDEGREE: return ui.song_sel<NSONG?ARR_DEGREE(proj.variant.arrangement.degree[ui.song_sel]):0;
    case R_SBAR: return ui.song_sel;
    case R_SACTIVE: return seq.song_on && seq.playing && seq.song_pos < song()->len ? seq.song_pos + 1 : 0;
    case R_SPAT: {
        const song_t *sg = song();
        int k = ui.song_sel < sg->len ? ui.song_sel : sg->len - 1;
        return k >= 0 ? sg->bar[k].pat[P_A(r)] : seq.ppat[P_A(r)];
    }
    case R_MIDICH: return seq.ch[P_A(r) % NPARTS] == SEQ_CH_OFF ? 0 : seq.ch[P_A(r) % NPARTS] + 1;
    case R_COPYCFG: return P_A(r)<3?copy_config[P_A(r)]:P_A(r)==3?copy_config[3]-pc_first(copy_config[2]):0;
    case R_OUTLOUD: return proj.set.out_loud;
    case R_USBFULL: return proj.set.usb_full;
    case R_CORES: return proj.set.one_core;
    case R_FREEPLAY: return ui.freeplay[P_A(r)];
    case R_SREP: return ui.song_sel < song()->len ? (arrangement_panel_locked()?(int)ARR_BARS(&song()->bar[ui.song_sel],proj.variant.arrangement.degree[ui.song_sel])-1:song()->bar[ui.song_sel].mute>>5):0;
    case R_BATT: return plat_battery() < 0 ? 5 : plat_battery();
    case R_SLEN: return song()->len;
    case R_STALLS: return perf.stalls_on;
    case R_TAPE: return proj.sound.v[T_FX][1][0];       /* (kept in an engine slot nothing reads) */
    default: return 0;
    }
}

static POLY_COLD void pref_set(pref_t r, int v)
{
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(P_KIND(r)==R_LEVOICE){
        unsigned lo,hi;
        if(le_ui_field_bounds(P_A(r),&lo,&hi)){
            if(v<(int)lo)v=(int)lo;
            if(v>(int)hi)v=(int)hi;
            if(!le_control_set(seq.ppat[ui.part],le_ui_voice(),P_A(r),(unsigned)v))say("CHECK CLOCKS / EDIT HOLD",0);
        }
        return;
    }
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(P_KIND(r)==R_REVIEW){review_set(P_A(r),v);return;}
#endif
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(P_KIND(r)==R_BRKSET || P_KIND(r)==R_BRKSLOT ||
       (P_KIND(r)==R_ENG && AC8_PROFILE_BLOCK_SOUND(P_A(r),P_B(r))) ||
       ((P_KIND(r)==R_STRIP || P_KIND(r)==R_STRIPFLAG || P_KIND(r)==R_STRIPDEFAULT) && P_A(r)==24)){
        say("SAMPLER UNAVAILABLE",0);return;
    }
#endif

    pattern_t *p = cur_pat();
    const x0x_param_t *d = pref_desc(r);
    if (!d || P_KIND(r) == R_ACT)
        return;
    v = v < 0 ? 0 : v > xp_max(d) ? xp_max(d) : v;
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(P_KIND(r)==R_CNST){nc_ui_set(P_C(r),P_B(r),v,0);return;}
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(P_KIND(r)==R_RLOCK){sl_ui_set(P_C(r),v,0);return;}
#endif
#endif
    if(P_KIND(r)==R_MOD){mod_ui_set(P_A(r),P_C(r),P_B(r),v,0);return;}
    if(P_KIND(r)==R_MODSTAT)return;
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(P_KIND(r)==R_AUTOMATIC){automatic_value(P_A(r),(unsigned)v);return;}
#endif
#ifdef X0X_NAMED_GROUPS
    if(P_KIND(r)==R_MNAME){if(!name_edit.active)return;if(!P_A(r)){if(v>=0&&v<8)name_edit.pos=(uint8_t)v;}else if(v>=0&&v<=94)name_edit.name[name_edit.pos]=(uint8_t)(v+32);return;}
#endif
    if(P_KIND(r)==R_MCFG){mutes_value(P_A(r),(unsigned)v);return;}
    if(P_KIND(r)==R_MSTATE){uint32_t token;int rc=engine_performance_submit(P_A(r),P_A(r)==2?mutes_group:mutes_lane,(unsigned)v,&token);say(rc==1?"MUTE COMMAND QUEUED":rc==-2?"ENABLE MUTES FIRST":rc==-3?"CLOCK HELD / WAIT":"MUTE COMMAND REFUSED",0);return;}
#endif
    if(P_KIND(r)==R_CCMODE){cc_set_mode((unsigned)v);return;}
    if(P_KIND(r)==R_RANDOM){random_opts[P_C(r)&1]=(uint8_t)v;return;}
    if(P_KIND(r)==R_CAPTURE){if(seq.freeze)seq.freeze->destination=(uint8_t)v;return;}
    if(P_KIND(r)==R_VARIATION && P_C(r)==7){ui.live_overlay=(uint8_t)v;return;}
    if(P_KIND(r)==R_VARIATION){if(!variation_set_control(P_C(r)%7,v))say("STOP / WAIT TO CONFIGURE",0);return;}
#ifdef X0X_EUCLIDEAN_PROJECT
    if(P_KIND(r)==R_EUCLIDEAN){
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
 if(P_C(r)%3==2&&(v<0||v>EUCLIDEAN_SCOPE_MAX))return;
#endif
 ui.euclidean[P_C(r)%3]=(uint8_t)v;return;}
#endif
    if(P_KIND(r)==R_DRUMGEN){ui.drum_gen[P_C(r)%4]=(uint8_t)v;return;}
    if(P_KIND(r)==R_NEWGEN){
        if(P_C(r))ui.song_sel=(uint8_t)v;else ui.gen_mode[P_A(r)]=(uint8_t)v;
        return;
    }
    if(P_KIND(r)==R_COPYCFG){
        if(P_A(r)<3){copy_config[P_A(r)]=(uint8_t)v;if(P_A(r)==2)copy_config[3]=(uint8_t)v;}
        else if(P_A(r)==3)copy_config[3]=(uint8_t)(v+pc_first(copy_config[2]));
        return;
    }
    if(P_KIND(r)==R_STRIPDEFAULT){
        if(v){int rc=ui_strip_default_action(P_A(r),P_C(r)!=0);
            say(rc==VR_OK?(P_C(r)?"DEFAULT APPLIED":"DEFAULT SAVED"):rc==VR_MISSING?"NO SAVED DEFAULT":rc==VR_BUSY?"STOP AND RELEASE KEYS":rc==VR_IO?"DEFAULT SAVE FAILED":"DEFAULT REFUSED",0);}
        return;
    }
    if(P_KIND(r)==R_STRIP || P_KIND(r)==R_STRIPFLAG){
        int index=P_KIND(r)==R_STRIP?P_C(r):VP_FLAGS;
        int value=index<2?(int)strip_pot_hz((unsigned)v):index==VP_RELEASE?(v<10?10:v):
            index==VP_FLAGS?(proj.variant.strip[P_A(r)].flags&~(1u<<P_C(r)))|((unsigned)v<<P_C(r)):v;
        variant_command_t command={VARIANT_ABI,VC_SET_STRIP,0,P_A(r),0,(uint8_t)index,0,value};variant_reply_t reply;
        if (variant_command(&command, &reply) < 0) say("STRIP EDIT REFUSED", 0);
        else if (P_KIND(r) == R_STRIPFLAG && P_C(r) == 0 && v)
            say("MANY STRIPS MAY GLITCH", 0);
        return;
    }
    if(P_KIND(r)==R_KPRESET){if(!P_C(r))kick_slot=(uint8_t)v;else if(v)ask(P_C(r)==1?ACT_KICK_STORE:ACT_KICK_RECALL,kick_slot,P_C(r)==1?"STORE/OVERWRITE KICK?":"RECALL KICK?","SELECT:YES HOME:CANCEL");return;}
    if(P_KIND(r)==R_KVEL){if(ui.hold_step<0)say("HOLD A KICK STEP",0);else if(engine_kick_step_set(seq.ppat[1],ui.hold_step,v)){ui.hold_used=1;mark_dirty();}else say("STEP VELOCITY REFUSED",0);return;}
    if(P_KIND(r)==R_KICK){if(!engine_kick_set(P_C(r),v))say("STOP / CHECK USER1",0);else mark_dirty();return;}
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
    if(P_KIND(r)==R_ARP){unsigned part=P_A(r),field=P_C(r);if(field>=5)return;uint8_t notes[4];for(unsigned i=0;i<4;i++)notes[i]=(uint8_t)engine_arp_get(part,(int)i+1);if(field)notes[field-1]=(uint8_t)v;if(engine_arp_set(part,field?engine_arp_get(part,0):v,notes))mark_dirty();else say("STOP / RELEASE SYNTH",0);return;}
#endif
    if(P_KIND(r)==R_FOLD){unsigned part=P_A(r),field=P_C(r);if(field>=3)return;int values[3]={engine_fold_get(part,0),engine_fold_get(part,1),engine_fold_get(part,2)};values[field]=v;if(engine_fold_set(part,values[0],values[1],values[2]))mark_dirty();else say("STOP / CHECK BOUNDS",0);return;}
#endif
    if(P_KIND(r)==R_PHASE){variant_command_t c={VARIANT_ABI,VC_SET_PHASE,0,P_A(r)?0:1,0,P_C(r),0,v};variant_reply_t reply;if(variant_command(&c,&reply)<0)say("STOP / RELEASE SYNTH",0);return;}
#else
    if(P_KIND(r)==R_PHASE){variant_command_t c={VARIANT_ABI,VC_SET_PHASE,0,1,0,P_C(r),0,v};variant_reply_t reply;if(variant_command(&c,&reply)<0)say("STOP / RELEASE303B",0);return;}
#endif
    if(P_KIND(r)==R_SYNCMODE || P_KIND(r)==R_SYNCLOCAL){if(engine_sync_mode(P_KIND(r)==R_SYNCMODE?-1:P_A(r),v))mark_dirty();else say("STOP TO SET SYNC MODE",0);return;}
    if(P_KIND(r)==R_RATEEXACT){if(engine_rate_set(seq.ppat[poly_part(P_A(r))],P_A(r),1,v))mark_dirty();else say("ENABLE EXPANDED RATES",0);return;}
    if(P_KIND(r)>=R_RATEENABLE && P_KIND(r)<=R_RATEHYST){
        int lane=P_A(r),field=P_KIND(r)==R_RATEENABLE?0:P_KIND(r)-R_RATEFAMILY+2;
        if(!field && !(proj.variant.arrangement.flags&POLY_FLAG)){if(engine_queue_space()<2 || !engine_lane_mode(1)){say("STOP TO EXPAND RATES",0);return;}}
        if(engine_rate_set(seq.ppat[poly_part(lane)],lane,field,v))mark_dirty();else say("RATE CHANGE REFUSED",0);return;
    }
    if(P_KIND(r)==R_DLEN || P_KIND(r)==R_BLEN){
        unsigned part=P_KIND(r)==R_DLEN?P_A(r):NKIT+P_A(r);
        uint8_t *extended=&long_bank.length[seq.ppat[part]][part];
        if(v>=NSTEPS || *extended){
            if(seq.playing || seq.req_start || seq.req_cont){say("STOP TO CHANGE LENGTH",0);return;}
            if(v>=NSTEPS){*extended=(uint8_t)(v+1);mark_dirty();return;}
            if(proj.variant.arrangement.flags&POLY_FLAG){
                unsigned lane=part<NKIT?part*11+ui.sel[part]:22+part-NKIT;
                if(!engine_lane_set(seq.ppat[part],lane,0,v+1)){say("CONTROL QUEUE BUSY",0);return;}
                *extended=0;mark_dirty();return;
            }
            *extended=0;
        }
    }
    if((proj.variant.arrangement.flags&POLY_FLAG) && (P_KIND(r)==R_DLEN || P_KIND(r)==R_DRATE || P_KIND(r)==R_BLEN || P_KIND(r)==R_BRATE)){
        int drum=P_KIND(r)==R_DLEN || P_KIND(r)==R_DRATE,rate=P_KIND(r)==R_DRATE || P_KIND(r)==R_BRATE;
        int part=drum?P_A(r):NKIT+P_A(r),lane=drum?P_A(r)*11+ui.sel[P_A(r)]:22+P_A(r);
        if((rate && poly_expanded((const uint8_t *)&proj.sound))?engine_rate_set(seq.ppat[part],lane,1,v):engine_lane_set(seq.ppat[part],lane,rate,rate?v:v+1))mark_dirty();else say("CONTROL QUEUE BUSY",0);return;
    }
    if(P_KIND(r)==R_AKEY || P_KIND(r)==R_ASCALE || P_KIND(r)==R_AFOLLOW){
        variant_command_t c={VARIANT_ABI,VC_SET_ARR_GLOBAL,0,0,0,0,0,v};variant_reply_t reply;
        if(P_KIND(r)==R_AFOLLOW){c.op=VC_SET_BASS_FOLLOW;c.target=(uint8_t)P_A(r);}
        else c.index=(uint8_t)(P_KIND(r)==R_AKEY?1:2);
        if(variant_command(&c,&reply)<0)say("HARMONY EDIT REFUSED","STOP / CHECK CHORDS");return;
    }
    if(P_KIND(r)==R_BMODE || P_KIND(r)==R_BDEGREE ||
       (arrangement_panel_locked() && (P_KIND(r)==R_SPAT || P_KIND(r)==R_SREP || P_KIND(r)==R_SLEN))){
        variant_command_t c={VARIANT_ABI,VC_SET_ARR_GLOBAL,0,0,0,0,0,v};variant_reply_t reply;
        int rc;
        if(P_KIND(r)==R_BMODE)rc=variant_command(&c,&reply);
        else if(P_KIND(r)==R_SLEN){c.op=VC_SET_ARR_LENGTH;rc=variant_command(&c,&reply);}
        else rc=bridge_native_block(P_KIND(r),v,P_A(r));
        if(rc<0)say("BLOCK EDIT REFUSED",rc==VR_BUSY?"STOP / WAIT AND RETRY":0);
        return;
    }
    v = v < 0 ? 0 : v > xp_max(d) ? xp_max(d) : v;
    mark_dirty();
#ifdef X0X_HOME_FILTER_FINE
    if(P_KIND(r)==R_FINECLICKS){proj.set.rsv_bright=(uint8_t)(160+v);return;}
#endif
    switch (P_KIND(r)) {
    case R_ENG:
        proj.sound.v[P_A(r)][P_B(r)][P_C(r)] = (uint8_t)v;
        engine_set(P_A(r), P_B(r), P_C(r), v);
        if (P_A(r) == T_MST && P_C(r) == MST_COMP1)          /* the macros: the details they set, for the list */
            master_comp1_pots(v, &proj.sound.v[T_MST][0][MST_THRESH], &proj.sound.v[T_MST][0][MST_RATIO],
                              &proj.sound.v[T_MST][0][MST_MAKEUP]);
        else if (P_A(r) == T_MST && P_C(r) == MST_DJF)
            master_djf_pots(v, &proj.sound.v[T_MST][0][MST_MODE], &proj.sound.v[T_MST][0][MST_CUTOFF]);
        break;
    case R_SWING: pat_of(PART_909)->swing = (uint8_t)v; break;
    case R_DLEN: pat_of(P_A(r))->drum[P_A(r)].len = (uint8_t)(v + 1); break;
    case R_DRATE: pat_of(P_A(r))->drum[P_A(r)].rate = (uint8_t)v; break;
    case R_BLEN: pat_of(NKIT + P_A(r))->bass[P_A(r)].len = (uint8_t)(v + 1); break;
    case R_BRATE: pat_of(NKIT + P_A(r))->bass[P_A(r)].rate = (uint8_t)v; break;
    case R_BDIR: pat_of(NKIT + P_A(r))->bass[P_A(r)].dir = (uint8_t)v; break;
    case R_BTRANS: pat_of(NKIT + P_A(r))->bass[P_A(r)].transpose = (uint8_t)v; break;
    case R_GEN:
        *canonical_gen_byte(p,P_A(r),P_C(r)<NGEN?P_C(r):G_MUT)=(uint8_t)(v+(P_C(r)==G_OCTS));
        if(P_C(r)!=G_MUT)ui.gen_stale[P_A(r)]=1;
        break;
    case R_BRKSET: p->brk.set[P_C(r)] = (uint8_t)v; break;
    case R_BRKSLOT:
        if (P_A(r))
            p->brk.slot_b = (uint8_t)v;
        else
            p->brk.slot_a = (uint8_t)v;
        engine_brk_loops();
        UI_OUTLINE_INVALIDATE();
        break;
    case R_TEMPO: seq.bpm = (float)(v + 20); break;
    case R_ACCENT: seq.accent_q7 = (uint8_t)v; break;
#ifdef X0X_FOLLOW_CONTROL
    case R_CLKIN:
        if(engine_clock_input_set(v))say("STOP TO CHANGE MIDI",0);
        break;
#endif
    case R_CLKOUT: seq.send_clock = (uint8_t)v; break;
    case R_NOTEOUT: {
        uint32_t saved=plat_control_enter();
        if(proj.variant.arrangement.pad_channel!=255 && (seq.playing || seq.req_stop || seq.req_start || seq.req_cont)) {
            plat_control_leave(saved);say("STOP TO CHANGE MIDI",0);break;
        }
        proj.variant.arrangement.flags=(uint8_t)((proj.variant.arrangement.flags&~ARR_NOTES_OUT)|(v?ARR_NOTES_OUT:0));
        proj.set.notes_out=seq.send_notes=(uint8_t)(v!=0);plat_control_leave(saved);break;
    }
    case R_PALETTE: proj.set.palette = (uint8_t)v; palette_set((uint32_t)v); break;
    case R_KEYLED: proj.set.keyled = (uint8_t)v; break;
    case R_KEYSOUND: proj.set.keysound = (uint8_t)v; break;
    case R_AUTOSAVE: proj.set.autosave_off = (uint8_t)!v; ui.last_autosave = (uint8_t)!v; break;
    case R_SBAR: ui.song_sel = (uint8_t)v; if(arrangement_panel_locked())seq.arrangement.editing=(uint8_t)v; break;
    case R_SPAT:
        song_fill(ui.song_sel);
        song()->bar[ui.song_sel].pat[P_A(r)] = (uint8_t)v;
        break;
    case R_MIDICH:
        if (engine_midi_channel_allowed(v ? v - 1 : SEQ_CH_OFF))seq.ch[P_A(r) % NPARTS] = (uint8_t)(v ? v - 1 : SEQ_CH_OFF);
        else say("PAD CHANNEL BUSY",0);
        break;
    case R_OUTLOUD: proj.set.out_loud = (uint8_t)v; engine_out_loud(v); break;
    case R_USBFULL: proj.set.usb_full = (uint8_t)v; engine_usb_full(v); break;
    case R_CORES:
        proj.set.one_core = (uint8_t)v;
        say("AT THE NEXT POWER-ON", 0);
        break;
    case R_FREEPLAY:
        ui.freeplay[P_A(r)] = (uint8_t)v;
        if (!v && kbd_held_note[P_A(r)]) {                /* a key still down: let it go */
            engine_bass_off(P_A(r));
            kbd_held_note[P_A(r)] = 0;
        }
        break;
    case R_SREP:
        if (ui.song_sel < NSONG) {
            song_bar_t *b;
            song_fill(ui.song_sel);
            b = &song()->bar[ui.song_sel];
            b->mute = (uint8_t)((b->mute & 0x1Fu) | v << 5);
            proj.variant.arrangement.degree[ui.song_sel]&=7u;
        }
        break;
    case R_TAPE: canonical_tape_set((unsigned)v); break;
    case R_STALLS:
        perf.stalls_on = (uint8_t)v;
        plat_stalls_enable(v);
        perf.have = 0;                                /* the next window starts the counts again */
        break;
    case R_SLEN:
        if (v > song()->len)
            song_fill(v - 1);
        else
            song()->len = (uint16_t)v;
        if (ui.song_sel > song()->len)
            ui.song_sel = (uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1);
        break;
    default: break;
    }
}

/* a name in capitals (the engines' own are mixed case): two at a time */
static ARP_UI_COLD const char *caps_of(const char *n)
{
    static char t[2][24];
    static int w;
    char *q = t[w ^= 1];
    int i;
    for (i = 0; n[i] && i < 23; i++)
        q[i] = n[i] >= 'a' && n[i] <= 'z' ? (char)(n[i] - 32) : n[i];
    q[i] = 0;
    return q;
}

/* the value belongs to the pattern (it changes when the pattern does), not to the sound */
static int in_pattern(pref_t r)
{
    switch (P_KIND(r)) {
    case R_SWING: case R_DLEN: case R_DRATE: case R_BLEN: case R_BRATE: case R_BDIR: case R_BTRANS: case R_GEN:
    case R_BRKSET: case R_BRKSLOT:
        return 1;
    default:
        return 0;
    }
}

/* a knob's label: mixer refs name their part */
static POLY_COLD const char *pref_name(pref_t r)
{
    if (P_KIND(r)==R_ACT && P_A(r)==ACT_FREEZE_VOICE) return "FREEZE VOICE";
    if (P_KIND(r)==R_ACT && P_A(r)==ACT_FREEZE_ALL) return "FREEZE DYNAMIC CH";
    if (P_KIND(r)==R_ACT && P_A(r)==ACT_INTRO_128) return "128-BAR INTRO";
    if (P_KIND(r)==R_SBAR) return "BLOCK";
    if (P_KIND(r)==R_SREP) return "BARS";
    if (P_KIND(r)==R_SACTIVE) return "ACTIVE BLOCK";
    if (P_KIND(r)==R_SPAT && P_A(r)<PART_BRK) {
        static const char *const names[] = {"909", "808", "SYNTH 1", "SYNTH 2"};
        return names[P_A(r)];
    }
#ifdef X0X_HOME_FILTER_FINE
    if(P_KIND(r)==R_FINECLICKS)return "FINE CLICKS";
    if(P_C(r)==MST_DJF&&fine_active())return "FINE";
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(P_KIND(r)==R_LEVOICE)return le_ui_name(P_A(r));
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(P_KIND(r)==R_AUTOMATIC)return AUTOMATIC_LABEL[P_A(r)];
    if(P_KIND(r)==R_ACT&&P_A(r)==ACT_AUTOMATIC)return "AUTO BREAKS";
    if(P_KIND(r)==R_ACT&&P_A(r)==ACT_AUTOMATIC_UNDO)return "UNDO AUTO";
    if(P_KIND(r)==R_ACT&&P_A(r)==ACT_AUTOMATIC_REDO)return "REDO AUTO";
#endif
    static const char *const MIXN[NPARTS][MX_NPARAMS] = {{"PS-909", "PS-909 RV", "PS-909 DL", "PS-909 PAN"},
                                                         {"PS-808", "PS-808 RV", "PS-808 DL", "PS-808 PAN"},
                                                         {"303 A", "A REV", "A DLY", "A PAN"},
                                                         {"303 B", "B REV", "B DLY", "B PAN"},
                                                         {"BREAK", "BRK RV", "BRK DL", "BRK PAN"}};
    static const char *const PATN[6][2] = {{"PS-909 LEN", "PS-808 LEN"}, {"PS-909 RATE", "PS-808 RATE"}, {"A LEN", "B LEN"},
                                           {"A RATE", "B RATE"}, {"A DIR", "B DIR"}, {"A TRANSP", "B TRANSP"}};
    static const char *const CHN[MX_NPARAMS] = {"LEVEL", "REV", "DLY", "PAN"};
    const x0x_param_t *d = pref_desc(r);
    static const char *const SEQN[6] = {"LENGTH", "RATE", "LENGTH", "RATE", "DIRECTION", "TRANSP"};
    if (P_KIND(r) >= R_DLEN && P_KIND(r) <= R_BTRANS)       /* SEQ: the part's own; a list elsewhere: whose */
        return ui.view == V_SEQ ? SEQN[P_KIND(r) - R_DLEN] : PATN[P_KIND(r) - R_DLEN][P_A(r) & 1];
    if (P_KIND(r) == R_ENG && P_A(r) == T_MIX && ui.view == V_MIX && P_C(r) < MX_NPARAMS)
        return CHN[P_C(r)];                               /* MIX's PARTS: the picked part's */
    if (P_KIND(r) == R_ENG && (P_A(r) == T_909 || P_A(r) == T_808) && P_B(r) == NDRUM && P_C(r) == 1)
        return "ACCENT";                               /* the kits' depth of accents */
    if (P_KIND(r) == R_ENG && P_A(r) == T_MIX && P_B(r) < NPARTS && P_C(r) < MX_NPARAMS)
        return MIXN[P_B(r)][P_C(r)];
    if (P_KIND(r) == R_ENG && P_A(r) == T_FX) {               /* the page says which effect: the knob, what */
        switch (P_C(r)) {
        case FX_RV_DECAY: return "DECAY";
        case FX_RV_TONE: case FX_DL_TONE: return "TONE";
        case FX_DL_TIME: return "TIME";
        case FX_DL_FDBK: return "FEEDBACK";
        case FX_RV_HPF: return "REV LOW CUT";
        case FX_DL_HPF: return "DLY LOW CUT";
        case FX_RV_LEVEL: return "REV RETURN";
        case FX_DL_LEVEL: return "DLY RETURN";
        case FX_DL_PING: return "PING-PONG";
        case FX_COMP: return "GLUE";
        default: break;
        }
    }
    if (P_KIND(r) == R_BRKSET && P_C(r) == BRK_BCHANCE)
        return "B CHANCE";
    if (P_KIND(r) == R_ENG && (P_A(r) == T_909 || P_A(r) == T_808) && P_B(r) < NDRUM && ui.view == V_MIX && ui.overlay == O_LIST) {
        static char t[27];                             /* MIX's list: whose track ("PS-909 BD LEVEL") */
        put_s(put_s(put_s(put_s(t, P_A(r) == T_909 ? "PS-909 " : "PS-808 "), engine_voice_name(P_A(r), P_B(r))), " "), d ? xp_name(d) : "");
        return t;
    }
    if (P_KIND(r) == R_BRKSLOT)
        return P_A(r) ? "LOOP B" : "LOOP A";
#ifdef X0X_MODULATION_PROJECT
    if(P_KIND(r)==R_MOD&&P_C(r)>=58&&P_C(r)<64){
        static const char *const names[]={"MODE","SOURCE","STEPS","LOW","HIGH","OCTAVE"};
        return names[P_C(r)-58];
    }
#endif
    return d ? xp_name(d) : "";
}

/* a pan: a part's (MIX) or a drum voice's ("Pan", its last pot): drawn L / C / R, its arc from the middle */
static ARP_UI_COLD int is_pan(pref_t r)
{
    const x0x_param_t *d;
    if (P_KIND(r) != R_ENG)
        return 0;
    if (P_A(r) == T_MIX)
        return P_C(r) == MX_PAN;
    d = pref_desc(r);
    return (P_A(r) == T_909 || P_A(r) == T_808) && d && xp_name(d)[0] == 'P' && xp_name(d)[1] == 'a' && xp_name(d)[2] == 'n' &&
           !xp_name(d)[3];
}

/* the value, as a number and a unit ("-6" "dB"); a switch gives its name and no unit */
static POLY_COLD void pref_value_of(pref_t r, int v, char *num, char *unit)
{
#ifdef X0X_HOME_FILTER_FINE
    if(P_KIND(r)==R_FINECLICKS){put_i(num,fine_steps[v&3]);*unit=0;return;}
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(P_KIND(r)==R_LEVOICE){unsigned f=P_A(r);*num=*unit=0;
      if(f==4||(f>=30&&f<=31)){put_s(num,rf_divisions[v<RF_COUNT?v:0].label);return;}
      if(f>=5&&f<33&&(f-5)%7==2){if(v<=64){put_i(num,v);put_s(unit,"BARS");}else {static const char *const sub[]={"1/2","1/4","1/8","1/16"};put_s(num,sub[v<=68?v-65:0]);put_s(unit,"BAR");}return;}}
#endif
    const x0x_param_t *d = pref_desc(r);
    *num = *unit = 0;
    if (P_KIND(r)==R_SACTIVE) {
        if (v) put_i(num, v);
        else put_s(num, "-");
        return;
    }
#ifdef X0X_NAMED_GROUPS
    if(P_KIND(r)==R_MNAME){if(!P_A(r))put_i(num,v+1);else if(!v)put_s(num,"SPACE");else{num[0]=(char)(v+32);num[1]=0;}return;}
    if(P_KIND(r)==R_MCFG&&(P_A(r)==0||P_A(r)==6)){unsigned g=P_A(r)==0?(unsigned)v-1:(unsigned)v;if(g>=4)put_s(num,"NONE");else{group_names_readback rb;if(engine_performance_group_names_read(&rb))put_s(num,"WAIT");else{memcpy(num,rb.names.name[g],8);num[8]=0;}}return;}
#endif
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(P_KIND(r)==R_RLOCK){unsigned f=P_C(r);if(!sl_ui_available(f)){put_s(num,"N/A");return;}if(f==0||f==2||f==4){put_i(num,v+1);return;}if(f==13){put_i(num,v);put_note(unit,v);return;}if((f==15&&!v)||(f==14&&engine_generation_origin(lock_target[1])==255)){put_s(num,"NONE");return;}}
#endif
    if(P_KIND(r)==R_CNST&&(P_C(r)==1||P_C(r)==2)){put_i(num,v);put_note(unit,v);return;}
    if(P_KIND(r)==R_CNST&&P_C(r)==8&&!v){put_s(num,"OFF");return;}
#endif
    if(P_KIND(r)==R_MOD&&P_C(r)>=61){
        int mode=engine_pitch_range_field(P_A(r),0);
        unsigned field=P_C(r)-58;
        if(!mode||(field==5&&mode!=2)){put_s(num,"-");return;}
        if(field==5){put_i(num,v-1);return;}
        const int note=engine_pitch_range_note(P_A(r),field==PITCH_F_HIGH);
        if(note<0)put_s(num,"-");else put_note(num,note);
        if(mode==PITCH_PROJECT_KEY)put_i(put_s(unit,"DEG "),v+1);
        return;
    }
    if(P_KIND(r)==R_MOD&&P_C(r)>=9&&P_C(r)<18&&(P_C(r)-9)%3==2){put_i(num,v-127);return;}
    if(P_KIND(r)==R_MODSTAT&&P_C(r)==1){if(!v)put_s(num,"-");else put_i(num,v);return;}
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(P_KIND(r)==R_REVIEW&&P_A(r)==1&&v==65){put_s(num,"ALL");return;}
#endif
    if (!d || P_KIND(r) == R_ACT)
        return;
    if(P_KIND(r)==R_KPRESET&&!P_C(r)){put_i(num,v+1);return;}
    if(P_KIND(r)==R_KICK){int f=P_C(r);if(f==HK_SH||f==HK_WH){put_i(num,v*500/127);put_s(unit,"ms");return;}if(f==HK_SD||f==HK_WD){put_i(num,5+v*2995/127);put_s(unit,"ms");return;}if(f==HK_SA||f==HK_WA||f==HK_CLEN){put_i(num,v?v:(f==HK_CLEN?1:0));put_s(unit,"ms");return;}if(f==HK_CTONE){put_i(num,(int)(800.0f*fm_powf(15.0f,(float)v/127.0f)));put_s(unit,"Hz");return;}}
    if(P_KIND(r)==R_KICK && ((P_C(r)>=8&&P_C(r)<=11)||P_C(r)==19||P_C(r)==23||P_C(r)==HK_SC||P_C(r)==HK_WC)){put_i(num,(v-64)*100/(v<64?64:63));put_s(unit,"%");return;}
    if (xp_has_names(d)) {
        put_s(num, xp_choice(d,v));
        return;
    }
    if (P_KIND(r) == R_TAPE) {
        if (v < 16)
            put_s(num, "DIGI");
        else {
            put_i(num, (v - 16) * 100 / 111);
            put_s(unit, "%");
        }
        return;
    }
    if (is_pan(r)) {                                     /* L64 .. C .. R63 */
        if (v == 64)
            put_s(num, "C");
        else
            put_i(put_s(num, v < 64 ? "L" : "R"), v < 64 ? 64 - v : v - 64);
        return;
    }
    switch (P_KIND(r)) {
    case R_STRIP:
        if(P_C(r)<2){put_i(num,variant_field_get(&proj.variant.strip[P_A(r)],P_C(r)));put_s(unit,"Hz");}
        else {put_i(num,P_C(r)==VP_CEILING?-v:v);put_s(unit,P_C(r)==VP_RELEASE?"ms":P_C(r)==VP_CEILING?"dBFS":"dB");}
        return;

    case R_ENG:
        if (P_A(r) == T_MST) {                              /* the master formats itself: "-12dB" */
            char t[16], *q = t;
            engine_master_format(P_C(r), t);
            while (*q && (*q == '-' || *q == '.' || (*q >= '0' && *q <= '9')))
                q++;
            put_s(unit, q);
            *q = 0;
            put_s(num, t);
            return;
        }
        if (P_A(r) == T_MIX) {
            if (P_C(r) == 0) {                              /* level: 100 = 0 dB, square law */
                if (!v)
                    put_s(num, "OFF");
                else {
                    float db = 12.0412f * fm_log2f((float)v / 100.0f);
                    int t10 = (int)(db * 10.0f + (db < 0 ? -0.5f : 0.5f));
                    char *q = num;
                    if (t10 > 0)
                        *q++ = '+';
                    else if (t10 < 0)
                        *q++ = '-';
                    t10 = t10 < 0 ? -t10 : t10;
                    q = put_i(q, t10 / 10);
                    if (t10 < 100 && t10 % 10) {
                        *q++ = '.';
                        put_i(q, t10 % 10);
                    }
                    put_s(unit, "dB");
                }
                return;
            }
            put_i(num, v * 100 / 127);
            put_s(unit, "%");
            return;
        }
        put_i(num, v);
        return;
    case R_DLEN:
    case R_BLEN: put_i(num, v + 1); put_s(unit, "st"); return;
    case R_BTRANS: {
        char *q = num;
        if (v > 24)
            *q++ = '+';
        put_i(q, v - 24);
        put_s(unit, "st");
        return;
    }
    case R_SWING: put_i(num, 50 + v / 4); put_s(unit, "%"); return;
    case R_GEN:
        if (P_C(r) == G_OCTS || P_C(r) == G_BASE)
            put_i(num, v + 1);
        else if (P_C(r) == G_MUT) {
            if (!v)
                put_s(num, "OFF");
            else {
                put_i(num, v);
                put_s(unit, "bar");
            }
        } else {
            put_i(num, v);
            put_s(unit, "%");
        }
        return;
    case R_BRKSET: put_i(num, v); put_s(unit, "%"); return;
    case R_TEMPO: put_i(num, v + 20); put_s(unit, "bpm"); return;
    case R_RANDOM: if(!v)put_s(num,P_C(r)?"ALL":"KEEP");else put_i(num,v);return;
    case R_CAPTURE: put_i(put_s(num,"P"),v+1);return;
    case R_VARIATION: put_i(num,v+(P_C(r)==3));return;
    case R_DRUMGEN: put_i(num,v+(P_C(r)==3));return;
    case R_NEWGEN: put_i(num,v+1);return;
    case R_SBAR: put_i(num, v + 1); return;
    case R_COPYCFG: num[0]='P';put_i(num+1,v+1);return;
    case R_SPAT: num[0] = 'P'; put_i(num + 1, v + 1); return;
    case R_MIDICH: if (v) put_i(num, v); else put_s(num, "OFF"); return;
    case R_SREP: num[0] = 'x'; put_i(num + 1, v + 1); return;
    case R_SLEN: put_i(num, v); put_s(unit, arrangement_panel_locked()?"blk":"bar"); return;
    default: put_i(num, v); return;
    }
}
static void pref_value(pref_t r, char *num, char *unit) { pref_value_of(r, pref_get(r), num, unit); }

/* ===================================================================== pages === */
#ifdef X0X_MODULATION_PROJECT
#define MAXPAGES 18
#else
#define MAXPAGES 14
#endif
/* page groups: whose values a page holds (the SEL list's headers, the header's colour) */
enum { GR_NONE, GR_TRACK, GR_TMIX, GR_KIT, GR_PAT, GR_SOUND, GR_MORE,
       GR_MIDI, GR_AUDIO, GR_KEYS, GR_PROJECT, GR_SYSTEM, GR_COPY };   /* (the last five: GLO's sections) */
#define MAXMORE 14
typedef struct {
    pref_t r[MAXPAGES][4];
    char title[MAXPAGES][12];
    uint8_t group[MAXPAGES];
    int n;
    pref_t more[MAXMORE];              /* the screen's other knobs: only in SEL's list, under MORE */
    int nmore;
} pages_t;
static pages_t pg;
static uint8_t pg_grp;                 /* the group pages added now belong to */
static void more(pref_t r)
{
    if (P_KIND(r) != R_NONE && pg.nmore < MAXMORE)
        pg.more[pg.nmore++] = r;
}

static ARP_UI_COLD void title(int i, const char *s)
{
    int k = 0;
    while (s[k] && k < 11) {
        pg.title[i][k] = s[k];
        k++;
    }
    pg.title[i][k] = 0;
}

static ARP_UI_COLD void add_page(const char *t, pref_t a, pref_t b, pref_t c, pref_t d)
{
    if (pg.n >=
#ifdef X0X_MODULATION_PROJECT
        (ui.view==V_MOD?MAXPAGES:ui.view==V_GEN?
#ifdef X0X_STAGGERED_MUTATION
        18
#else
        16
#endif
        :14)
#else
        MAXPAGES
#endif
       )
        return;
    pg.r[pg.n][0] = a;
    pg.r[pg.n][1] = b;
    pg.r[pg.n][2] = c;
    pg.r[pg.n][3] = d;
    title(pg.n, t);
    pg.group[pg.n] = pg_grp;
    pg.n++;
}

static POLY_COLD void add_eng_pages(int t, int v, int from, int to, const char *name)
{
    int n = engine_nparams(t, v), i;
    if (to > n)
        to = n;
    for (i = from; i < to && pg.n < MAXPAGES; i += 4) {
        int k;
        for (k = 0; k < 4; k++)
            pg.r[pg.n][k] = (i + k < to) ? PR(R_ENG, t, v, i + k) : NONE;
        title(pg.n, name);
        pg.group[pg.n] = pg_grp;
        pg.n++;
    }
}

#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
/* Live controls never invoke the older generator or rewrite base patterns. */
static int cur_page(void);
static int le_ui_page(void){return pg.n&&cur_page()<pg.n&&P_KIND(pg.r[cur_page()][0])==R_LEVOICE;}
static ARP_UI_COLD void le_ui_pages(void){
          add_page("LIVE EUCL",PR(R_LEVOICE,0,0,0),PR(R_LEVOICE,1,0,0),PR(R_LEVOICE,2,0,0),PR(R_LEVOICE,3,0,0));
          add_page("EUCL RATE",PR(R_LEVOICE,4,0,0),NONE,NONE,NONE);
          for(unsigned q=0;q<4;q++){static const char *const titles[]={"HITS LFO","LENGTH LFO","ROTATE LFO","RATE LFO"};unsigned f=5+q*7;
            add_page(titles[q],PR(R_LEVOICE,f,0,0),PR(R_LEVOICE,f+1,0,0),PR(R_LEVOICE,f+2,0,0),PR(R_LEVOICE,f+3,0,0));
            add_page("LFO RANGE",PR(R_LEVOICE,f+4,0,0),PR(R_LEVOICE,f+5,0,0),PR(R_LEVOICE,f+6,0,0),NONE);
          }
#ifdef X0X_STAGGERED_MUTATION
 if(is_303()&&ui.view==V_GEN){
 add_page("STAGGER",PR(R_LEVOICE,33,0,0),PR(R_LEVOICE,34,0,0),PR(R_LEVOICE,35,0,0),PR(R_LEVOICE,36,0,0));
 add_page("STAG ORDER",PR(R_LEVOICE,37,0,0),PR(R_LEVOICE,38,0,0),NONE,NONE);
 }
#endif
}
#else
#define le_ui_page() 0
#endif

static int name_is(const x0x_param_t *d, const char *n)
{
    const char *a = d ? xp_name(d) : "";
    while (*a && *a == *n) {
        a++;
        n++;
    }
    return !*a && !*n;
}
static pref_t find_ref(int t, int v, const char *n)
{
    int i;
    for (i = 0; i < engine_nparams(t, v); i++)
        if (name_is(engine_param(t, v, i), n))
            return PR(R_ENG, t, v, i);
    return NONE;
}

/* a drum track: its sound, four knobs a page (its DRIVE and DIST: SEL's list; its level, pan and sends:
 * MIX's 909 MIX / 808 MIX page) */
static POLY_COLD void add_track_pages(int t, int v)
{
    const char *nm = engine_voice_name(t, v);
    pref_t snd[NPARAMS_MAX];
    int n = 0, i;
    for (i = 0; i < engine_nparams(t, v) && n < NPARAMS_MAX; i++) {
        const x0x_param_t *d = engine_param(t, v, i);
        if (name_is(d, "Drive") || name_is(d, "Dist"))
            more(PR(R_ENG, t, v, i));
        else if (!name_is(d, "Level") && !name_is(d, "Pan") && !name_is(d, "Rev") && !name_is(d, "Dly"))
            snd[n++] = PR(R_ENG, t, v, i);
    }
    pg_grp = GR_TRACK;
    for (i = 0; i < n; i += 4)
        add_page(nm, snd[i], i + 1 < n ? snd[i + 1] : NONE, i + 2 < n ? snd[i + 2] : NONE, i + 3 < n ? snd[i + 3] : NONE);
}

/* where a screen's page is kept: per part on the part's screens (and TB-3PO), else one per screen */
static uint8_t *page_of(int view)
{
    return &ui.page[view][view == V_PART || view == V_SEQ || view == V_GEN
#ifdef X0X_MODULATION_PROJECT
 ||view==V_MOD
#endif
 ? ui.part : 0];
}

#ifndef X0X_HELP_TEXT_PACK
static POLY_COLD void build_pages(void)
{
#ifdef X0X_SYNTH_DRUM_FIRMWARE
    if(ui.mixsel>=UI_PARTS)ui.mixsel=0;
#endif
    int p = ui.part, b = bidx();
    pg.n = pg.nmore = 0;
    pg_grp = GR_NONE;
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(p==PART_BRK && (ui.view==V_PART || ui.view==V_SEQ || ui.view==V_GEN)){
        add_page("NO SAMPLER",NONE,NONE,NONE,NONE);return;
    }
#endif
    switch (ui.view) {
#ifdef X0X_COMPOSITION_REVIEW_UI
    case V_REVIEW:review_pages();break;
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
    case V_RLOCK:
        pg_grp=GR_SOUND;
        add_page("LOCK TARGET",PR(R_RLOCK,0,0,0),PR(R_RLOCK,0,0,1),PR(R_RLOCK,0,0,2),PR(R_RLOCK,0,0,3));
        add_page("LOCAL LOCKS",PR(R_RLOCK,0,0,5),PR(R_RLOCK,0,0,6),PR(R_RLOCK,0,0,7),PR(R_RLOCK,0,0,8));
        add_page("NOTE STEP",PR(R_RLOCK,0,0,4),PR(R_RLOCK,0,0,9),PR(R_RLOCK,0,0,13),PR(R_RLOCK,0,0,10));
        add_page("INHERITED",PR(R_RLOCK,0,0,10),PR(R_RLOCK,0,0,11),PR(R_RLOCK,0,0,12),PR(R_RLOCK,0,0,18));
        add_page("LAST AUTO",PR(R_RLOCK,0,0,14),PR(R_RLOCK,0,0,15),PR(R_RLOCK,0,0,16),PR(R_RLOCK,0,0,19));
        break;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    case V_CNST:
        pg_grp=GR_SOUND;
        add_page("PAD LIMITS",PR(R_CNST,0,0,0),PR(R_CNST,0,0,1),PR(R_CNST,0,0,2),PR(R_CNST,0,0,3));
        add_page("VOICE POLICY",PR(R_CNST,0,0,4),PR(R_CNST,0,0,7),PR(R_CNST,0,0,8),PR(R_CNST,0,0,9));
        add_page("SEED BYTES",PR(R_CNST,0,0,6),PR(R_CNST,0,1,6),PR(R_CNST,0,2,6),PR(R_CNST,0,3,6));
        add_page("LOCK FIELDS",PR(R_CNST,0,0,5),PR(R_CNST,0,1,5),PR(R_CNST,0,2,5),PR(R_CNST,0,3,5));
        add_page("LOCK POLICY",PR(R_CNST,0,4,5),PR(R_CNST,0,5,5),NONE,NONE);
        break;
#endif
#ifdef X0X_MODULATION_PROJECT
    case V_MOD:
        if(!is_303()){add_page("PICK SYNTH",NONE,NONE,NONE,NONE);break;}
        pg_grp=GR_SOUND;
        add_page("MODULATION",PR(R_MOD,b,0,0),PR(R_MODSTAT,b,0,0),PR(R_MODSTAT,b,0,1),NONE);
        add_page("LFO1 SOURCE",PR(R_MOD,b,0,1),PR(R_MOD,b,0,3),PR(R_MOD,b,0,4),PR(R_MOD,b,0,2));
        add_page("LFO2 SOURCE",PR(R_MOD,b,0,5),PR(R_MOD,b,0,7),PR(R_MOD,b,0,8),PR(R_MOD,b,0,6));
        add_page("LFO FINE",PR(R_MOD,b,1,2),PR(R_MOD,b,2,2),PR(R_MOD,b,1,6),PR(R_MOD,b,2,6));
        for(unsigned route=0;route<3;route++)add_page(route==0?"ROUTE 1":route==1?"ROUTE 2":"ROUTE 3",PR(R_MOD,b,0,9+route*3),PR(R_MOD,b,0,10+route*3),PR(R_MOD,b,0,11+route*3),NONE);
        add_page("PITCH LFO",PR(R_MOD,b,0,58),PR(R_MOD,b,0,59),PR(R_MOD,b,0,60),NONE);
        add_page("PITCH LIMITS",PR(R_MOD,b,0,61),PR(R_MOD,b,0,62),PR(R_MOD,b,0,63),NONE);
        add_page("PAT FILTER",PR(R_MOD,b,0,18),PR(R_MOD,b,0,19),PR(R_MOD,b,0,20),PR(R_MOD,b,0,21));
        add_page("PAT TIMING",PR(R_MOD,b,0,22),PR(R_MOD,b,0,23),PR(R_MOD,b,0,24),PR(R_MOD,b,0,25));
        add_page("PAT FINE",PR(R_MOD,b,1,21),PR(R_MOD,b,1,23),PR(R_MOD,b,1,24),PR(R_MOD,b,2,24));
        for(unsigned page=0;page<8;page++){char t[12];put_i(put_s(t,"ENV "),page*4+1);add_page(t,PR(R_MOD,b,0,26+page*4),PR(R_MOD,b,0,27+page*4),PR(R_MOD,b,0,28+page*4),PR(R_MOD,b,0,29+page*4));}
        break;
#endif
    case V_HOME:                                       /* the pattern: how the parts run through it */
    case V_GLO:
        add_page("PERFORM", PR(R_TEMPO, 0, 0, 0), PR(R_SWING, 0, 0, 0), PR(R_ENG, T_MST, 0, MST_DJF),
                 PR(R_ENG, T_MST, 0, MST_PUMP));
        break;
    case V_SEQ:                                        /* the part's steps: how its pattern runs */
        pg_grp = GR_PAT;
        if (is_drum())
            add_page("SEQUENCE", PR(R_DLEN, p, 0, 0), PR(R_DRATE, p, 0, 0), NONE, NONE);   /* (the swing: HOME's, all parts') */
        else if (is_303())
        {
            add_page("SEQUENCE", PR(R_BLEN, b, 0, 0), PR(R_BRATE, b, 0, 0), PR(R_BDIR, b, 0, 0), PR(R_BTRANS, b, 0, 0));
            pg_grp = GR_NONE;                          /* (not the pattern's: no P1 in its name) */
            add_page("KEYS", PR(R_FREEPLAY, b, 0, 0), NONE, NONE, NONE);
        }
        else UI_SAMPLER_IF {
            add_page("GROOVE", PR(R_BRKSET, 0, 0, BRK_COMPLEX), PR(R_BRKSET, 0, 0, BRK_ANCHOR),
                     PR(R_BRKSET, 0, 0, BRK_ROLL), PR(R_BRKSET, 0, 0, BRK_FILL));
            add_page("RETRIG", PR(R_BRKSET, 0, 0, BRK_R2), PR(R_BRKSET, 0, 0, BRK_R3), PR(R_BRKSET, 0, 0, BRK_R4),
                     PR(R_BRKSET, 0, 0, BRK_R8));
            more(PR(R_BRKSET, 0, 0, BRK_PHRASE));
            more(PR(R_BRKSET, 0, 0, BRK_ALEN));
            more(PR(R_BRKSET, 0, 0, BRK_BLEN));
        }
        {
            int lane=is_drum()?p*11+ui.sel[p]:is_303()?22+b:24;
            if(UI_SAMPLER_AND ui.part==PART_BRK && poly_expanded((const uint8_t *)&proj.sound))add_page("DIVISION",PR(R_RATEEXACT,lane,0,0),NONE,NONE,NONE);
            add_page("RATE POLICY",PR(R_RATEENABLE,lane,0,0),PR(R_SYNCLOCAL,lane,0,0),PR(R_RATEBOUNDARY,lane,0,0),PR(R_RATEHYST,lane,0,0));
        }
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        if(is_drum()||is_303()){
          le_ui_pages();
        }
#endif
        break;
    case V_PART:                                       /* the part's sound */
        if (!is_drum() || ui.sel[p] < 11) {
            int lane = is_drum() ? p * 11 + ui.sel[p] : is_303() ? 22 + b : 24;
            pg_grp = GR_NONE;
            add_page("STRIP DEFAULTS",PR(R_STRIPFLAG,lane,0,0),PR(R_STRIPDEFAULT,lane,0,0),PR(R_STRIPDEFAULT,lane,0,1),NONE);
        }
        if (is_drum()) {
            int t = p == PART_909 ? T_909 : T_808;
            add_track_pages(t, ui.sel[p]);
            if(p==PART_808&&ui.sel[p]==0){
             static const char *const titles[]={"KICK RAM","WAVE SHAPE","VELOCITY MOD","SYNTH ENV","WAVE ENV","ENV CURVES","CLICK","CLICK FX"};
             static const uint8_t fields[8][4]={{0,1,2,17},{3,4,5,7},{8,9,10,11},{HK_SENV,HK_SA,HK_SH,HK_SD},{HK_WENV,HK_WA,HK_WH,HK_WD},{HK_SC,HK_WC,HK_ATTACK,HK_PUNCH},{HK_CLICK,HK_CTONE,HK_CLEN,HK_CRUNCH},{HK_SMOOTH,HK_PTIME,HK_TAIL,HK_LEVEL}};
             static const uint8_t extras[]={HK_LOW,HK_MID,HK_HIGH,HK_CHANCE,HK_RANGE,HK_FILTER,HK_VPUNCH,HK_TIERS};
             int k;pg_grp=GR_TRACK;for(k=0;k<8;k++)add_page(titles[k],PR(R_KICK,0,0,fields[k][0]),PR(R_KICK,0,0,fields[k][1]),PR(R_KICK,0,0,fields[k][2]),k?PR(R_KICK,0,0,fields[k][3]):PR(R_KVEL,0,0,0));
             for(k=0;k<8;k++)more(PR(R_KICK,0,0,extras[k]));
            }

            pg_grp = GR_KIT;
            if (p == PART_909)                         /* (the kit's gain: the mixer's level does it) */
                add_page("KIT", PR(R_ENG, T_909, NDRUM, 1), NONE, NONE, NONE);
            else
                add_page("KIT", PR(R_ENG, T_808, NDRUM, 1),ui.sel[p]==0?PR(R_KPRESET,0,0,0):NONE,ui.sel[p]==0?PR(R_KPRESET,0,0,1):NONE,ui.sel[p]==0?PR(R_KPRESET,0,0,2):NONE);
        } else if (is_303()) {
            pg_grp = GR_SOUND;
#ifdef X0X_MODULATION_PROJECT
            more(PR(R_ACT,ACT_MODULATION,0,0));
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
            add_page(b?"SYNTH 2 ENG":"SYNTH 1 ENG",PR(R_PHASE,b?0:1,0,0),PR(R_PHASE,b?0:1,0,1),PR(R_PHASE,b?0:1,0,2),PR(R_PHASE,b?0:1,0,3));
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
            add_page("OCTAVE FOLD",PR(R_FOLD,b,0,0),PR(R_FOLD,b,0,1),PR(R_FOLD,b,0,2),PR(R_FOLD,b,0,3));
#ifdef X0X_ARP_PROTOTYPE
            add_page("ARP SOURCE",PR(R_ARP,b,0,0),PR(R_ARP,b,0,5),PR(R_NONE,0,0,0),PR(R_NONE,0,0,0));
            add_page("ARP NOTES",PR(R_ARP,b,0,1),PR(R_ARP,b,0,2),PR(R_ARP,b,0,3),PR(R_ARP,b,0,4));
#endif
#endif
            if(!engine_synth_get((unsigned)b,0)){
#else
            if(b==1)add_page("303B ENGINE",PR(R_PHASE,0,0,0),PR(R_PHASE,0,0,1),PR(R_PHASE,0,0,2),PR(R_PHASE,0,0,3));
            if(b==0 || !engine_phase_get(0)){
#endif
            add_page("TONE", PR(R_ENG, T_303, b, BASS303_CUTOFF), PR(R_ENG, T_303, b, BASS303_RESO),
                     PR(R_ENG, T_303, b, BASS303_ENVMOD), PR(R_ENG, T_303, b, BASS303_DECAY));
            add_page("VOICE", PR(R_ENG, T_303, b, BASS303_ACCENT), PR(R_ENG, T_303, b, BASS303_WAVE),
                     PR(R_ENG, T_303, b, BASS303_DRIVE), PR(R_ENG, T_303, b, BASS303_SLIDE));
            more(PR(R_ENG, T_303, b, BASS303_TUNE));
            more(PR(R_ENG, T_303, b, BASS303_VOLUME));
            more(PR(R_ENG, T_303, b, BASS303_DRVTYPE));
            more(PR(R_ENG, T_303, b, BASS303_ACCDEC));
            }
        } else UI_SAMPLER_IF {
            pg_grp = GR_PAT;                           /* (its groove and retrigs: SEQ) */
            add_page("LOOPS", PR(R_BRKSLOT, 0, 0, 0), PR(R_BRKSLOT, 1, 0, 0), PR(R_BRKSET, 0, 0, BRK_BCHANCE),
                     PR(R_ENG, T_BRK, 0, 1));
            more(PR(R_ENG, T_BRK, 0, 0));
        }
        if(!is_drum() || ui.sel[p]<11){
            int lane=is_drum()?p*11+ui.sel[p]:is_303()?22+b:24;
            pg_grp=GR_NONE;
            add_page("STRIP FILTERS",PR(R_STRIP,lane,0,0),PR(R_STRIP,lane,0,1),PR(R_STRIPFLAG,lane,0,1),PR(R_STRIPFLAG,lane,0,2));
            add_page("STRIP LIMITER",PR(R_STRIP,lane,0,2),PR(R_STRIP,lane,0,3),PR(R_STRIP,lane,0,4),PR(R_STRIPFLAG,lane,0,3));
            add_page("STRIP SYNC",PR(R_SYNCLOCAL,lane,0,0),
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
                     (is_drum()||is_303())?PR(R_LEVOICE,0,0,0):NONE,
#else
                     NONE,
#endif
                     NONE,NONE);
        }
        break;
    case V_GEN:
        pg_grp = GR_PAT;
        if(is_drum()){
            add_page("RHYTHM",PR(R_DRUMGEN,0,0,0),PR(R_DRUMGEN,0,0,1),PR(R_DRUMGEN,0,0,2),PR(R_DRUMGEN,0,0,3));
            add_page("VARIATION",PR(R_VARIATION,0,0,0),PR(R_VARIATION,0,0,1),PR(R_VARIATION,0,0,2),PR(R_VARIATION,0,0,3));
            add_page("VAR OPTIONS",PR(R_VARIATION,0,0,4),PR(R_VARIATION,0,0,5),PR(R_VARIATION,0,0,6),PR(R_VARIATION,0,0,7));
            add_page("FREEZE / STORE",PR(R_CAPTURE,0,0,0),NONE,NONE,NONE);
            add_page("RANDOM SIZE",PR(R_RANDOM,0,0,0),NONE,NONE,NONE);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        le_ui_pages();
#elif defined(X0X_EUCLIDEAN_PROJECT)
            add_page("EUCLIDEAN",PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),PR(R_DLEN,p,0,0),PR(R_DRATE,p,0,0));
        add_page("EUCL SCOPE",PR(R_EUCLIDEAN,0,0,2),PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),NONE);
#endif
            break;}
        add_page("GENERATE", PR(R_GEN, b, 0, G_DENS), PR(R_GEN, b, 0, G_ACC), PR(R_GEN, b, 0, G_SLIDE),
                 PR(R_GEN, b, 0, G_OCTS));
        add_page("SCALE", PR(R_GEN, b, 0, G_ROOT), PR(R_GEN, b, 0, G_SCALE), PR(R_GEN, b, 0, G_BASE),
                 PR(R_GEN, b, 0, G_MUT));
        add_page("CONSTRAINED",PR(R_NEWGEN,b,0,0),PR(R_NEWGEN,b,0,1),PR(R_RANDOM,0,0,0),PR(R_RANDOM,0,0,1));
        add_page("VARIATION",PR(R_VARIATION,1,0,0),PR(R_VARIATION,1,0,1),PR(R_VARIATION,1,0,2),PR(R_VARIATION,1,0,3));
        add_page("VAR OPTIONS",PR(R_VARIATION,1,0,4),PR(R_VARIATION,1,0,5),PR(R_VARIATION,1,0,6),PR(R_NEWGEN,b,0,0));
        add_page("FREEZE / STORE",PR(R_CAPTURE,0,0,0),NONE,NONE,NONE);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        le_ui_pages();
#elif defined(X0X_EUCLIDEAN_PROJECT)
        add_page("EUCLIDEAN",PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),PR(R_BLEN,b,0,0),PR(R_BRATE,b,0,0));
        add_page("EUCL SCOPE",PR(R_EUCLIDEAN,0,0,2),PR(R_EUCLIDEAN,0,0,0),PR(R_EUCLIDEAN,0,0,1),NONE);
#endif
        break;
    case V_FX:                                         /* (each part's sends: MIX's PARTS) */
        add_page("REVERB", PR(R_ENG, T_FX, 0, FX_RV_DECAY), PR(R_ENG, T_FX, 0, FX_RV_TONE), NONE, NONE);
        add_page("DELAY", PR(R_ENG, T_FX, 0, FX_DL_TIME), PR(R_ENG, T_FX, 0, FX_DL_FDBK),
                 PR(R_ENG, T_FX, 0, FX_DL_TONE), PR(R_TAPE, 0, 0, 0));
        more(PR(R_ENG, T_FX, 0, FX_RV_HPF));
        more(PR(R_ENG, T_FX, 0, FX_RV_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_HPF));
        more(PR(R_ENG, T_FX, 0, FX_DL_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_PING));
        break;
    case V_MIX:                                        /* a channel picked with a black key, its four knobs */
        add_page("PARTS", PR(R_ENG, T_MIX, ui.mixsel, MX_LEVEL), PR(R_ENG, T_MIX, ui.mixsel, MX_PAN),
                 PR(R_ENG, T_MIX, ui.mixsel, MX_REV), PR(R_ENG, T_MIX, ui.mixsel, MX_DLY));
        for (p = 0; p < NKIT; p++) {                    /* each drum machine's tracks: LEVEL, PAN, REV, DLY */
            int t = p ? T_808 : T_909, v = ui.sel[p];
            add_page(p ? "PS-808 MIX" : "PS-909 MIX", find_ref(t, v, "Level"), find_ref(t, v, "Pan"), find_ref(t, v, "Rev"),
                     find_ref(t, v, "Dly"));
        }
        add_page("MASTER", PR(R_ENG, T_FX, 0, FX_DRIVE), PR(R_ENG, T_MST, 0, MST_COMP1), PR(R_ENG, T_MST, 0, MST_PUMP),
                 PR(R_ENG, T_MST, 0, MST_DJF));
        more(PR(R_ENG, T_MST, 0, MST_THRESH));
        more(PR(R_ENG, T_MST, 0, MST_RATIO));
        more(PR(R_ENG, T_MST, 0, MST_ATTACK));
        more(PR(R_ENG, T_MST, 0, MST_RELEASE));
        more(PR(R_ENG, T_MST, 0, MST_MAKEUP));
        more(PR(R_ENG, T_MST, 0, MST_MIX));
        more(PR(R_ENG, T_MST, 0, MST_PUMPSRC));
        more(PR(R_ENG, T_MST, 0, MST_RESO));
        more(PR(R_ENG, T_MST, 0, MST_LIMIT));
        more(PR(R_ENG, T_FX, 0, FX_DIST));
        more(PR(R_ENG, T_FX, 0, FX_COMP));
        more(PR(R_ENG, T_FX, 0, FX_VOLUME));
        break;
    case V_PERF:
        add_page("PERF", PR(R_STALLS, 0, 0, 0), NONE, NONE, NONE);
        break;
    case V_SONG:
        add_page("BLOCK", PR(R_SBAR, 0, 0, 0), PR(R_SREP, 0, 0, 0),
                 PR(R_SACTIVE, 0, 0, 0), NONE);
        add_page("PATTERNS", PR(R_SPAT, PART_808, 0, 0), PR(R_SPAT, PART_909, 0, 0),
                 PR(R_SPAT, PART_303A, 0, 0), PR(R_SPAT, PART_303B, 0, 0));
        more(PR(R_BMODE, 0, 0, 0));
        more(PR(R_BDEGREE, 0, 0, 0));
#ifndef X0X_SYNTH_DRUM_FIRMWARE
        more(PR(R_SPAT, PART_BRK, 0, 0));
#endif
        break;
    default: break;
    }
    if (pg.n == 0)
        add_page("", NONE, NONE, NONE, NONE);
    if (*page_of(ui.view) >= pg.n)
        *page_of(ui.view) = 0;
}

#else
#include "page_titles_packed.inc"
#endif

static int cur_page(void) { return *page_of(ui.view); }
#ifdef X0X_EUCLIDEAN_PROJECT
static int euclidean_page(void){return ui.view==V_GEN&&cur_page()<pg.n&&P_KIND(pg.r[cur_page()][0])==R_EUCLIDEAN;}
#endif

/* MIX's page of a drum machine's tracks: which machine (0 / 1), -1 = not one */
static int drum_mix_kit(unsigned page)
{
    /* Each kit mixer starts with a Level reference owned by one drum voice. */
    pref_t level = pg.r[page][0];
    if (P_KIND(level) != R_ENG || P_B(level) >= NDRUM) return -1;
    if (P_A(level) == T_909) return PART_909;
    if (P_A(level) == T_808) return PART_808;
    return -1;
}

static int drum_mix_page(void)
{
    return ui.view == V_MIX ? drum_mix_kit(cur_page()) : -1;
}

/* a drum machine's page of the selected track's own sound (not the whole kit's: SENDS, PART, KIT) */
static int track_page(void)
{
    int g = pg.group[cur_page()];
    return ui.view == V_PART && is_drum() && (g == GR_TRACK || g == GR_TMIX);
}

/* ===================================================================== lists === */
/* A list is rows of refs. SEL on a page opens the list of every page's knobs (the deep view);
 * GLOBAL is a list of its own. SELECT moves, ALGORITHM changes, SEL runs an action. */
#ifdef X0X_MODULATION_PROJECT
#define LIST_MAX 72
static int list_limit(void){return ui.view==V_MOD?72:64;}
#else
#define LIST_MAX 64
#define list_limit() LIST_MAX
#endif
static pref_t list_rows[LIST_MAX];
static char list_title[16];

static ARP_UI_COLD void list_add(pref_t r)
{
    int i;
    if (P_KIND(r) == R_NONE || P_KIND(r) == R_SACTIVE || ui.list_n >= list_limit())
        return;
    for (i = 0; i < ui.list_n; i++)                   /* a ref on two pages (LEVEL) lists once */
        if (list_rows[i] == r)
            return;
    list_rows[ui.list_n++] = r;
}

/* a list section's name: whose values follow */
static POLY_COLD void hdr_name(int g, char *t)
{
    const char *who = is_drum() ? engine_voice_name(ui.part == PART_909 ? T_909 : T_808, ui.sel[ui.part]) : PART_N[ui.part];
    switch (g) {
    case GR_TRACK: put_s(put_s(t, who), ": THIS TRACK"); break;
    case GR_TMIX: put_s(put_s(t, who), ": TRACK MIX"); break;
    case GR_KIT: put_s(put_s(t, PART_N[ui.part]), ": ALL TRACKS"); break;
    case GR_PAT: put_s(put_i(put_s(t, "P"), seq.ppat[ui.part] + 1), ": THE PATTERN"); break;
    case GR_MORE: put_s(t, "MORE"); break;
    case GR_COPY: put_s(t,"COPY/PASTE SEQUENCES");break;
    case GR_MIDI: put_s(t, "MIDI"); break;
    case GR_AUDIO: put_s(t, "AUDIO"); break;
    case GR_KEYS: put_s(t, "KEYS AND SCREEN"); break;
    case GR_PROJECT: put_s(t, "PROJECT"); break;
    case GR_SYSTEM: put_s(t, "SYSTEM"); break;
    default: put_s(put_s(t, PART_N[ui.part]), ": THE SOUND"); break;
    }
}

static int list_skip(int i) { return i < ui.list_n && P_KIND(list_rows[i]) == R_HDR; }

static POLY_COLD void open_list_of_pages(void)
{
    int p, k, last = -1, groups = 0;
    ui.list_n = 0;
    for (p = 0; p < pg.n; p++)
        if (pg.group[p] != (p ? pg.group[p - 1] : GR_NONE))
            groups++;
    for (p = 0; p < pg.n; p++) {
        if (groups > 1 && pg.group[p] != last && ui.list_n < list_limit())
            list_rows[ui.list_n++] = PR(R_HDR, pg.group[p], 0, 0);
        last = pg.group[p];
        for (k = 0; k < 4; k++)
            list_add(pg.r[p][k]);
    }
    if (pg.nmore && ui.list_n < list_limit())              /* the knobs no page has */
        list_rows[ui.list_n++] = PR(R_HDR, GR_MORE, 0, 0);
    for (k = 0; k < pg.nmore; k++)
        list_add(pg.more[k]);
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(ui.view==V_GEN)list_add(PR(R_ACT,ACT_REVIEW,0,0));
#endif
    if (ui.view == V_PERF)
        list_add(PR(R_ACT, ACT_PERF_TEST, 0, 0));
    if (ui.view == V_SONG) {
        list_add(PR(R_ACT, ACT_BLOCK_DUP,0,0));
        list_add(PR(R_ACT, ACT_BLOCK_NOTES,0,0));
        list_add(PR(R_ACT, ACT_BLOCK_QUEUE,0,0));
        list_add(PR(R_ACT, ACT_BLOCK_DEL,0,0));
        list_add(PR(R_SLEN, 0, 0, 0));
        if (!song()->len) list_add(PR(R_ACT, ACT_INTRO_128, 0, 0));
        list_add(PR(R_ACT, ACT_SONG_INS, 0, 0));
        list_add(PR(R_ACT, ACT_SONG_CLR, 0, 0));
        list_add(PR(R_AKEY,0,0,0));list_add(PR(R_ASCALE,0,0,0));
        list_add(PR(R_AFOLLOW,0,0,0));list_add(PR(R_AFOLLOW,1,0,0));
        list_add(PR(R_ACT,ACT_UNDO,0,0));
    }
    if (ui.view == V_SEQ)
        put_s(put_s(list_title, PART_N[ui.part]), " SEQ");
    else
        put_s(list_title, ui.view == V_PART ? PART_N[ui.part] : VIEW_N[ui.view]);
    ui.list_sel = ui.list_top = 0;
    while (list_skip(ui.list_sel))
        ui.list_sel++;
    ui.overlay = ui.list_n ? O_LIST : O_NONE;
}

#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
static void automatic_title(void){
 put_s(put_s(list_title,"AUTO: "),AUTOMATIC_STATE[automatic_get(5)]); /* longest14bytes; list_title capacity16 */
}
static void open_automatic(void){
 ui_external_edit(0);mutes_active=0;automatic_active=1;ui.list_n=0;
 for(unsigned field=0;field<6;field++)list_add(PR(R_AUTOMATIC,field,0,0));
 list_add(PR(R_ACT,ACT_AUTOMATIC_UNDO,0,0));list_add(PR(R_ACT,ACT_AUTOMATIC_REDO,0,0));list_add(PR(R_ACT,ACT_MUTES_SAVE,0,0));
 ui.view=V_GLO;ui.list_sel=ui.list_top=0;ui.overlay=O_LIST;automatic_title();
}
#endif
static void mutes_title(void){
#ifdef X0X_NAMED_GROUPS
 if(name_edit.active){char *q=put_i(put_s(list_title,"G"),name_edit.group+1);q=put_s(q,": ");memcpy(q,name_edit.name,8);q[8]=0;return;}
#endif
 performance_readback rb;engine_performance_readback(&rb);put_s(list_title,!rb.enabled?"MUTES OFF":rb.held?"MUTES: HELD":"MUTES");
}
static void open_mutes(void){
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 automatic_active=0;
#endif
#ifdef X0X_NAMED_GROUPS
 name_edit.active=0;
#endif
 ui_external_edit(0);ui.list_n=0;
 list_add(PR(R_MCFG,4,0,0));list_add(PR(R_MCFG,5,0,0));list_add(PR(R_MSTATE,0,0,0));list_add(PR(R_MSTATE,1,0,0));
 list_add(PR(R_MCFG,0,0,0));list_add(PR(R_MCFG,1,0,0));list_add(PR(R_MCFG,6,0,0));list_add(PR(R_MSTATE,2,0,0));
 list_add(PR(R_MCFG,2,0,0));list_add(PR(R_MCFG,3,0,0));
 list_add(PR(R_ACT,ACT_MUTES_UNDO,0,0));list_add(PR(R_ACT,ACT_MUTES_REDO,0,0));list_add(PR(R_ACT,ACT_MUTES_SAVE,0,0));
#ifdef X0X_NAMED_GROUPS
 list_add(PR(R_ACT,ACT_MNAME,0,0));
#endif
 ui.view=V_GLO;mutes_active=1;ui.list_sel=ui.list_top=0;ui.overlay=O_LIST;mutes_title();
}
#ifdef X0X_NAMED_GROUPS
static void open_group_name(void){
 group_names_readback rb;
 if(mod_ui_owned()||seq.playing||ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0){say("STOP / RELEASE INPUT",0);return;}
 if(engine_performance_group_names_read(&rb)){say("SETTINGS CHANGED: RETRY",0);return;}
 name_edit.epoch=rb.epoch;name_edit.clock=rb.clock;name_edit.group=mutes_group;name_edit.pos=0;memcpy(name_edit.name,rb.names.name[mutes_group],8);name_edit.active=1;
 ui.list_n=0;list_add(PR(R_MNAME,0,0,0));list_add(PR(R_MNAME,1,0,0));list_add(PR(R_ACT,ACT_MNAME_APPLY,0,0));list_add(PR(R_ACT,ACT_MNAME_CANCEL,0,0));ui.list_sel=ui.list_top=0;ui.overlay=O_LIST;mutes_title();
}
static void apply_group_name(void){
 if(!name_edit.active)return;
 name_edit.active=0;
 int rc=engine_performance_group_name_set(name_edit.group,name_edit.name,name_edit.epoch,name_edit.clock);
 if(rc){name_edit.active=1;say(rc==PCS_STALE?"CHANGED: REOPEN NAME":"STOP / FINISH FADE",0);return;}
 group_names_readback rb;int unchanged=!engine_performance_group_names_read(&rb)&&rb.epoch==name_edit.epoch;
 open_mutes();say(unchanged?"NAME UNCHANGED":"GROUP NAME APPLIED",0);
}
#endif
static void mutes_save_question(void){
 performance_readback rb;engine_performance_readback(&rb);mutes_save_epoch=rb.epoch;
 ask(ACT_MUTES_SAVE,(int)project_performance_save_witness(),
#ifdef X0X_LE_NATIVE_STORAGE
     project_performance_target_format()==22?"SAVE LIVE EUCLIDEAN?":
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
#ifdef X0X_NAMED_GROUPS
     project_performance_target_format()==20?"SAVE GROUP NAMES?":
#endif
     project_performance_target_format()==19?"SAVE AUTO BREAKS?":
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
#ifdef X0X_EXTENDED_HIERARCHY
     project_performance_target_format()==17?"SAVE FORMAT17 PROJECT?":
#endif
     project_performance_target_format()==16?"SAVE FORMAT16 PROJECT?":
     project_performance_target_format()==15?"SAVE FORMAT15 PROJECT?":
#endif
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
     #ifdef X0X_SCOPED_LOCKS_PROJECT
     project_performance_target_format()==14?"SAVE FORMAT14 PROJECT?":
#endif
     project_performance_target_format()==13?"SAVE FORMAT13 PROJECT?":
#endif
     project_performance_target_format()==12?"SAVE FORMAT12 PROJECT?":
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
     project_performance_target_format()==11?"SAVE FORMAT11 PROJECT?":
#endif
     project_performance_target_format()==10?"SAVE FORMAT10 PROJECT?":
#endif
     project_performance_target_format()==9?"SAVE FORMAT9 PROJECT?":
#endif
     "SAVE FORMAT8 PROJECT?","OLD FW CANNOT LOAD");
}
#endif
static POLY_COLD void open_global(void)
{
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    mutes_active=0;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    automatic_active=0;
#endif
#endif
    ui.list_n = 0;
    list_add(PR(R_ACT,ACT_COPY_SEQUENCES,0,0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_MIDI, 0, 0);
    list_add(PR(R_CCMODE,0,0,0));
#ifdef X0X_FOLLOW_CONTROL
    list_add(PR(R_CLKIN, 0, 0, 0));
#endif
    list_add(PR(R_CLKOUT, 0, 0, 0));
    list_add(PR(R_NOTEOUT, 0, 0, 0));
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    list_add(PR(R_ACT,ACT_CONSTRAINTS,0,0));
#ifdef X0X_SCOPED_LOCKS_PROJECT
    list_add(PR(R_ACT,ACT_RLOCK,0,0));
#endif
#endif
    for (int p = 0; p < UI_PARTS; p++)
        list_add(PR(R_MIDICH, p, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_AUDIO, 0, 0);
    list_add(PR(R_OUTLOUD, 0, 0, 0));
    list_add(PR(R_USBFULL, 0, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_KEYS, 0, 0);
    list_add(PR(R_KEYLED, 0, 0, 0));
    list_add(PR(R_KEYSOUND, 0, 0, 0));
#ifdef X0X_HOME_FILTER_FINE
    list_add(PR(R_FINECLICKS,0,0,0));
#endif
    list_add(PR(R_PALETTE, 0, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_PROJECT, 0, 0);
    list_add(PR(R_ACT, ACT_FREEZE_VOICE, 0, 0));
    list_add(PR(R_ACT, ACT_FREEZE_ALL, 0, 0));
    list_add(PR(R_ACT, ACT_UNDO, 0, 0));
    list_add(PR(R_ACT, ACT_SAVE, 0, 0));
    list_add(PR(R_AUTOSAVE, 0, 0, 0));
    list_add(PR(R_ACT, ACT_CLEAR_PAT, 0, 0));
    list_add(PR(R_ACT, ACT_RESET, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_SYSTEM, 0, 0);
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    list_add(PR(R_ACT,ACT_MUTES,0,0));
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    list_add(PR(R_ACT,ACT_AUTOMATIC,0,0));
#endif
#endif
    list_add(PR(R_ACT, ACT_PERF, 0, 0));
    list_add(PR(R_CORES, 0, 0, 0));
    list_add(PR(R_ACT, ACT_ABOUT, 0, 0));
    list_add(PR(R_BATT, 0, 0, 0));
    list_add(PR(R_SYNCMODE,0,0,0));
    put_s(list_title, "GLOBAL");
    ui.list_sel = ui.list_top = 0;
    while (list_skip(ui.list_sel))
        ui.list_sel++;
    ui.overlay = O_LIST;
}

/* Nested list state uses the existing title, not another persistent UI buffer. */
static int copy_sequences_open(void)
{return ui.view==V_GLO && list_rows[0]==PR(R_HDR,GR_COPY,0,0);}
static POLY_COLD void open_copy_sequences(void)
{
    ui.list_n=0;
    list_rows[ui.list_n++]=PR(R_HDR,GR_COPY,0,0);
    for(int k=0;k<4;k++)list_add(PR(R_COPYCFG,k,0,0));
    list_add(PR(R_ACT,ACT_SCOPED_PASTE,0,0));
    put_s(list_title,"COPY/PASTE SEQ");
    ui.list_sel=1;ui.list_top=0;ui.overlay=O_LIST;
}

/* ================================================================ questions === */
static void ask(int act, int arg, const char *q1, const char *q2)
{
    ui.ask_act = (uint8_t)act;
    ui.ask_arg = (uint32_t)arg;
    put_s(ui.ask_q[0], q1);
    put_s(ui.ask_q[1], q2 ? q2 : "");
    ui.overlay = O_ASK;
}

/* part `part` of a pattern has something to play */
static POLY_COLD int part_used(const pattern_t *pt, int part)
{
    int v, s;
    if (part < NKIT) {
        for (v = 0; v < NDRUM; v++)
            if (sm_any(pt->drum[part].hit[v]))
                return 1;
        return 0;
    }
    if (part == PART_BRK)
        return pt->brk.steps != 0;
    for (s = 0; s < NSTEPS; s++)
        if (bstep_gate(&pt->bass[part - NKIT].step[s]) != G_REST)
            return 1;
    return 0;
}

static POLY_COLD int pattern_used(const pattern_t *pt)
{
    if (long_tail((unsigned)(pt - proj.pat)))
        return 1;
    int v, s, used = pt->brk.steps != 0;
    for (v = 0; v < NDRUM; v++)
        used |= sm_any(pt->drum[0].hit[v]) | sm_any(pt->drum[1].hit[v]);
    for (s = 0; s < NSTEPS; s++)
        used |= bstep_gate(&pt->bass[0].step[s]) != G_REST || bstep_gate(&pt->bass[1].step[s]) != G_REST;
    return used;
}

/* motion lanes of one part pattern: gone, and the knobs back to their own values */
static POLY_COLD void clear_lanes(int pat, int part)
{
    int k;
    for (k = 0; k < NLANE; k++) {
        lane_t *l = &proj.arr.lane[k];
        if (l->used && l->pat == pat && l->part == part) {
            motion_clear(proj.arr.lane, k);
            if (l->t < NTARGETS)                      /* (T_PROB: no knob) */
                engine_set(l->t, l->v, l->i, proj.sound.v[l->t][l->v][l->i]);
        }
    }
}

#include "edit_primitives.inc"

/* Keep legacy publication exactly between note copy and motion allocation. */
static POLY_COLD int copy_part(int dst,int src,int part)
{
    edit_copy_notes(&proj,dst,src,part);
    clear_lanes(dst,part);
    return edit_copy_motion(&proj,dst,src,part);
}

/* ============================================================ help cards === */
/* Hold one button for HELP_HOLD ms without using it with anything: a card says what it does here,
 * its combinations included. A key, a turn or another button puts the card away (and the
 * combination works as always); letting go of the button after its card does nothing else. */
#define HELP_HOLD 900u
#define HELP_HOLD_SAVE 400u                    /* SAVE is held to copy: its card says what will be copied */
static int perf_testing(void);
#define HELP_LINES 7 /* constrained synth generator cards contain seven lines */
#ifdef X0X_HELP_TEXT_PACK
#define HELP_LINE_STORAGE(name) char name[HELP_LINES][40]
#else
#define HELP_LINE_STORAGE(name) const char *name[HELP_LINES]
#endif
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY / STOP", "REC", "OCT-", "OCT+"};

#ifndef X0X_HELP_TEXT_PACK
static POLY_COLD int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0, gen = ui.view == V_GEN, kbd = is_303() && ui.rec;
#define L(s) (l[n++] = (s))
    switch (b) {
    case B_FX: L("THE EFFECTS: REVERB, DELAY,"); L("TAPE AND KIT DRIVE"); L("AGAIN: THE NEXT PAGE"); break;
    case B_SEL: L("THIS SCREEN AS A LIST"); L("IN A LIST: RUN THE ACTION"); L("IN A QUESTION: YES"); break;
    case B_ENV:
        if (is_303()) { L("HOLD + KEY: AN ACCENT"); if (kbd) L("WRITING: + OCT: A REST"); }
        else if (is_drum()) { L("HOLD + WHITE KEY: ACCENT"); L("HOLD + BLACK KEY: LOUD HIT"); }
        else L("HOLD + KEY: AN ACCENT");
        L("HOLD + KNOB: ITS DEFAULT");
        break;
    case B_LFO:
        L("THE MIXER AND THE MASTER"); L("AGAIN: THE NEXT PAGE");
        if (ui.view == V_MIX) L("HOME + BLACK KEY: MUTE");
        if (is_303()) { L("HOLD + KEY: A SLIDE"); if (kbd) L("HOLD + OCT: A TIE"); }
        break;
    case B_EDIT: L("THE PART'S SOUND"); L("AGAIN: THE NEXT PAGE"); L("HOLD A STEP + KNOB: P-LOCK");
        L("HOLD A STEP + SELECT: ITS CHANCE"); break;
    case B_GLO: L("SETTINGS, SAVE, CLEAR,"); L("FACTORY RESET, PERFORMANCE"); L("AGAIN: CLOSE"); break;
    case B_HOME:
        #ifdef X0X_SYNTH_DRUM_FIRMWARE
        L("THE PATTERN: ALL FOUR PARTS");
#else
        L("THE PATTERN: ALL FIVE PARTS");
#endif
        L("AGAIN: THE SONG   + SELECT: TEMPO"); L("+ WHITE KEY: PATTERN");
        if (is_drum() && part_view()) L("+ BLACK KEY: MUTE THE TRACK");
        L("+ REC: UNDO   + PLAY: REDO"); L("LIST: BACK   QUESTION: NO");
        break;
    case B_SAVE: {                                   /* the pattern a copy takes */
        static char cp[40], cl[32];
        put_s(put_i(put_s(cp, "+ WHITE KEY: PASTE P"), seq.ppat[PART_909] + 1), " THERE");
        put_s(put_s(cl, "+ REC: CLEAR "), PART_N[ui.part]);
        L("TAP: SAVE EVERYTHING"); L(cp); L(ui.pbank ? "    TO P17-32 (+ OCT-: P1-16)" : "    TO P1-16 (+ OCT+: P17-32)"); L(cl);
        L("+ KNOB: FORGET ITS MOTION"); L(proj.set.autosave_off ? "AUTOSAVE IS OFF" : "STOPPED: SAVES BY ITSELF");
        break;
    }
    case B_ARP:
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        if(le_ui_page()){L("LIVE: SELECTED VOICE / PATTERN");L("PLAY MODE: PATTERN / EUCLIDEAN");L("HITS LENGTH ROTATE RATE");L("EACH PARAMETER HAS ITS OWN LFO");L("PATTERN MODE RESTORES BASE STEPS");break;}
#endif
#ifdef X0X_EUCLIDEAN_PROJECT
#ifdef X0X_EUCLIDEAN_LIVE_UI
        if(euclidean_page()&&seq.playing){for(unsigned i=0;i<7;i++)L(euclidean_live_help[i]);break;}
#endif
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
        if(euclidean_page()){for(unsigned i=0;i<5;i++)L(euclidean_scope_help[i]);break;}
#endif
        if(euclidean_page()){L("HITS ROTATE LENGTH RATE");L("NEXT PAGE: SOUND SCOPE");L("ALL+U1: USER1 GATES TOO");L("CONFIRM REPLACEMENT; HOME: NO");L("C L T: CHANGES LOCK TIES");break;}
#endif
        if(capture_page()){L("FREEZE THE CURRENT FULL PASS");L("OCT+: REQUEST; WAIT FOR END");L("KNOB1: DESTINATION P1-32");L("STOP; OCT-: STORE WITH UNDO");break;}
        if(gen && is_303() && cur_page()>=3){L("TEMPORARY PITCH VARIATION");L("OCT+: ARM; OCT-: OFF");L("STOP TO CHANGE THE RECIPE");L("AGAIN: OPTIONS / FREEZE");break;}
        if(is_drum() && gen && cur_page() && cur_page()!=4){L("TEMPORARY REPEAT VARIATION");L("OCT+: ARM TRACK/PATTERN");L("OCT-: OFF; STOP TO CHANGE");L("BASE PATTERN IS NEVER WRITTEN");break;}
        if(is_drum()){L("DRUM RHYTHM: SELECT A TRACK");L("DENSITY, STEPS, ANCHOR, SEED");L("STOP; OCT+: NEW, OCT-: REPEAT");L("CONFIRM REPLACEMENT; HOME: NO");break;}
        L("TB-3PO: THE 303 LINE"); L("GENERATOR (303A, 303B)");
        if (gen && cur_page()==2) { L("STEPS: WHOLE LINE LENGTH");L("STEP ALL OR ONE NOTE ONLY"); L("OCT+: NEW; OCT-: SAME SEED");L("STOP; CONFIRM WITH UNDO"); }
        else if (gen) { L("OCT+: A NEW LINE"); L("OCT-: MUTATE IT"); }
        L("AGAIN: THE NEXT PAGE");
        break;
    case B_SEQ:
        L("THE PART'S STEPS: LENGTH, RATE"); L("AGAIN: THE NEXT PAGE"); L("HOLD A STEP + SELECT: ITS CHANCE");
        break;
    case B_PLAY: L("START / STOP"); L("HOME + PLAY: REDO"); break;
    case B_REC:
        L("RECORD ON / OFF:"); L(is_303() ? "THE KEYS PLAY AND WRITE NOTES" : "BLACK KEYS, KNOB MOVES");
        L("HOME + REC: UNDO"); L("SAVE + REC: CLEAR PART");
        break;
    case B_OCTDN:
    case B_OCTUP:
        if(capture_page()){L(b==B_OCTUP?"FREEZE CURRENT FULL PASS":"STORE TO CHOSEN PATTERN");L(b==B_OCTUP?"WAIT FOR END OF THIS PASS":"STOP FIRST; CONFIRM OR CANCEL");L("SOURCE PATTERN STAYS UNCHANGED");}
        else if(gen && ((is_drum() && cur_page() && cur_page()!=4) || (is_303() && cur_page()>=3)))L(b==B_OCTUP?"ARM REPEAT VARIATION":"TURN VARIATION OFF");
        else if(gen && is_drum())L(b==B_OCTUP?"DRUM RHYTHM: NEW SEED":"DRUM RHYTHM: REPEAT SEED");
        else if(gen && cur_page()==2)L(b==B_OCTUP?"CONSTRAINED: NEW SEED":"CONSTRAINED: REPEAT SEED");
        else if (gen) L(b == B_OCTUP ? "A NEW 303 LINE" : "MUTATE THE LINE");
        else if (kbd) { L("THE KEYBOARD'S OCTAVE"); L("LFO + OCT: A TIE  ENV + OCT: A REST"); }
        else if (ui.view == V_HOME || ui.view == V_SONG) L(b == B_OCTUP ? "PATTERNS 17-32" : "PATTERNS 1-16");
        else {
            L(b == B_OCTUP ? "THE NEXT 16 STEPS" : "THE 16 STEPS BEFORE"); L("PAGES: 1-16 17-32 33-48 49-64");
            if (is_303()) L("HOLDING A STEP: ITS OCTAVE");
        }
        break;
    default: break;
    }
#undef L
    return n;
}

#else
#if defined(X0X_EUCLIDEAN_LIVE_UI) || defined(X0X_MAIN_EUCLIDEAN_SCOPE)
#define help_lines euclidean_live_help_base
#endif
#include "help_text_packed.inc"
#if defined(X0X_EUCLIDEAN_LIVE_UI) || defined(X0X_MAIN_EUCLIDEAN_SCOPE)
#undef help_lines
static POLY_COLD int help_lines(int b,char l[HELP_LINES][40]){
#ifdef X0X_EUCLIDEAN_LIVE_UI
 if(b==B_ARP&&euclidean_page()&&seq.playing){for(unsigned i=0;i<7;i++)put_s(l[i],euclidean_live_help[i]);return 7;}
#endif
#ifdef X0X_MAIN_EUCLIDEAN_SCOPE
 if(b==B_ARP&&euclidean_page()){for(unsigned i=0;i<5;i++)put_s(l[i],euclidean_scope_help[i]);return 5;}
#endif
 return euclidean_live_help_base(b,l);
}
#endif
#endif

/* The copy gesture requires SAVE to stay held until the destination key. */
#define COPY_HOLD 250u
static uint8_t copy_prompt_shown;
static POLY_COLD void copy_tick(uint32_t btn, uint32_t keys)
{
    uint32_t m = 1u << B_SAVE;
    if (!(btn & m)) {
        copy_prompt_shown = 0;
        return;
    }
    if (!copy_prompt_shown && btn == m && !keys && !(ui.btn_used & m) && ui.overlay != O_ASK &&
        plat_ms() - ui.down_t[B_SAVE] >= COPY_HOLD && (int32_t)(ui.turn_t - ui.down_t[B_SAVE]) <= 0) {
        say("HOLD SAVE + WHITE KEY", 0);
        copy_prompt_shown = 1;
    }
}

static POLY_COLD void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0 || ui.overlay == O_ASK)
            ui.help = 0;                                 /* used with something, or let go */
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys || ui.overlay == O_ASK || perf_testing())
        return;                                          /* exactly one button, nothing else */
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && !(ui.btn_used & btn) && now - ui.down_t[i] >= (i == B_SAVE ? HELP_HOLD_SAVE : HELP_HOLD) &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                          /* its release now does nothing */
        }
}

/* ================================================================ undo === */
/* HOME + REC undoes, HOME + PLAY redoes (undo.c): everything after the settings is undoable, the
 * sound, the patterns, the song and the knob motion. A step is one gesture: what changed between
 * two quiet moments (UNDO_QUIET ms with nothing touched or held), or a whole recording pass. */
#define UNDO_QUIET 400u
#define UNDO_OFF __builtin_offsetof(project_t, sound)
static undo_t undo X0X_POOL;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
static uint8_t undo_shadow[__builtin_offsetof(project_t,performance) - UNDO_OFF] X0X_POOL __attribute__((aligned(4)));
#else
static uint8_t undo_shadow[sizeof(project_t) - UNDO_OFF] X0X_POOL __attribute__((aligned(4)));
#endif
#ifdef X0X_808_RESTORE_OWNER
static uint32_t undo_lanes; /* upper bits defer 808 owners until the full swap */
#else
static uint8_t undo_lanes;             /* the last undo / redo touched the knob motion */
#endif
static uint8_t undo_ready, reset_checkpoint_hold;
#ifdef X0X_SCOPED_LOCKS_PROJECT
static void scoped_locks_changed(void);
#endif
#ifdef X0X_MODULATION_PROJECT
static int mod_ui_owned(void){return external_edit;}
#endif
static void ui_draw_invalidate(void);

#ifdef X0X_WIDER_HIERARCHY_MEMORY
#include "hierarchy_locks.h"
/* Resource reservation only: no project codec, Undo region or dice binding. */
#ifdef X0X_EXTENDED_HIERARCHY
#include "hierarchy_generation.h"
#ifdef X0X_SPECIALISED_HIERARCHY
sx_table specialised_hierarchy_live X0X_POOL __attribute__((aligned(4),used));
static sx_table specialised_hierarchy_shadow X0X_POOL __attribute__((aligned(4),used));
#define extended_hierarchy_shadow (specialised_hierarchy_shadow.base)
#define hierarchy_shadow (extended_hierarchy_shadow.legacy)
#define HIER_LIVE_DATA ((uint8_t *)&specialised_hierarchy_live)
#define HIER_SHADOW_DATA ((uint8_t *)&specialised_hierarchy_shadow)
#define HIER_DATA_BYTES sizeof(sx_table)
#define HIER_DEFAULTS() do{sx_defaults(&specialised_hierarchy_live);sx_defaults(&specialised_hierarchy_shadow);}while(0)
#else
mx_table extended_hierarchy_live X0X_POOL __attribute__((aligned(4),used));
static mx_table extended_hierarchy_shadow X0X_POOL __attribute__((aligned(4),used));
#define hierarchy_shadow (extended_hierarchy_shadow.legacy)
#define HIER_LIVE_DATA ((uint8_t *)&extended_hierarchy_live)
#define HIER_SHADOW_DATA ((uint8_t *)&extended_hierarchy_shadow)
#define HIER_DATA_BYTES sizeof(mx_table)
#define HIER_DEFAULTS() do{mx_defaults(&extended_hierarchy_live);mx_defaults(&extended_hierarchy_shadow);}while(0)
#endif
#else
#ifdef X0X_HIERARCHY_GENERATION
#include "hierarchy_generation.h"
mh_table hierarchy_live X0X_POOL
#else
static mh_table hierarchy_live X0X_POOL
#endif
 __attribute__((aligned(4),used));
static mh_table hierarchy_shadow X0X_POOL __attribute__((aligned(4),used));
#define HIER_LIVE_DATA hierarchy_live.data
#define HIER_SHADOW_DATA hierarchy_shadow.data
#define HIER_DATA_BYTES sizeof(mh_table)
#define HIER_DEFAULTS() do{mh_defaults(&hierarchy_live);mh_defaults(&hierarchy_shadow);}while(0)
#endif
POLY_COLD uint32_t wider_hierarchy_memory_probe(unsigned field){
 if(!field)return 2*HIER_DATA_BYTES;
 const volatile uint8_t *live=HIER_LIVE_DATA,*shadow=HIER_SHADOW_DATA;uint32_t bits=0;
 for(unsigned i=0;i<HIER_DATA_BYTES;i++)bits|=live[i]|shadow[i];return bits;
}
#endif
#ifdef X0X_HIERARCHY_UNDO
static int hierarchy_nonzero(void){unsigned bits=0;for(unsigned i=0;i<HIER_DATA_BYTES;i++)bits|=HIER_LIVE_DATA[i];return bits!=0;}
#ifdef X0X_EXTENDED_HIERARCHY
static int hierarchy_extended_nonzero(void){unsigned bits=0;for(unsigned i=0;i<MX_EXT_BYTES;i++)bits|=extended_hierarchy_live.extension[i];return bits!=0;}
#ifdef X0X_SPECIALISED_HIERARCHY
static int hierarchy_specialised_nonzero(void){unsigned bits=0;for(unsigned i=0;i<SX_EXT_BYTES;i++)bits|=specialised_hierarchy_live.special[i];return bits!=0;}
static int hierarchy_specialised_valid(void){return sx_valid(&specialised_hierarchy_live);}
#endif
#endif
#endif
#ifdef X0X_WIDER_LOCK_MEMORY_RESERVATION
/* Resource pilot only. No lock addressing, project codec or controller binding. */
#ifdef X0X_WIDER_RUNTIME_LOCKS
volatile uint8_t wider_lock_ready X0X_POOL;
uint8_t wider_lock_plane[12928]
#else
static uint8_t wider_lock_plane[12928]
#endif
 __attribute__((section(".noinit"),aligned(4),used));
static uint8_t wider_lock_shadow[12928] X0X_POOL __attribute__((aligned(4),used));
static void wider_lock_memory_reset(void){
#ifdef X0X_WIDER_RUNTIME_LOCKS
 wider_lock_ready=0;
#endif
 for(unsigned i=0;i<12928;i++)wider_lock_plane[i]=wider_lock_shadow[i]=0;
#ifdef X0X_HIERARCHY_UNDO
 HIER_DEFAULTS();
#endif
#ifdef X0X_WIDER_RUNTIME_LOCKS
 wider_lock_ready=1;
#endif
}
#ifdef X0X_WIDER_LOCK_UNDO
static POLY_COLD uint32_t wider_lock_hash(uint32_t hash){for(unsigned i=0;i<sizeof wider_lock_plane;i++)hash=(hash^wider_lock_plane[i])*16777619u;
#ifdef X0X_HIERARCHY_UNDO
 for(unsigned i=0;i<HIER_DATA_BYTES;i++)hash=(hash^HIER_LIVE_DATA[i])*16777619u;
#endif
 return hash;}
#ifdef X0X_LIVE_SETTINGS_READBACK
#include "live_settings_dump.inc"
#endif
static POLY_COLD int wider_plane_nonzero(void){unsigned bits=0;for(unsigned i=0;i<sizeof wider_lock_plane;i++)bits|=wider_lock_plane[i];return bits!=0;}
#endif
#ifdef X0X_WIDER_PROJECT_REFERENCE
static POLY_COLD void wider_project_publish(const uint8_t *payload,unsigned bytes){
#ifdef X0X_WIDER_RUNTIME_LOCKS
 wider_lock_ready=0;
#endif
 memcpy(wider_lock_plane,payload,12928);
#ifdef X0X_HIERARCHY_UNDO
#ifdef X0X_EXTENDED_HIERARCHY
#ifdef X0X_SPECIALISED_HIERARCHY
 if(bytes==WR_SPECIALISED_PAYLOAD_BYTES||bytes==WR_EXTENDED_PAYLOAD_BYTES||bytes==WR_HIERARCHY_PAYLOAD_BYTES)(void)sx_unpack(payload+WR_PAYLOAD_BYTES,bytes-WR_PAYLOAD_BYTES,&specialised_hierarchy_live);
 else sx_defaults(&specialised_hierarchy_live);
#else
 if(bytes==WR_EXTENDED_PAYLOAD_BYTES||bytes==WR_HIERARCHY_PAYLOAD_BYTES)(void)mx_unpack(payload+WR_PAYLOAD_BYTES,bytes-WR_PAYLOAD_BYTES,&extended_hierarchy_live);
 else mx_defaults(&extended_hierarchy_live);
#endif
#else
#ifdef X0X_HIERARCHY_PROJECT
 if(bytes==WR_HIERARCHY_PAYLOAD_BYTES)(void)mh_unpack(payload+WR_PAYLOAD_BYTES,MH_WIRE_BYTES,&hierarchy_live);
 else
#else
 (void)bytes;
#endif
 mh_defaults(&hierarchy_live);
#endif
#endif
#ifdef X0X_WIDER_RUNTIME_LOCKS
 wider_lock_ready=1;
#endif
}
static POLY_COLD int wider_project_matches(const uint8_t *payload,unsigned bytes){
#ifdef X0X_SPECIALISED_HIERARCHY
 if(bytes==WR_SPECIALISED_PAYLOAD_BYTES)return !memcmp(payload,wider_lock_plane,12928)&&!memcmp(payload+WR_PAYLOAD_BYTES+16,HIER_LIVE_DATA,SX_DATA_BYTES);
 if(hierarchy_specialised_nonzero())return 0;
#endif
#ifdef X0X_HIERARCHY_PROJECT
#ifdef X0X_EXTENDED_HIERARCHY
 if(bytes==WR_EXTENDED_PAYLOAD_BYTES){if(memcmp(payload+WR_PAYLOAD_BYTES+16,HIER_LIVE_DATA,sizeof(mx_table)))return 0;}
 else if(bytes==WR_HIERARCHY_PAYLOAD_BYTES){if(hierarchy_extended_nonzero()||memcmp(payload+WR_PAYLOAD_BYTES+16,hierarchy_live.data,sizeof hierarchy_live))return 0;}
 else if(hierarchy_nonzero())return 0;
#else
 if(bytes==WR_HIERARCHY_PAYLOAD_BYTES){if(memcmp(payload+WR_PAYLOAD_BYTES+16,hierarchy_live.data,sizeof hierarchy_live))return 0;}
 else if(hierarchy_nonzero())return 0;
#endif
#else
 (void)bytes;
#endif
 return !memcmp(wider_lock_plane,payload,12928);
}
#endif
POLY_COLD uint32_t wider_lock_memory_probe(unsigned field){
 if(!field)return sizeof wider_lock_plane+sizeof wider_lock_shadow;
 uint32_t result=0;for(unsigned i=0;i<12928;i++)result|=wider_lock_plane[i]|wider_lock_shadow[i];return result;
}
#endif
#ifdef X0X_WIDER_LOCK_STREAM_PROTOTYPE
#include "wide_lock_stream.inc"
#endif
static void undo_start(void) {
#ifdef X0X_WIDER_LOCK_MEMORY_RESERVATION
#ifdef X0X_WIDER_PROJECT_REFERENCE
 memset(wider_lock_shadow,0,sizeof wider_lock_shadow); /* UI/Undo init cannot clear a loaded live plane. */
#else
 wider_lock_memory_reset();
#endif
#endif
 undo_init(&undo, (uint8_t *)&proj + UNDO_OFF, undo_shadow, sizeof undo_shadow);
#ifdef X0X_WIDER_LOCK_UNDO
 if(!undo_attach_tail(&undo,wider_lock_plane,wider_lock_shadow,sizeof wider_lock_plane)){undo_ready=0;return;}
#ifdef X0X_HIERARCHY_UNDO
 if(!undo_attach_hierarchy(&undo,HIER_LIVE_DATA,HIER_SHADOW_DATA,HIER_DATA_BYTES)){undo_ready=0;return;}
#endif
#endif
 undo_ready = 1; external_edit = 0; }

#ifdef X0X_CANVAS_PROJECT_IO
/* Main-loop project I/O owns the canvas tail until the synchronous call returns.
 * The staged project occupies the disjoint front. No audio owner uses either. */
static uint8_t *project_io_scratch(void){
    typedef char project_and_io_fit[(sizeof(project_t)+PLAT_STORE_MAX
#ifdef X0X_WIDER_PROJECT_REFERENCE
        +WR_STAGE_BYTES
#endif
        <=sizeof cv_px)?1:-1];
#ifdef X0X_LE_NATIVE_STORAGE
    typedef char euclidean_and_io_fit[(sizeof(project_t)+LE_BANK_BYTES+PLAT_STORE_MAX<=sizeof cv_px)?1:-1];
#endif
    uint8_t *base=cv_stage(0);
    if(!base)return 0;
    ui_draw_invalidate();
    return base+sizeof cv_px-PLAT_STORE_MAX;
}
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
enum {LEH_FLAG=16384u,LEH_MAGIC=0x4c45u};
static int le_history_payload_valid(const uint8_t *);
#endif
#ifdef X0X_TEMPO_PROFILES
#include "tempo_history.inc"
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#include "euclidean_history_ui.inc"
#endif
uint8_t *ui_project_stage(uint32_t bytes)
{
    uint8_t *p;
    if (seq.transport_stage || !engine_transport_reserve()) return 0;
    p = cv_stage(bytes);
    if (!p) engine_transport_release();
    else seq.transport_stage = 1;
    return p;
}
void ui_project_stage_finish(int loaded)
{
    ui_draw_invalidate();
    if (loaded) { cc_actions_reset(); reset_checkpoint_hold=0;
        if(seq.freeze){seq.freeze->state=FREEZE_RECORD;seq.freeze->count=0;}
    }
    if (loaded && undo_ready) { undo_reset(&undo); external_edit = 0; }
    if (seq.transport_stage) { seq.transport_stage = 0; engine_transport_release(); }
}
void ui_external_edit(int begin)
{
#ifdef X0X_INPUT_EVENT_DELIVERY
    if(begin)ui_input_retire();
#endif
    if (begin && external_edit) return;
    if (undo_ready) undo_commit(&undo);
    external_edit = (uint8_t)(begin != 0); ui.act_t = plat_ms();
}
void ui_external_changed(void) {
#ifdef X0X_INPUT_EVENT_DELIVERY
 ui_input_retire();
#endif
 mark_dirty(); ui.act_t = plat_ms(); }
void ui_external_sound(int target, int voice, int index, int value)
{
#ifdef X0X_INPUT_EVENT_DELIVERY
 ui_input_retire();
#endif
    pref_set(PR(R_ENG, target, voice, index), value); ui.act_t = plat_ms();
}
void ui_external_saved(void) { ui.dirty = 0; reset_checkpoint_hold=0; }

static void undo_tick(void)
{
    if (external_edit) return;
    if (perf_testing() || (ui.rec && seq.playing) || ui.btn || ui.keys || plat_ms() - ui.act_t < UNDO_QUIET ||
        (ui.frame & 3u))
        return;
    undo_commit(&undo);
}

/* a run of the project changed under the engine: the sound's pots go to the engine again */
static POLY_COLD void undo_changed(uint32_t off, uint32_t len)
{
#ifdef X0X_WIDER_LOCK_UNDO
    if(off>=undo.base_len){undo_lanes|=128u;return;}
    if(len>undo.base_len-off){undo_lanes|=128u;len=undo.base_len-off;}
#endif
    const uint32_t s0 = __builtin_offsetof(project_t, sound), s1 = s0 + sizeof(sound_t);
    const uint32_t l0 = __builtin_offsetof(project_t, arr) + __builtin_offsetof(arrange_t, lane);
    const uint32_t l1 = l0 + sizeof proj.arr.lane, v0 = __builtin_offsetof(project_t, variant) + __builtin_offsetof(variant_settings_t, strip);
    uint32_t a = off + UNDO_OFF, k;
#ifdef X0X_VOICE_PROFILES
    for(unsigned part=0;part<2;part++){
        uint32_t fold=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,fold)+part*2;
        uint32_t arp=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,arp)+part*sizeof(arp_project);
        if(a<fold+2&&a+len>fold)undo_lanes|=1u<<(21+part);
        if(a<arp+sizeof(arp_project)&&a+len>arp)undo_lanes|=1u<<(23+part);
    }
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    {uint32_t c=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,constraints);if(a<c+sizeof(note_constraint_config)&&a+len>c)undo_lanes|=64u;}
#ifdef X0X_SCOPED_LOCKS_PROJECT
    {uint32_t c=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,locks);if(a<c+sizeof(sl_table)&&a+len>c)undo_lanes|=128u;}
#endif
#endif
#ifdef X0X_MODULATION_PROJECT
    {uint32_t m=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,modulation);for(unsigned p=0;p<2;p++){uint32_t lo=m+p*sizeof(mod_config);if(a<lo+sizeof(mod_config)&&a+len>lo)undo_lanes|=16u<<p;}}
#endif
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    uint32_t pc=__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,song)+__builtin_offsetof(song_t,rsv);
    uint32_t ps=__builtin_offsetof(project_t,variant)+__builtin_offsetof(variant_settings_t,schema);
    uint32_t pa=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,phase_a);
    if((a<pc+2u && a+len>pc)||(a<ps+2u && a+len>ps))undo_lanes|=8u;
    if(a<pa+2u && a+len>pa)undo_lanes|=4u;
#endif
    for (k = a; k < a + len; k++) {
        if (k >= s0 && k < s1) {
            uint32_t x = k - s0, t = x / (NVOICES_MAX * NPARAMS_MAX), v = (x / NPARAMS_MAX) % NVOICES_MAX,
                     i = x % NPARAMS_MAX;
            if ((int)v < engine_nvoices((int)t) && (int)i < engine_nparams((int)t, (int)v)) {
#ifdef X0X_808_RESTORE_OWNER
                if(t==T_808)undo_lanes|=1u<<(8u+v);
                else
#endif
#ifdef X0X_MASTER_RESTORE_OWNER
                if(t==T_MST)undo_lanes|=1u<<20;
                else
#endif
                engine_set((int)t, (int)v, (int)i, proj.sound.v[t][v][i]);
            }
        } else if (k >= l0 && k < l1) {
            undo_lanes |= 1u;
        }
    }
    {uint32_t lo=__builtin_offsetof(project_t,kick);if(a<lo+sizeof proj.kick && a+len>lo)(void)engine_kick_restore();}
    for (k = 0; k < VARIANT_STRIPS; k++) {
        uint32_t lo = v0 + k * sizeof(sound_strip_config_t); int i;
        if (a < lo + sizeof(sound_strip_config_t) && a + len > lo)
            for (i = 0; i < VP_COUNT; i++) engine_strip_set((int)k, i, variant_field_get(&proj.variant.strip[k],i));
    }
    {
        uint32_t ar = __builtin_offsetof(project_t,variant) + __builtin_offsetof(variant_settings_t,arrangement);
        uint32_t sg = __builtin_offsetof(project_t,arr) + __builtin_offsetof(arrange_t,song);
        if ((proj.variant.arrangement.flags&POLY_FLAG) && a < __builtin_offsetof(project_t,arr) && a+len>__builtin_offsetof(project_t,sound))undo_lanes|=2u;
        if ((a < ar + sizeof(arrangement_settings_t) && a + len > ar) ||
            (a < sg + sizeof(song_t) && a + len > sg
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
              && !(a>=pc && a+len<=pc+2u)
#endif
            ))
            undo_lanes |= 2u; /* coalesce to one refresh after the full swap */
    }
}

static POLY_COLD int undo_arrangement_intent(int redo)
{
    uint32_t i, flag_offset;
    int k, pending = 0;
    uint8_t prospective;
    const uint8_t *entry, *end;
    uint32_t runs, run;
    if (arrangement_panel_locked() || (proj.variant.arrangement.flags&POLY_FLAG)) return 1;
    if (!undo_ready) return 0;
    flag_offset = __builtin_offsetof(project_t,variant) + __builtin_offsetof(variant_settings_t,arrangement)
        + __builtin_offsetof(arrangement_settings_t,flags) - UNDO_OFF;
    prospective = undo.region[flag_offset];
    /* Commit creates a pending undo entry (its previous flag is shadow's), but
     * discards old redo entries. Inspect before commit: a rejected operation
     * must retain the entire pool, shadow, cursor and open gesture. */
    for (i = 0; i < undo.len; i++) if (UD_REGION(&undo,i)!=UD_SHADOW(&undo,i)) { pending = 1; break; }
    if (pending) return !redo && ((undo.shadow[flag_offset]&(ARR_ENABLED|POLY_FLAG)) ||
        ((undo.shadow[flag_offset]^prospective)&ARR_NOTES_OUT)) ? 1 : 0;
    k = redo ? undo.cur : undo.cur - 1;
    if (k < 0 || k >= undo.n) return 0;
    if (undo.at[k] > undo.at[k+1] || undo.at[k+1] > undo.used || undo.at[k+1] - undo.at[k] < 8u) return 1;
    entry = undo.pool + undo.at[k]; end = undo.pool + undo.at[k+1];
    if(ud_get16(entry+6)&4097u)return 1; /* structural copy */
    runs = ud_get16(entry); entry += 8;
    for (run = 0; run < runs; run++) {
        uint32_t off, n, padded;
        if ((uint32_t)(end-entry) < 4u) return 1;
        off = ud_get16(entry); n = ud_get16(entry+2); padded = (n+1u) & ~1u; entry += 4;
        if (off > undo.len || n > undo.len-off || padded > (uint32_t)(end-entry)) return 1;
        if (flag_offset >= off && flag_offset-off < n) prospective = entry[flag_offset-off];
        entry += padded;
    }
    return (prospective&(ARR_ENABLED|POLY_FLAG)) || ((prospective^undo.region[flag_offset])&ARR_NOTES_OUT) ? 1 : 0;
}

/* Phase engine/patch history is stopped-only even when undo returns to a
 * legacy schema5 project. Inspect both pending edits and the selected entry. */
#ifdef X0X_ARP_PROTOTYPE
static POLY_COLD int undo_phase_sensitive(int redo){
 static const struct {uint16_t offset;uint8_t bytes,mask;} span[]={
 {__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,song)+__builtin_offsetof(song_t,rsv)-UNDO_OFF,2,2},
 {__builtin_offsetof(project_t,variant)+__builtin_offsetof(variant_settings_t,schema)-UNDO_OFF,2,2},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,phase_a)-UNDO_OFF,2,1},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,fold)-UNDO_OFF,2,1},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,fold)+2-UNDO_OFF,2,2},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,arp)-UNDO_OFF,6,1},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,arp)+6-UNDO_OFF,6,2}
#ifdef X0X_MODULATION_PROJECT
 ,{__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,modulation)-UNDO_OFF,72,1},
 {__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,modulation)+72-UNDO_OFF,72,2}
#endif
 };
 if(!undo_ready)return 0;unsigned mask=0,pending=0;for(uint32_t i=0;i<undo.len;i++)if(UD_REGION(&undo,i)!=UD_SHADOW(&undo,i)){pending=1;break;}
 if(pending){if(redo)return 0;for(unsigned i=0;i<sizeof span/sizeof span[0];i++)if(memcmp(undo.region+span[i].offset,undo.shadow+span[i].offset,span[i].bytes))mask|=span[i].mask;return (int)mask;}
 int k=redo?undo.cur:undo.cur-1;if(k<0||k>=undo.n)return 0;if(undo.at[k]>undo.at[k+1]||undo.at[k+1]>undo.used||undo.at[k+1]-undo.at[k]<8u)return 3;
 const uint8_t *entry=undo.pool+undo.at[k],*end=undo.pool+undo.at[k+1];unsigned runs=ud_get16(entry);entry+=8;
 for(unsigned i=0;i<runs;i++){if((uint32_t)(end-entry)<4u)return 3;uint32_t off=ud_get16(entry),n=ud_get16(entry+2),pad=(n+1u)&~1u;entry+=4;if(off>undo.len||n>undo.len-off||pad>(uint32_t)(end-entry))return 3;for(unsigned j=0;j<sizeof span/sizeof span[0];j++)if(off<span[j].offset+span[j].bytes&&off+n>span[j].offset)mask|=span[j].mask;entry+=pad;}return (int)mask;
}
#elif defined(X0X_DUAL_SYNTH_PROTOTYPE)
static POLY_COLD int undo_phase_sensitive(int redo){
 uint32_t cfg=__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,song)+__builtin_offsetof(song_t,rsv)-UNDO_OFF;
 uint32_t schema=__builtin_offsetof(project_t,variant)+__builtin_offsetof(variant_settings_t,schema)-UNDO_OFF;
 uint32_t acfg=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,phase_a)-UNDO_OFF;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
 uint32_t fcfg=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,fold)-UNDO_OFF;
#ifdef X0X_ARP_PROTOTYPE
 uint32_t arcfg=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,arp)-UNDO_OFF;
#endif
#endif
 if(!undo_ready)return 0;unsigned mask=0,pending=0;for(uint32_t i=0;i<undo.len;i++)if(UD_REGION(&undo,i)!=UD_SHADOW(&undo,i)){pending=1;break;}
 if(pending){if(redo)return 0;if(memcmp(undo.region+cfg,undo.shadow+cfg,2)||memcmp(undo.region+schema,undo.shadow+schema,2))mask|=2;if(memcmp(undo.region+acfg,undo.shadow+acfg,2))mask|=1;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
 if(memcmp(undo.region+fcfg,undo.shadow+fcfg,2))mask|=1;if(memcmp(undo.region+fcfg+2,undo.shadow+fcfg+2,2))mask|=2;
#ifdef X0X_ARP_PROTOTYPE
 if(memcmp(undo.region+arcfg,undo.shadow+arcfg,6))mask|=1;if(memcmp(undo.region+arcfg+6,undo.shadow+arcfg+6,6))mask|=2;
#endif
#endif
 return (int)mask;}
 int k=redo?undo.cur:undo.cur-1;if(k<0||k>=undo.n)return 0;
 if(undo.at[k]>undo.at[k+1]||undo.at[k+1]>undo.used||undo.at[k+1]-undo.at[k]<8u)return 3;
 const uint8_t *entry=undo.pool+undo.at[k],*end=undo.pool+undo.at[k+1];unsigned runs=ud_get16(entry);entry+=8;
 for(unsigned i=0;i<runs;i++){if((uint32_t)(end-entry)<4u)return 3;uint32_t off=ud_get16(entry),n=ud_get16(entry+2),pad=(n+1u)&~1u;entry+=4;if(off>undo.len||n>undo.len-off||pad>(uint32_t)(end-entry))return 3;if((off<cfg+2u&&off+n>cfg)||(off<schema+2u&&off+n>schema))mask|=2;if(off<acfg+2u&&off+n>acfg)mask|=1;
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
 if(off<fcfg+2u&&off+n>fcfg)mask|=1;if(off<fcfg+4u&&off+n>fcfg+2u)mask|=2;
#ifdef X0X_ARP_PROTOTYPE
 if(off<arcfg+6u&&off+n>arcfg)mask|=1;if(off<arcfg+12u&&off+n>arcfg+6u)mask|=2;
#endif
#endif
 entry+=pad;}return (int)mask;
}
#else
static int undo_phase_sensitive(int redo)
{
 uint32_t cfg=__builtin_offsetof(project_t,arr)+__builtin_offsetof(arrange_t,song)+__builtin_offsetof(song_t,rsv)-UNDO_OFF;
 uint32_t schema=__builtin_offsetof(project_t,variant)+__builtin_offsetof(variant_settings_t,schema)-UNDO_OFF;
 const uint8_t *entry,*end;uint32_t i,runs;int pending=0,k;
 if(!undo_ready)return 0;
 for(i=0;i<undo.len;i++)if(UD_REGION(&undo,i)!=UD_SHADOW(&undo,i)){pending=1;break;}
 if(pending){if(redo)return 0;return memcmp(undo.region+cfg,undo.shadow+cfg,2)||memcmp(undo.region+schema,undo.shadow+schema,2);}
 k=redo?undo.cur:undo.cur-1;if(k<0||k>=undo.n)return 0;
 if(undo.at[k]>undo.at[k+1]||undo.at[k+1]>undo.used||undo.at[k+1]-undo.at[k]<8u)return 1;
 entry=undo.pool+undo.at[k];end=undo.pool+undo.at[k+1];runs=ud_get16(entry);entry+=8;
 for(i=0;i<runs;i++){
  uint32_t off,n,padded;if((uint32_t)(end-entry)<4u)return 1;
  off=ud_get16(entry);n=ud_get16(entry+2);padded=(n+1u)&~1u;entry+=4;
  if(off>undo.len||n>undo.len-off||padded>(uint32_t)(end-entry))return 1;
  if((off<cfg+2u&&off+n>cfg)||(off<schema+2u&&off+n>schema))return 1;
  entry+=padded;
 }
 return 0;
}

#endif

#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
static int undo_constraint_sensitive(int redo){
 if(!undo_ready)return 0;uint32_t field=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,constraints)-UNDO_OFF;
 uint32_t length=sizeof(note_constraint_config);
#ifdef X0X_SCOPED_LOCKS_PROJECT
 length+=sizeof(sl_table);
#endif
 int pending=0;for(uint32_t i=0;i<undo.len;i++)if(UD_REGION(&undo,i)!=UD_SHADOW(&undo,i)){pending=1;break;}
 if(pending)return !redo&&memcmp(undo.region+field,undo.shadow+field,length);
 int k=redo?undo.cur:undo.cur-1;if(k<0||k>=undo.n)return 0;
 if(undo.at[k]>undo.at[k+1]||undo.at[k+1]>undo.used||undo.at[k+1]-undo.at[k]<8u)return 1;
 const uint8_t *entry=undo.pool+undo.at[k],*end=undo.pool+undo.at[k+1];unsigned runs=ud_get16(entry);entry+=8;
 for(unsigned i=0;i<runs;i++){
  if((uint32_t)(end-entry)<4u)return 1;uint32_t off=ud_get16(entry),n=ud_get16(entry+2),pad=(n+1u)&~1u;entry+=4;
  if(off>undo.len||n>undo.len-off||pad>(uint32_t)(end-entry))return 1;
  if(off<field+length&&off+n>field)return 1;entry+=pad;
 }return 0;
}
#endif
#include "freeze_history.inc"

int ui_undo_preflight(int redo)
{
    if (project_write_protected()) return VR_PROTECTED;
    if (engine_queue_space() < 768u) return VR_BUSY;
    int freeze_ready=freeze_history_preflight(redo,freeze_history_target(redo));
    if(freeze_ready!=VR_OK)return freeze_ready;

#ifdef X0X_TEMPO_PROFILES
    {int tempo_ready=tempo_history_preflight(redo);if(tempo_ready!=VR_OK)return tempo_ready;}
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(undo_constraint_sensitive(redo)&&(seq.playing||seq.req_stop||seq.req_start||seq.req_cont||seq.transport_stage||seq.transport_hold||seq.pad_channel_out!=255||seq_pad_pending(&seq)||engine_queue_read()!=engine_queue_written()))return VR_BUSY;
#endif
    if ((seq.playing || seq.req_stop || seq.req_start || seq.req_cont) && (undo_arrangement_intent(redo)||undo_phase_sensitive(redo))) return VR_BUSY;
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    {int mask=undo_phase_sensitive(redo);if(((mask&1)&&engine_synth_busy(0))||((mask&2)&&engine_synth_busy(1)))return VR_BUSY;}
#else
    if (undo_phase_sensitive(redo) && engine_phase_busy()) return VR_BUSY;
#endif
    return VR_OK;
}

/* what an undo step touched, in words: "PS-909 P3", "SOUND", "SONG", "MOTION" */
static POLY_COLD void undo_name(uint32_t lo, uint32_t hi, char *t)
{
    const uint32_t p0 = __builtin_offsetof(project_t, pat), a0 = __builtin_offsetof(project_t, arr),
                   l0 = a0 + __builtin_offsetof(arrange_t, lane);
    uint32_t a = lo + UNDO_OFF, b = hi + UNDO_OFF;
    if (b < p0) {
        put_s(t, "SOUND");
    } else if (a >= p0 && b < a0 && (a - p0) / sizeof(pattern_t) == (b - p0) / sizeof(pattern_t)) {
        uint32_t pi = (a - p0) / sizeof(pattern_t), x = (a - p0) % sizeof(pattern_t), y = (b - p0) % sizeof(pattern_t);
        int pa = (int)(x < __builtin_offsetof(pattern_t, bass) ? x / sizeof(dpart_t)
                       : x < __builtin_offsetof(pattern_t, brk) ? NKIT + (x - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t)
                       : PART_BRK);
        int pb = (int)(y < __builtin_offsetof(pattern_t, bass) ? y / sizeof(dpart_t)
                       : y < __builtin_offsetof(pattern_t, brk) ? NKIT + (y - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t)
                       : PART_BRK);
        char *q = put_s(t, pa == pb ? PART_N[pa] : "PATTERN");
        put_i(put_s(q, " P"), (int)pi + 1);
    } else if (a >= p0 && b < a0) {
        put_s(t, "PATTERNS");
    } else if (a >= a0 && b < l0) {
        put_s(t, "SONG");
    }
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifdef X0X_ARP_PROTOTYPE
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    #ifdef X0X_SCOPED_LOCKS_PROJECT
    else if(a>=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,locks)){put_s(t,"RANDOM LOCKS");}
#endif
    else if(a>=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,constraints)){put_s(t,"CONSTRAINTS");}
#endif
    else if(a>=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,modulation)){put_s(t,"MODULATION");}
#endif
    else if(a>=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,arp)){put_s(t,"ARP SOURCE");}
#endif
    else if(a>=__builtin_offsetof(project_t,synth)+__builtin_offsetof(synth_project,fold)){put_s(t,"OCTAVE FOLD");}
#endif
    else if(a>=__builtin_offsetof(project_t,synth)){put_s(t,PART_N[PART_303A]);}
#endif
    else if (a >= __builtin_offsetof(project_t, variant)) {
        put_s(t, "SOUND STRIPS");
    } else if (a >= l0) {
        put_s(t, "MOTION");
    } else {
        put_s(t, "CHANGES");
    }
}

static POLY_COLD int do_undo(int redo)
{
    uint32_t lo, hi;
    unsigned structural=0;
    char t[24];
    int held = 0, ready = ui_undo_preflight(redo);
#ifdef X0X_ARP_PROTOTYPE
    unsigned edit_mask=0;
#endif
    int freeze_entry=freeze_history_target(redo);
    if (ready == VR_OK && (freeze_entry>=0||undo_arrangement_intent(redo)||undo_phase_sensitive(redo)
#ifdef X0X_TEMPO_PROFILES
       ||tempo_history_target(redo,0)>0
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
       ||undo_constraint_sensitive(redo)
#endif
       )) {
        held = engine_transport_reserve();
        if (!held) ready = VR_BUSY;
    }
#ifdef X0X_ARP_PROTOTYPE
    if(ready==VR_OK){edit_mask=(unsigned)undo_phase_sensitive(redo);if(edit_mask&&!engine_synth_edit_begin(edit_mask,0)){edit_mask=0;ready=VR_BUSY;}}
#endif
    if (ready != VR_OK) {
#ifdef X0X_ARP_PROTOTYPE
        if(held)engine_transport_release();
#endif
        if (ready == VR_PROTECTED) say("PROJECT PROTECTED", 0);
        else if (engine_queue_space() < 768u) say("AUDIO BUSY", "TRY UNDO AGAIN");
        else if(freeze_entry>=0)say(ready==VR_BUSY?"STOP FOR FREEZE UNDO":ready==VR_FULL?"LONG PATTERN BANK FULL":"FREEZE HISTORY CHANGED",0);
#ifdef X0X_TEMPO_PROFILES
        else if(ready==VR_INVALID&&tempo_history_target(redo,0)<0)say("TEMPO HISTORY INVALID","HISTORY LEFT INTACT");
        else if(tempo_history_target(redo,0)>0)say("STOP FOR TEMPO UNDO",0);
#endif
        else say("STOP FOR ARRANGEMENT UNDO", 0);
        return ready;
    }
#ifdef X0X_MODULATION_PROJECT
    if(edit_mask&&!engine_modulation_ready(edit_mask)){engine_synth_edit_end(edit_mask);if(held)engine_transport_release();say("MODULATION EXHAUSTED",0);return VR_BUSY;}
#endif
    external_edit = 0;
    undo_commit(&undo);                              /* what was just done is a step too */
    {int k=redo?undo.cur:undo.cur-1;
     if(k>=0 && k<undo.n && undo.at[k+1]>=undo.at[k]+8u && undo.at[k+1]<=undo.used)
         structural=ud_get16(undo.pool+undo.at[k]+6);}
    undo_lanes = 0;
    if (!(redo ? undo_redo : undo_undo)(&undo, undo_changed, &lo, &hi)) {
        say(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO", 0);
#ifdef X0X_ARP_PROTOTYPE
        if(edit_mask)engine_synth_edit_end(edit_mask);
#endif
        if (held) engine_transport_release();
        return VR_OK;
    }
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(structural&FREEZE_HISTORY_FLAG)freeze_history_swap(redo);
    if(structural&LEH_FLAG)le_history_swap(redo);
#endif
#ifdef X0X_TEMPO_PROFILES
    if(structural&UD_TEMPO_FLAG)tempo_history_swap(redo);
#endif
#ifdef X0X_MASTER_RESTORE_OWNER
    /* Restore the complete saved owner after all runs. Macro mirrors and their
     * custom detail values need not be mathematically canonical with each other. */
    if(undo_lanes&(1u<<20)){
        engine_set(T_MST,0,MST_COMP1,proj.sound.v[T_MST][0][MST_COMP1]);
        engine_set(T_MST,0,MST_DJF,proj.sound.v[T_MST][0][MST_DJF]);
        for(int index=0;index<MST_COMP1;index++)engine_set(T_MST,0,index,proj.sound.v[T_MST][0][index]);
    }
#endif
#ifdef X0X_808_RESTORE_OWNER
    /* Journal callbacks can split pots and selector into separate runs. Only
     * restore a touched 808 owner after every byte has reached its final value. */
    for(unsigned voice=0;voice<=D8_KIT;voice++)if(undo_lanes&(1u<<(8u+voice))){
        int selector=drum808_sound_selector((int)voice);
        if(selector>=0)engine_set(T_808,(int)voice,selector,proj.sound.v[T_808][voice][selector]);
        for(int index=0;index<engine_nparams(T_808,(int)voice);index++)if(index!=selector)
            engine_set(T_808,(int)voice,index,proj.sound.v[T_808][voice][index]);
    }
#endif
    if(structural&1u)bridge_history_remap(structural,redo);
    if (undo_lanes & 1u)
        engine_motion_reset();
    if (undo_lanes & 2u)
        engine_arrangement_refresh(&proj.variant.arrangement);
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    if(!(undo_lanes&2u)){if(undo_lanes&4u)engine_synth_refresh(0);if(undo_lanes&8u)engine_synth_refresh(1);}
#endif
#ifdef X0X_MODULATION_PROJECT
    if(undo_lanes&48u)(void)engine_modulation_restore((undo_lanes>>4)&3u,0);
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(undo_lanes&64u)(void)engine_pad_constraints_restore();
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(undo_lanes&128u)scoped_locks_changed();
#endif
#endif
#ifdef X0X_VOICE_PROFILES
    engine_voice_profile_reset((undo_lanes>>21)&3u,(undo_lanes>>23)&3u);
#endif
    engine_brk_loops();
    UI_OUTLINE_INVALIDATE();
    if (ui.song_sel > song()->len)
        ui.song_sel = song()->len;
    build_pages();
    mark_dirty();
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(structural&FREEZE_HISTORY_FLAG)put_s(t,"FREEZE");else
    if(structural&LEH_FLAG)put_s(t,"EUCLIDEAN");else
#endif
#ifdef X0X_TEMPO_PROFILES
    if(structural&UD_TEMPO_FLAG)put_s(t,"TEMPO");else
#endif
    undo_name(lo, hi, t);
    say(redo ? "REDO " : "UNDO ", t);
#ifdef X0X_ARP_PROTOTYPE
    if(edit_mask)engine_synth_edit_end(edit_mask);
#endif
    if (held) engine_transport_release();
    return VR_OK;
}
int ui_external_undo(int redo) { return do_undo(redo); }

/* MIDI history is an explicit stopped action, never an implicit END for a
 * panel/recording gesture. Terminal refusal lets following Stop pass ingress. */
POLY_COLD int ui_cc_undo(int redo)
{
    int result;
    if (external_edit || ui.rec || ui.btn || ui.keys || perf_testing() ||
        seq.transport_stage || seq.transport_hold || !engine_transport_reserve()) return VR_BUSY;
    result = do_undo(redo);
    engine_transport_release();
    return result;
}

/* SAVE while playing waits for the stop: writing the flash stops the audio (the code and the samples
 * are read from it, and a 4 KB erase takes tens of ms) */
static uint8_t save_wait;
static uint8_t save_hold;
static POLY_COLD void save_project(void)
{
#ifdef X0X_NAMED_GROUPS
 if(name_edit.active){say("APPLY / CANCEL NAME",0);return;}
#endif
    int rc;
    if (save_hold || !engine_transport_reserve()) {
        save_wait = 1;
        say(save_hold ? "SAVES AFTER THE BACKUP" : "SAVES WHEN STOPPED", 0);
        return;
    }
    save_wait = 0;
    ui_external_edit(0);
    rc = project_save();
    engine_transport_release();
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(rc==-10){mutes_save_question();return;}
#endif
    if (rc)
        warn(rc == -11 ? "EUCL + LOCK BANK: NO ROOM" : rc == -8 ? "SAVE PROTECTED" : rc == -7 ? "MEMORY FULL: NOT SAVED" : "SAVE FAILED", 0);
    else
        say("SAVED", 0);
    if (!rc)
        ui_external_saved();
}

/* ============================================================ performance === */
/* PERF: what the FM-1 measures of itself, a window a second: the clock (the core's cycle counter
 * against the 24 MHz timer), the audio load and its peak, dropouts, stall cycles (when switched on),
 * and each stage's share of the CPU (the engine times them: engine.h ENG_PROF_N). PERF TEST plays
 * three patterns of its own (the factory loop, all five parts, a dense worst case) on the factory
 * sound, 1 s to settle and 3 s measured each, and keeps the table; then it puts back the project's
 * patterns, sound, tempo, mutes, chain and song mode. The project itself is never written. */
#ifdef X0X_SYNTH_DRUM_FIRMWARE
static const char *const PT_N[3] = {"FACTORY LOOP", "ALL FOUR", "WORST CASE"};
#else
static const char *const PT_N[3] = {"FACTORY LOOP", "ALL FIVE", "WORST CASE"};
#endif
static pattern_t perf_bench[3];
#ifdef X0X_PERF_SOUND_SCRATCH
/* The queue owns scalar copies before this main-only temporary expires. */
static POLY_COLD void perf_install_default_sound(void)
{
    sound_t sound;
    engine_sound_defaults(&sound);
    engine_apply_sound(&sound);
}
#else
static sound_t perf_snd;
#endif

static POLY_COLD void perf_window(int force)
{
    uint32_t now = plat_ms(), t = plat_ticks24(), c = plat_cycles(), f = eng_prof_frames, st[3];
    uint32_t dt = t - perf.ticks, dc = c - perf.cyc, df = f - perf.frames, sum = 0;
    float ups;
    int k;
    if (!force && now - perf.t_ms < 1000u)
        return;
    perf.t_ms = now;
    if (perf.have && df) {
        if (plat_cycles_cpu() && dt >= 240u)
            perf.mhz10 = (uint16_t)(dc / (dt / 240u));          /* cycles per (dt / 24) us, x 10 */
        ups = plat_cycles_cpu() ? (float)perf.mhz10 * (100000.0f / 44100.0f) : (float)plat_cycles_hz() / 44100.0f;
        for (k = 0; k < ENG_PROF_N; k++) {
            uint32_t d = eng_prof[k] - perf.prof[k];
            sum += d;
            perf.stage[k] = (uint16_t)((float)d * 1000.0f / ((float)df * ups) + 0.5f);
        }
        perf.cps = plat_cycles_cpu() ? (uint16_t)(sum / df) : 0;
        perf.load = (uint8_t)plat_cpu_pct();
        perf.peak = (uint8_t)plat_cpu_peak_pct();
        if (plat_stalls(st) == 0 && dc)
            for (k = 0; k < 3; k++)
                perf.stall[k] = (uint8_t)((float)(st[k] - perf.st[k]) * 100.0f / (float)dc + 0.5f);
    } else {
        plat_cpu_peak_pct();
    }
    perf.ticks = t;
    perf.cyc = c;
    perf.frames = f;
    for (k = 0; k < ENG_PROF_N; k++)
        perf.prof[k] = eng_prof[k];
    if (plat_stalls(st) == 0)
        for (k = 0; k < 3; k++)
            perf.st[k] = st[k];
    perf.have = 1;
}

/* the test's patterns: 0 the factory loop (909 kick, clap, open hats; 303 A; the break), 1 all five,
 * 2 everything dense */
static POLY_COLD void perf_build(void)
{
    /* the tracks in key order (pattern.h): 909 BD SD LT MT HT RS CP CH OH CR RD, 808 ... CB CY OH CH */
    enum { DR_BD, DR_SD, DR_LT, DR_MT, DR_HT, DR_RS, DR_CP, DR_CH, DR_OH, DR_CR, DR_RD };
    enum { D8_BD, D8_SD, D8_LT, D8_MT, D8_HT, D8_RS, D8_CP, D8_CB, D8_CY, D8_OH, D8_CH };
    int i;
    for (i = 0; i < 3; i++) {
        pattern_t *p = &perf_bench[i];
        dpart_t *a = &p->drum[0], *b = &p->drum[1];
        pattern_init(p, 0x3B0u + 977u * (uint32_t)i, 0x5A1u + 613u * (uint32_t)i);
        tb3po_generate(&p->bass[0]);
        if (i)
            tb3po_generate(&p->bass[1]);
        p->brk.steps = 0xFFFFu;
        a->hit[DR_BD][0] = 0x1111u;
        a->hit[DR_CP][0] = 0x1010u;
        a->hit[DR_OH][0] = 0x4444u;
        a->accent[0] = 0x0101u;
        if (i >= 1) {
            b->hit[D8_BD][0] = 0x1111u;
            b->hit[D8_CP][0] = 0x1010u;
            b->hit[D8_CH][0] = 0x1111u;
            b->hit[D8_OH][0] = 0x4444u;
            b->hit[D8_CB][0] = 0x0808u;
        }
        if (i == 2) {
            a->hit[DR_SD][0] = 0x1010u;
            a->hit[DR_CH][0] = 0xFFFFu;
            a->hit[DR_CR][0] = 0x0001u;
            a->hit[DR_RD][0] = 0x1111u;
            a->hit[DR_LT][0] = 0x4000u;
            a->accent[0] = 0x1111u;
            b->hit[D8_SD][0] = 0x1010u;
            b->hit[D8_CH][0] = 0xFFFFu;
            b->hit[D8_CY][0] = 0x0101u;
            b->hit[D8_LT][0] = 0x8080u;
        }
    }
}

static POLY_COLD void perf_restore(void)
{
    int p;
    seq.pat = perf.pat;
    for (p = 0; p < NPARTS; p++) {
        seq.ppat[p] = perf.ppat[p];
        seq.pcue[p] = 0xFF;
    }
    seq.mute = perf.mute;
    seq.song_on = perf.song_on;
    seq_chain(&seq, perf.ca, perf.cb);
    seq.bpm = perf.bpm;
    engine_apply_sound(&proj.sound);
    engine_motion_enable(1);
    engine_guard_enable(1);
    engine_brk_loops();
}

static POLY_COLD void perf_test_start(void)
{
    int p;
    if (perf.test >= 0 && perf.phase != 4)
        return;
    perf.cc_stop_epoch=UINT32_MAX;
    perf.pat = seq.pat;
    for (p = 0; p < NPARTS; p++)
        perf.ppat[p] = seq.ppat[p];
    perf.mute = seq.mute;
    perf.song_on = seq.song_on;
    perf.ca = seq.chain_a;
    perf.cb = seq.chain_b;
    perf.bpm = seq.bpm;
    perf_build();
    if (seq.playing)
        seq_stop(&seq);
    perf.test = 0;
    perf.phase = 0;
    for (p = 0; p < 3; p++)
        perf.res_load[p] = perf.res_cps[p] = perf.res_peak[p] = 0;
}

static void perf_test_abort(void)
{
    seq_stop(&seq);
    perf.phase = 3;
    perf.test = 0;
    say("PERF TEST STOPPED", 0);
}

/* the test, one step a frame (the main loop): the transport changes take a block to land */
static POLY_COLD void perf_test_tick(void)
{
    uint32_t now = plat_ms();
    int p;
    if (perf.test < 0 || perf.phase == 4)
        return;
    if(perf.cc_stop_epoch!=UINT32_MAX && perf.phase<3 &&
       (seq.req_stop || seq.stop_epoch!=perf.cc_stop_epoch)){perf_test_abort();return;}
    switch (perf.phase) {
    case 0:                                           /* stopped: swap in the test's patterns and sound */
        if (seq.playing || seq.req_stop)              /* (a pending stop would cancel the start below) */
            return;
        for (p = 0; p < NPARTS; p++) {
            seq.ppat[p] = 0;
            seq.pcue[p] = 0xFF;
        }
        seq.pat = perf_bench;
        seq.mute = 0;
        seq.song_on = 0;
        seq_chain(&seq, 0, 0);
        seq.bpm = 125.0f;
#ifdef X0X_PERF_SOUND_SCRATCH
        perf_install_default_sound();
#else
        engine_sound_defaults(&perf_snd);
        engine_apply_sound(&perf_snd);
#endif
        engine_motion_enable(0);
        engine_guard_enable(0);
        engine_brk_loops();
        seq_start(&seq);
        perf.phase = 1;
        perf.test_t0 = now;
        break;
    case 1:                                           /* settle on the scenario's pattern */
        if (!seq.playing && now - perf.test_t0 > 200u) {
            perf_test_abort();
            return;
        }
        if (now - perf.test_t0 >= 1000u && seq.ppat[PART_909] == perf.test) {
            perf_window(1);
            perf.phase = 2;
            perf.test_t0 = now;
        }
        break;
    case 2:                                           /* measure 3 s */
        if (!seq.playing) {
            perf_test_abort();
            return;
        }
        if (now - perf.test_t0 >= 3000u) {
            int k;
            uint32_t sum = 0;
            perf_window(1);
            for (k = 0; k < ENG_PROF_N; k++)
                sum += perf.stage[k];
            perf.res_load[perf.test] = (uint16_t)sum;
            perf.res_peak[perf.test] = perf.peak;
            perf.res_cps[perf.test] = perf.cps;
            if (++perf.test < 3) {
                seq_cue(&seq, perf.test);
                perf.phase = 1;
                perf.test_t0 = now;
            } else {
                seq_stop(&seq);
                perf.phase = 3;
            }
        }
        break;
    default:                                          /* put everything back once stopped */
        if (seq.playing || seq.req_stop)
            return;
        perf_restore();
        perf.cc_stop_epoch=UINT32_MAX;
        perf.phase = 4;
        if (perf.test == 3) {
            perf.test = PT_DONE;
            say("PERF TEST DONE", 0);
        } else {
            perf.test = PT_IDLE;
        }
        break;
    }
}

static void set_view(int v);


#include "freeze_dynamic.inc"

static POLY_COLD void run_action(int act, int arg)
{
    if(act==ACT_FREEZE_VOICE || act==ACT_FREEZE_ALL){freeze_dynamic(act==ACT_FREEZE_ALL);return;}
    if (act==ACT_INTRO_128) {
        if (ui.view!=V_SONG || ui.rec || external_edit || !engine_intro_128_load()) {
            say("STOP / EMPTY SONG ONLY",0);
            return;
        }
        ui.song_sel=0;
        mark_dirty();
        say("128-BAR INTRO LOADED",0);
        return;
    }
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(review_action(act))return;
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(act==ACT_RLOCK){if(mod_ui_owned()){say("EDITOR BUSY",0);return;}if(ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0){say("RELEASE KEYS / REC OFF",0);return;}ui_external_edit(0);set_view(V_RLOCK);return;}
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(act==ACT_CONSTRAINTS){if(mod_ui_owned()){say("EDITOR BUSY",0);return;}if(ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0){say("RELEASE KEYS / REC OFF",0);return;}ui_external_edit(0);set_view(V_CNST);return;}
#endif
#ifdef X0X_MODULATION_PROJECT
    if(act==ACT_MODULATION){if(mod_ui_owned()){say("EDITOR BUSY",0);return;}if(!is_303()||ui.keys||ui.rec||ui.held_step>=0||ui.hold_step>=0){say("RELEASE KEYS / REC OFF",0);return;}ui_external_edit(0);set_view(V_MOD);return;}
#endif
    char t[28], *q;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(act==ACT_AUTOMATIC){open_automatic();return;}
    if(act==ACT_AUTOMATIC_UNDO||act==ACT_AUTOMATIC_REDO){auto_break_readback rb;if(engine_auto_break_read(&rb)){say("SETTINGS CHANGED: RETRY",0);return;}automatic_notice(act==ACT_AUTOMATIC_UNDO?engine_auto_break_undo(rb.epoch,rb.clock):engine_auto_break_redo(rb.epoch,rb.clock));return;}
#endif
#ifdef X0X_NAMED_GROUPS
    if(act==ACT_MNAME){open_group_name();return;}
    if(act==ACT_MNAME_APPLY){apply_group_name();return;}
    if(act==ACT_MNAME_CANCEL){open_mutes();say("NAME CANCELLED",0);return;}
#endif
    if(act==ACT_MUTES){open_mutes();return;}
    if(act==ACT_MUTES_UNDO || act==ACT_MUTES_REDO){performance_readback rb;engine_performance_readback(&rb);mutes_notice(act==ACT_MUTES_UNDO?engine_performance_config_undo(rb.epoch,rb.clock):engine_performance_config_redo(rb.epoch,rb.clock));return;}
    if(act==ACT_MUTES_SAVE){if(project_performance_allow_save(mutes_save_epoch,(uint32_t)arg))say("SAVE CHANGED: NOT SAVED",0);else save_project();
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(automatic_active)open_automatic();else
#endif
    if(mutes_active)open_mutes();return;}
#endif
    if(act==ACT_SCOPED_PASTE){copy_native_action(1,arg);return;}
    if(act==ACT_FREEZE_COMMIT){capture_native_action(1,1,arg);return;}
    if(act==ACT_VARIATION_ARM || act==ACT_VARIATION_OFF){variation_native_action(1,act==ACT_VARIATION_OFF,arg);return;}
#ifdef X0X_EUCLIDEAN_PROJECT
    if(act==ACT_EUCLIDEAN){euclidean_native_action(1,arg);return;}
#endif
    if(act==ACT_GENERATE_DRUM){drum_generate_native_action(1,arg);return;}
    if(act==ACT_GENERATE_CONSTRAINED){generate_native_action(1,arg);return;}
    if(act>=ACT_BLOCK_DUP && act<=ACT_BLOCK_DEL){bridge_native_action(act);return;}
    if ((act == ACT_SONG_INS || act == ACT_SONG_DEL || act == ACT_SONG_CLR) && arrangement_panel_refuse()) return;
    int reset_held = 0,copy_held=0;
    if(act==ACT_COPY && (proj.variant.arrangement.flags&POLY_FLAG) && !(copy_held=engine_transport_reserve())){say("STOP FOR LANE PATTERN COPY",0);return;}
    if (act == ACT_RESET && (arrangement_panel_locked() || (proj.variant.arrangement.flags&POLY_FLAG)) && !(reset_held = engine_transport_reserve())) {
        say("STOP FOR ARRANGEMENT RESET", 0); return;
    }
    if((act==ACT_COPY || act==ACT_CLEAR_PART || act==ACT_CLEAR_PAT) &&
       (seq.playing || seq.req_start || seq.req_cont)){
        int has_long=act==ACT_COPY && long_pattern_extended(arg&255);
        for(int p=0;p<NKIT+NBASS;p++)has_long|=long_pattern_extended(seq.ppat[p]);
        if(has_long){
            if(copy_held)engine_transport_release();
            say("STOP TO EDIT LONG PATTERNS",0);return;
        }
    }
    if(act==ACT_PERF_TEST && (proj.variant.arrangement.flags&POLY_FLAG)){say("USE LEGACY PROJECT FOR TEST",0);return;}
    switch (act) {
    case ACT_UNDO: do_undo(0); break;
    case ACT_SAVE: save_project(); break;
    case ACT_KICK_STORE:case ACT_KICK_RECALL:{int rc=ui_kick_preset_action((unsigned)arg,act==ACT_KICK_RECALL);say(rc==VR_OK?(act==ACT_KICK_RECALL?"KICK RECALLED":"KICK STORED"):rc==VR_MISSING?"EMPTY/CHANGED SAMPLE":rc==VR_BUSY?"STOP AND RELEASE":"KICK PRESET REFUSED",0);break;}
    case ACT_CLEAR_PART:
        long_clear_part(seq.ppat[arg],arg);
        edit_clear_part(&proj,pat_of(arg),arg);
        clear_lanes(seq.ppat[arg], arg);
        mark_dirty();
        say("CLEARED ", PART_N[arg]);
        break;
    case ACT_CLEAR_PAT: {
        int i;
        for (i = 0; i < NPARTS; i++) {
            long_clear_part(seq.ppat[i],i);
            edit_clear_part(&proj,pat_of(i),i);
            clear_lanes(seq.ppat[i], i);
        }
        mark_dirty();
        say("PATTERN CLEARED", 0);
        break;
    }
    case ACT_COPY: {                                  /* arg: the pattern to paste onto (all five parts, */
        int dst = arg & 0xFF, i, rc = 0;              /* each as it plays now) */
        if(!long_home_paste(dst,seq.ppat)){
            say("LONG PATTERN SLOTS FULL",0);
            if(copy_held)engine_transport_release();
            break;
        }
        for (i = 0; i < NPARTS; i++)
            if (seq.ppat[i] != dst)
                rc |= copy_part(dst, seq.ppat[i], i);
        mark_dirty();
        q = put_i(put_s(t, "P"), seq.ppat[PART_909] + 1);
        put_i(put_s(q, " PASTED TO P"), dst + 1);
        if (rc)
            warn("MOTION FULL: NOT ALL PASTED", 0);
        else
            say(t, 0);
        if(copy_held)engine_transport_release();
        break;
    }
    case ACT_SONG_INS:
    case ACT_SONG_DEL: {
        song_t *sg = song();
        int k = ui.song_sel;
        if (k >= sg->len)
            break;
        /* Legacy grouped editor leaves dormant harmony degrees untouched. */
        edit_song_shift(sg,0,k,act==ACT_SONG_INS);
        mark_dirty();
        say(act == ACT_SONG_INS ? "BAR INSERTED" : "BAR DELETED", 0);
        break;
    }
    case ACT_SONG_CLR:
        song()->len = 0;
        ui.song_sel = 0;
        mark_dirty();
        say("SONG CLEARED", 0);
        break;
    case ACT_RESET:
#ifdef X0X_MODULATION_PROJECT
        if(!engine_modulation_ready(3)){say("MODULATION EXHAUSTED",0);if(reset_held)engine_transport_release();break;}
#endif
        external_edit = 0;
        project_discard_rejected();
        project_defaults();
        engine_apply_sound(&proj.sound);
        variant_apply();
        engine_brk_loops();
        palette_set(proj.set.palette);
        mark_dirty();
        UI_OUTLINE_INVALIDATE();
        say("FACTORY SOUND + PATTERNS", 0);
        if (reset_held) engine_transport_release();
        break;
    case ACT_PERF:
        set_view(V_PERF);
        break;
    case ACT_PERF_TEST:
        ui.overlay = O_NONE;                          /* the table is under the list */
        perf_test_start();
        say("PERF TEST: 15 SECONDS", 0);
        break;
    case ACT_ABOUT:
        q = put_s(t, "X0X " X0X_VERSION "  MEM ");
        q = put_s(put_i(q, project_mem_pct()), "%  CPU ");
        put_s(put_i(q, (int)plat_cpu_pct()), "%");
        say(t, 0);
        break;
    default: break;
    }
}

#include "cc_actions.inc"
#include "generated_transaction.inc"
#include "block_bridge.inc"
#include "pattern_copy.inc"
#ifdef X0X_WIDER_LOCK_UNDO
static int wider_guard_generated(project_t *,unsigned,unsigned,unsigned);
#ifdef X0X_HIERARCHY_GENERATION
static int wider_guard_generated_context(project_t *,unsigned,unsigned,unsigned,unsigned);
#endif
#endif
#include "constrained_generation.inc"
#ifdef X0X_SCOPED_NOTES_PROTOTYPE
#include "scoped_notes.inc"
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
#include "scoped_locks.inc"
#ifdef X0X_WIDER_LOCK_UNDO
#include "wider_step_locks.inc"
#ifdef X0X_HIERARCHY_UNDO
#include "hierarchy_undo.inc"
#ifdef X0X_EXTENDED_HIERARCHY
#include "extended_hierarchy_undo.inc"
#ifdef X0X_SPECIALISED_HIERARCHY
#include "specialised_hierarchy_undo.inc"
#endif
#endif
#endif
#endif
#endif
#include "scoped_context.inc"
#ifdef X0X_SCOPED_LOCKS_PROJECT
#include "legacy_generation_ui.inc"
#endif
#endif
#include "drum_generation.inc"
#ifdef X0X_EUCLIDEAN_PROJECT
#include "euclidean_project.inc"
#include "euclidean_group.inc"
#include "euclidean_session.inc"
#include "euclidean_group_session.inc"
#include "euclidean_group_wire.inc"
#ifdef X0X_EUCLIDEAN_LIVE
#include "undo_delta.h"
#include "gate_delta.inc"
#include "live_boundary.h"
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
#if !defined(X0X_EUCLIDEAN_LIVE_READBACK) || !defined(X0X_MAIN_EUCLIDEAN_SCOPE)
#error Live remote requires qualified readback and main scope
#endif
static void eul_remote_before_replace(void);
static int eul_remote_commit(const up_delta *,unsigned);
#endif
#include "euclidean_live.inc"
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
#include "euclidean_live_remote.inc"
#endif
#ifdef X0X_EUCLIDEAN_LIVE_UI
#include "euclidean_live_ui.inc"
#endif
#endif
#endif
#include "repeating_variation.inc"
#include "freeze_commit.inc"
#ifdef X0X_HIERARCHY_PROGRESSION
#include "progression_native.inc"
#ifdef X0X_SOUND_RANDOMISATION
#include "sound_randomisation.inc"
#ifdef X0X_GENERATOR_SETTINGS
#include "generator_settings.inc"
#ifdef X0X_ENGINE_PROFILES
#include "engine_profiles.inc"
#endif
#ifdef X0X_STRIP_PROFILES
#include "strip_profiles.inc"
#endif
#ifdef X0X_VOICE_PROFILES
#include "voice_profiles.inc"
#endif
#ifdef X0X_HYBRID_MOD_PROFILES
#include "hybrid_mod_profiles.inc"
#endif
#ifdef X0X_NOTE_DOMAIN_PROFILES
#include "note_domain_profiles.inc"
#endif
#ifdef X0X_TIMING_PROFILES
#include "timing_profiles.inc"
#endif
#ifdef X0X_TEMPO_PROFILES
#include "tempo_profiles.inc"
#endif
#ifdef X0X_COMPOSITION_HISTORY
#include "composition_history.inc"
#ifdef X0X_COMPOSITION_SETTINGS
#include "composition_settings.inc"
#ifdef X0X_COMPOSITION_CONTENT
#include "composition_content.inc"
#ifdef X0X_COMPOSITION_SCOPE
#include "composition_scope.inc"
#ifdef X0X_COMPOSITION_CAPTURE
#ifdef X0X_COMPOSITION_RESULT
#include "composition_result.inc"
#endif
#include "composition_capture.inc"
#ifdef X0X_COMPOSITION_APPLY
#include "composition_apply.inc"
#endif
#ifdef X0X_COMPOSITION_RESULT
#include "composition_result_native.inc"
#include "composition_diagnostic_native.inc"
#include "composition_capture_error.inc"
#include "composition_review_labels.inc"
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif
#endif

/* ===================================================================== input === */
/* knob acceleration by speed: a slow turn is one step a detent (fine detail), a quick one up to 8,
 * so a fast half turn sweeps 0-127. Several detents in one read are a fast turn too. Small ranges
 * stay gentler; switches and lists never get here (turn_ref steps them one at a time). */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static POLY_COLD int32_t accel(int role, int32_t s, int range)
{
#ifdef X0X_HOME_FILTER_FINE
    if(role==EN_K1+2&&fine_active()){
        int d=fine_steps[fine_index()],n=fine_clicks+s,v=n/d;fine_clicks=(int8_t)(n-v*d);
        ui.btn_used|=1u<<B_SEL;return v;
    }
#endif
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;                                     /* a few clicks, however quick: one each */
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    if (range > 150 && m > 1u)
        m *= 2u;                                      /* tempo and the other wide ones, when quick */
    return s * (int32_t)m;
}

static void set_view(int v)
{
#ifdef X0X_INPUT_EVENT_DELIVERY
    ui_input_retire();
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    mutes_active=0;
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    automatic_active=0;
#endif
#endif
    if (v != ui.view)
        ui.prev_view = ui.view;
    ui.view = (uint8_t)v;
    ui.held_step = -1;
    ui.brk_held = -1;
    ui.hold_step = -1;
    ui.overlay = O_NONE;
    build_pages();
}

/* a sound knob turned: record its lane (REC, playing), or let the knob win over the lane for a pass */
static POLY_COLD void motion_touch(pref_t r)
{
    int part, k;
    if (P_KIND(r) != R_ENG || !seq.playing)
        return;
    part = engine_motion_part(P_A(r), P_B(r));
    k = motion_find(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r));
    if (ui.rec) {
        if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r))) < 0) {
            warn("MOTION FULL", 0);
            return;
        }
        engine_motion_rec(k);
    } else if (k >= 0) {
        engine_motion_hold(k);
    }
}

/* SAVE held + a sound knob: forget its motion in this pattern */
static POLY_COLD void motion_forget(pref_t r)
{
    int part, k;
    if (P_KIND(r) != R_ENG)
        return;
    part = engine_motion_part(P_A(r), P_B(r));
    k = motion_find(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r));
    if (k < 0) {
        warn("NO MOTION ON ", pref_name(r));
        return;
    }
    motion_clear(proj.arr.lane, k);
    engine_set(P_A(r), P_B(r), P_C(r), proj.sound.v[P_A(r)][P_B(r)][P_C(r)]);
    mark_dirty();
    say("MOTION CLEARED: ", pref_name(r));
}

/* what a knob's lane plays now in this pattern, -1 none (the knob strip draws it) */
static int motion_now(pref_t r)
{
    int part;
    if (P_KIND(r) != R_ENG)
        return -1;
    part = engine_motion_part(P_A(r), P_B(r));
    return engine_motion_value(motion_find(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r)));
}
static int has_motion(pref_t r)
{
    int part;
    if (P_KIND(r) != R_ENG)
        return 0;
    part = engine_motion_part(P_A(r), P_B(r));
    return motion_find(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r)) >= 0;
}

/* p-locks: on EDIT, a step held (one already there: a tap still toggles it) and a sound knob turned
 * give that step its own value, one step of the knob's lane (motion.h: the other steps keep the knob's) */
static int lock_step(void)
{
    if (ui.view != V_PART || ui.overlay != O_NONE)
        return -1;
    if (is_303())
        return ui.rec || ui.held_step>=NSTEPS ? -1 : ui.held_step;
    return is_drum() ? ui.hold_step : ui.brk_held;
}
static int lockable(pref_t r) { return P_KIND(r) == R_ENG && engine_motion_part(P_A(r), P_B(r)) == ui.part; }
static int lock_of(pref_t r, int s)                  /* step s's own value of r, -1 none */
{
    int k;
    if (s < 0 || !lockable(r))
        return -1;
    k = motion_find(proj.arr.lane, seq.ppat[ui.part], ui.part, P_A(r), P_B(r), P_C(r));
    return k >= 0 && proj.arr.lane[k].val[s] != MOT_NONE ? proj.arr.lane[k].val[s] : -1;
}
static POLY_COLD void lock_turn(pref_t r, int e, int role)
{
    int s = lock_step(), part = ui.part, k, cur, nv;
    const x0x_param_t *d = pref_desc(r);
    lane_t *l;
    if (!d)
        return;
    if (!lockable(r)) {
        warn("NO P-LOCK: ", caps_of(pref_name(r)));
        return;
    }
    if (is_303())
        ui.step_edited = 1;                           /* its release keeps the step */
    else
        ui.hold_used = 1;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r));
    if (ui.btn & (1u << B_SAVE)) {                    /* SAVE + the knob: the step's lock goes */
        int j, any = 0;
        ui.btn_used |= 1u << B_SAVE;
        if (k < 0 || proj.arr.lane[k].val[s] == MOT_NONE)
            return;
        l = &proj.arr.lane[k];
        l->val[s] = MOT_NONE;
        for (j = 0; j < NSTEPS; j++)
            any |= l->val[j] != MOT_NONE;
        if (!any)
            motion_clear(proj.arr.lane, k);
        if (!seq.playing)
            engine_set(P_A(r), P_B(r), P_C(r), proj.sound.v[P_A(r)][P_B(r)][P_C(r)]);
        mark_dirty();
        say("P-LOCK CLEARED: ", caps_of(pref_name(r)));
        return;
    }
    if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, P_A(r), P_B(r), P_C(r))) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    l = &proj.arr.lane[k];
    cur = l->val[s] != MOT_NONE ? l->val[s] : proj.sound.v[P_A(r)][P_B(r)][P_C(r)];
    e = xp_has_names(d) || xp_max(d) < 24 ? (e > 0 ? 1 : -1) : accel(role, e, xp_max(d));
    nv = cur + e;
    nv = nv < 0 ? 0 : nv > xp_max(d) ? xp_max(d) : nv;
    l->val[s] = (uint8_t)nv;
    if (!seq.playing)                                 /* stopped: heard at once, until the step is let go */
        engine_set(P_A(r), P_B(r), P_C(r), nv);
    mark_dirty();
    ui.touched = (int8_t)(role - EN_K1);
    ui.touch_until = plat_ms() + 900u;
}
static void lock_release(void)                        /* the held step let go: stopped, the knobs' own back */
{
    int i;
    if (seq.playing)
        return;
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[cur_page()][i];
        if (lockable(r))
            engine_set(P_A(r), P_B(r), P_C(r), proj.sound.v[P_A(r)][P_B(r)][P_C(r)]);
    }
}
/* probability: SEQ or EDIT, a step held, SELECT sets its chance (5..100 %, a T_PROB lane: motion.h's
 * MOT_NONE = always). Drums: the selected track's step; the 303s and the break: the step */
static int held_any_step(void)
{
    if (!steps_view() || ui.overlay != O_NONE)
        return -1;
    if (is_303())
        return ui.rec || ui.held_step>=NSTEPS ? -1 : ui.held_step;
    return is_drum() ? ui.hold_step : ui.brk_held;
}
static POLY_COLD void prob_turn(int e)
{
    int s = held_any_step(), part = ui.part, v = part << 4 | (is_drum() ? ui.sel[part] : 0), k, nv, j, any = 0;
    char t[24], *q;
    lane_t *l;
    if (is_303())
        ui.step_edited = 1;
    else
        ui.hold_used = 1;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, T_PROB, v, 0);
    nv = k >= 0 && proj.arr.lane[k].val[s] != MOT_NONE ? proj.arr.lane[k].val[s] : 100;
    {   /* one line, turned down from 100 %: 95 .. 5 %, then 1:2 2:2 1:3 .. 8:8 */
        int pos = nv > 100 ? 20 + nv - PROB_COND : (100 - nv) / 5;
        pos += e > 0 ? -1 : 1;
        pos = pos < 0 ? 0 : pos > 19 + PROB_NCOND ? 19 + PROB_NCOND : pos;
        nv = pos < 20 ? 100 - 5 * pos : PROB_COND + pos - 20;
    }
    if (nv != 100 && k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, T_PROB, v, 0)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    if (k >= 0) {
        l = &proj.arr.lane[k];
        l->val[s] = (uint8_t)(nv != 100 ? nv : MOT_NONE);
        for (j = 0; j < NSTEPS; j++)
            any |= l->val[j] != MOT_NONE;
        if (!any)
            motion_clear(proj.arr.lane, k);
    }
    mark_dirty();
    q = put_s(put_i(put_s(t, "STEP "), s + 1), ": ");
    if (nv > 100) {
        int a, b;
        prob_cond(nv - PROB_COND, &a, &b);
        put_i(put_s(put_i(q, a), ":"), b);
    } else
        put_s(put_i(q, nv), "%");
    say(t, 0);
}

/* the 16 steps on the keys that have values of their own (p-locks, recorded motion) for part's lanes
 * of target t (-1: any), voice v (-1: any) */
static POLY_COLD uint32_t lock_marks(int t, int v, int base)
{
    uint32_t m = 0;
    int k, c;
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &proj.arr.lane[k];
        if (!l->used || l->part != ui.part || l->pat != seq.ppat[ui.part] || (t >= 0 && l->t != t) ||
            (v >= 0 && l->v != v))
            continue;
        for (c = 0; c < 16; c++)
            if (base + c < NSTEPS && l->val[base + c] != MOT_NONE)
                m |= 1u << c;
    }
    return m;
}

/* Keep raw saved IDs/display labels. Only a physical turn uses the filtered order. */
static int sync_turn(pref_t r,int direction)
{
 int kind=P_KIND(r),lane=-1;
 if(!poly_sync_enabled((const uint8_t *)&proj.sound))return -1;
 if(kind==R_RATEEXACT)lane=P_A(r);
 else if(kind==R_DRATE)lane=P_A(r)*11+ui.sel[P_A(r)];
 else if(kind==R_BRATE)lane=22+P_A(r);
 if(lane>=0)return (int)rf_turn(poly_sync_family(proj.pat,(const uint8_t *)&proj.sound,lane),(unsigned)pref_get(r),direction);
 /* The existing shared delay line has four supported straight divisions. Do not
  * promise multi-bar delays that its fixed audio buffer cannot represent. */
 if(kind==R_ENG && P_A(r)==T_FX && P_B(r)==0 && P_C(r)==FX_DL_TIME && poly_sync_mode(proj.pat,(const uint8_t *)&proj.sound)){
  static const int ids[4]={2,5,8,11};int current=pref_get(r),i;
  if(direction>0){for(i=0;i<4;i++)if(ids[i]>current)return ids[i];}
  else for(i=3;i>=0;i--)if(ids[i]<current)return ids[i];
  return current;
 }
 return -1;
}
static POLY_COLD void turn_ref(pref_t r, int e, int knob)
{
    const x0x_param_t *d = pref_desc(r);
    if (!d || P_KIND(r) == R_ACT)
        return;
    if (xp_has_names(d) || xp_max(d) < 24)
        e = e > 0 ? 1 : -1;                          /* a switch: one detent, one position */
    else
        e = accel(knob, e, xp_max(d));
#ifdef X0X_HOME_FILTER_FINE
    if(!e)return;
#endif
    {int filtered=sync_turn(r,e);pref_set(r,filtered<0?pref_get(r)+e:filtered);}
    motion_touch(r);
}

static int rec_step(int track) { return eng_step[track]; }

static POLY_COLD void drum_key(int v, int down)
{
    int k = ui.part;
    if (!down)
        return;
    ui.sel[k] = (uint8_t)v;
    build_pages();
    /* KEY SOUND STOPPED (the default): while the pattern plays a black key only selects its track,
     * so choosing one to edit does not add a hit to the groove; stopped, it plays it, and with REC
     * on it always does (that is how drums are recorded) */
    if (proj.set.keysound || !seq.playing || ui.rec)
        engine_drum(k, v, (ui.btn & (1u << B_ENV)) ? 1.0f : 0.75f);
    if (ui.btn & (1u << B_ENV))
        ui.btn_used |= 1u << B_ENV;
    if (ui.rec && seq.playing) {
        int s = seq.lane_enabled?seq_lane_position(&seq,k*11+v):rec_step(TRK_DRUM+k);
        if(s<0 || s>=NSTEPS)return;
        sm_set(cur_pat()->drum[k].hit[v], s);
        if (ui.btn & (1u << B_ENV))
            sm_set(cur_pat()->drum[k].accent, s);
        mark_dirty();
    }
}

#ifdef X0X_INPUT_SCAN_TIMING
static uint32_t key_scan_ms,key_scan_generation;
static uint8_t key_scan_active;
#define STEP_EVENT_MS() (key_scan_active?key_scan_ms:plat_ms())
#ifdef X0X_INPUT_EVENT_DELIVERY
static uint8_t key_scan_replay;
int ui_input_context(uint32_t *restrict owner){
 unsigned part=ui.part,pattern=part<NPARTS?seq.ppat[part]:255u;
 owner[0]=ui_input_epoch;owner[1]=seq.input_pattern_epoch;
 owner[2]=(uint32_t)ui.view|((uint32_t)part<<8)|((uint32_t)ui.spage<<16)|((uint32_t)ui.sel[part<2?part:0]<<24);
 owner[3]=pattern|((uint32_t)ui.overlay<<8)|((uint32_t)ui.rec<<16)|((uint32_t)(ui.freeplay[0]|ui.freeplay[1])<<17)|((uint32_t)ui.help<<18)|((uint32_t)ui.live_overlay<<19);
 return ui.view==V_SEQ&&part<4&&!ui.overlay&&!ui.rec&&!ui.help&&!ui.live_overlay&&(part<2||!ui.freeplay[part-2])&&ui_input_epoch!=UINT32_MAX&&seq.input_pattern_epoch!=UINT32_MAX;
}

static int input_owner_current(const uint32_t owner[4]){uint32_t now[4];ui_input_context(now);return input_event_owner_same(owner,now);}
#define STEP_EVENT_SET(field) do{ui.field=key_scan_active?key_scan_generation:0;ui_input_context(ui.field##_owner);}while(0)
#define STEP_EVENT_SAME(field) (!key_scan_active || (ui.field==key_scan_generation&&input_owner_current(ui.field##_owner)))
#else
#define STEP_EVENT_SET(field) (ui.field=key_scan_active?key_scan_generation:0)
#define STEP_EVENT_SAME(field) (!key_scan_active || ui.field==key_scan_generation)
#endif
#else
#define STEP_EVENT_MS() plat_ms()
#define STEP_EVENT_SET(field) ((void)0)
#define STEP_EVENT_SAME(field) 1
#endif
#define STEP_TAP_MS 300u
/* a white key: a step. An empty one is on at once; one already on comes off on a tap (a quick
 * release), and stays when held (EDIT: its p-locks) */
static POLY_COLD void drum_step(int white, int down)
{
    int k = ui.part, s = ui.spage * 16 + white;
    dpart_t *d = &cur_pat()->drum[k];
    uint32_t *bits = d->hit[ui.sel[k]];
    if(s>=NSTEPS){
        if(!down)return;
        if(s>=ui_drum_length(cur_pat(),k,ui.sel[k])){say("SET A LONGER LENGTH FIRST",0);return;}
        if(seq.playing || seq.req_start || seq.req_cont){say("STOP TO EDIT STEPS 65-128",0);return;}
        unsigned voice=(ui.btn&(1u<<B_ENV))?NDRUM:ui.sel[k];
        if(!long_drum_toggle(seq.ppat[k],k,voice,s)){say("LONG STEP BANK FULL",0);return;}
        if(voice==NDRUM)ui.btn_used|=1u<<B_ENV;
        mark_dirty();sp_step(s,voice==NDRUM);return;
    }
    if (!down) {
        if (ui.hold_step == s) {
            if (!ui.hold_created && !ui.hold_used && STEP_EVENT_SAME(hold_generation) && STEP_EVENT_MS() - ui.hold_t0 < STEP_TAP_MS) {
                sm_flip(bits, s);
                mark_dirty();
                sp_step(s, 0);
            }
            if (ui.hold_used)
                lock_release();
            ui.hold_step = -1;
        }
        return;
    }
    if (ui.btn & (1u << B_ENV)) {
        sm_flip(d->accent, s);
        ui.btn_used |= 1u << B_ENV;
        mark_dirty();
        sp_step(s, 1);
        return;
    }
    ui.hold_step = (int8_t)s;
    ui.hold_used = 0;
    ui.hold_t0 = STEP_EVENT_MS();STEP_EVENT_SET(hold_generation);
    ui.hold_created = !sm_get(bits, s);
    if (ui.hold_created) {
        sm_flip(bits, s);
        mark_dirty();
        sp_step(s, 0);
    }
}

static int kbd_note(int k) { return 41 + k + 12 * ui.oct; }

static POLY_COLD void bass_write(int b, int note, int gate)
{
    bpart_t *bp = &cur_pat()->bass[b];
    int len=ui_bass_length(b),w=ui.wpos[b]%(len?len:16);
    if(!len)len=16;
    bstep_t value=ui_bass_at(bp,w);
    uint8_t f = (uint8_t)gate;
    if (gate == G_NOTE) {
        if (ui.btn & (1u << B_ENV)) {
            f |= BS_ACCENT;
            ui.btn_used |= 1u << B_ENV;
        }
        if (ui.btn & (1u << B_LFO)) {
            f |= BS_SLIDE;
            ui.btn_used |= 1u << B_LFO;
        }
        value.note=(uint8_t)note;
    }
    value.flags=f;
    if(!ui_bass_store(bp,w,value)){say("LONG STEP BANK FULL",0);return;}
    ui.wpos[b] = (uint8_t)((w + 1) % len);
    mark_dirty();
}

static POLY_COLD void bass_kbd(int key, int down)
{
    int b = bidx(), n = kbd_note(key);
    if (down) {
        engine_bass_on(b, n, (ui.btn & (1u << B_ENV)) != 0, kbd_held_note[b] != 0);
        kbd_held_note[b] = (uint8_t)n;
        if (ui.rec && !seq.playing) {
            bass_write(b, n, G_NOTE);
        } else if (ui.rec && seq.playing) {
            bpart_t *bp = &cur_pat()->bass[b];
            int s = rec_step(TRK_BASS0 + b);
            if((unsigned)s<NSTEPS){
                bp->step[s].note = (uint8_t)n;
                bp->step[s].flags = (uint8_t)(G_NOTE | ((ui.btn & (1u << B_ENV)) ? BS_ACCENT : 0));
                mark_dirty();
            }
        }
    } else if (kbd_held_note[b] == n) {
        engine_bass_off(b);
        kbd_held_note[b] = 0;
    }
}

/* an edit sounds as the drum keys do (KEY SOUND): while stopped or recording, or always */
static int key_sounds(void) {
#ifdef X0X_INPUT_EVENT_DELIVERY
 if(key_scan_replay)return 0;
#endif
 return proj.set.keysound || !seq.playing || ui.rec; }
static POLY_COLD void bass_step_key(int white, int down)
{
    int b = bidx(), s = ui.spage * 16 + white;
    bpart_t *bp = &cur_pat()->bass[b];
    if(s>=NSTEPS && down && s>=ui_bass_length(b)){say("SET A LONGER LENGTH FIRST",0);return;}
    if(s>=NSTEPS && (seq.playing || seq.req_start || seq.req_cont)){if(down)say("STOP TO EDIT STEPS 65-128",0);else if(ui.held_step==s){ui.held_step=-1;if(ui.step_preview)engine_bass_off(b);}return;}
    bstep_t value=ui_bass_at(bp,s);
    if (down) {                                       /* an empty step is on at once: hold it to edit it */
        ui.held_step = (int8_t)s;
        ui.step_edited = 0;
        ui.step_t0 = STEP_EVENT_MS();STEP_EVENT_SET(step_generation);
        ui.step_created = bstep_gate(&value)==G_REST;
        if (ui.step_created) {
            value.flags=G_NOTE;
            if(!ui_bass_store(bp,s,value)){ui.held_step=-1;say("LONG STEP BANK FULL",0);return;}
            mark_dirty();
            sp_step(s, 0);
        }
        ui.step_preview = key_sounds();               /* as the drum keys */
        if (ui.step_preview)
            engine_bass_on(b,value.note+bp->transpose-24,(value.flags&BS_ACCENT)!=0,0);
    } else if (ui.held_step == s) {
        if (!ui.step_created && !ui.step_edited && STEP_EVENT_SAME(step_generation) && STEP_EVENT_MS() - ui.step_t0 < STEP_TAP_MS) {   /* a tap takes it off */
            value.flags=G_REST;
            if(ui_bass_store(bp,s,value))mark_dirty();
            sp_step(s, 0);
        }
        if (ui.step_preview)
            engine_bass_off(b);
        if (ui.step_edited && lock_step() >= 0)
            lock_release();
        ui.step_preview = 0;
        ui.held_step = -1;
    }
}

static int all_on(int w)                               /* every part plays pattern w */
{
    int p;
    for (p = 0; p < NPARTS; p++)
        if (seq.ppat[p] != w)
            return 0;
    return 1;
}

static const uint32_t MUTE_MASK[NPARTS] = {(1u << NDRUM) - 1u, ((1u << NDRUM) - 1u) << NDRUM, 1u << MUTE_BASS0,
                                           1u << (MUTE_BASS0 + 1), 1u << MUTE_BRK};
static int part_muted(int p) { return (seq.mute & MUTE_MASK[p]) == MUTE_MASK[p]; }

static int perf_testing(void) { return perf.test >= 0 && perf.phase != 4; }

/* the held 303 step's note, moved by `by` semitones (KNOB 1: one; OCT: twelve); a rest or a tie
 * becomes a note of its own */
static POLY_COLD void held_note_by(int by)
{
    bpart_t *bp = &cur_pat()->bass[bidx()];
    bstep_t value=ui_bass_at(bp,ui.held_step),*st=&value;
    int n = held_note_of(bp, ui.held_step) + by;
    st->note = (uint8_t)(n < 12 ? 12 : n > 108 ? 108 : n);
    if (bstep_gate(st) != G_NOTE)
        st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | G_NOTE);
    if(!ui_bass_store(bp,ui.held_step,value))return;
    ui.step_edited = 1;
    mark_dirty();
    if (key_sounds()) {                                /* as the drum keys: playing, the line is heard */
        engine_bass_on(bidx(), st->note + bp->transpose - 24, 0, 1);
        ui.step_preview = 1;
    }
}

static void mute_part(int p)                         /* a whole part on / off (HOME, MIX's PARTS) */
{
    seq.mute = part_muted(p) ? seq.mute & ~MUTE_MASK[p] : seq.mute | MUTE_MASK[p];
    if (!arrangement_panel_locked() && seq.song_rec && seq.playing && seq.song_pos < song()->len) {   /* legacy song recording */
        song_bar_t *b = &song()->bar[seq.song_pos];
        b->mute = (uint8_t)(part_muted(p) ? b->mute | 1u << p : b->mute & ~(1u << p));
    }
    say(part_muted(p) ? "MUTED " : "UNMUTED ", PART_N[p]);
}
static int track_muted(int km, int v) { return (int)(seq.vmute >> (km * NDRUM + v) & 1u); }
static void mute_track(int km, int v)                /* one drum track on / off */
{
    seq.vmute ^= 1u << (km * NDRUM + v);
    say(track_muted(km, v) ? "MUTED " : "UNMUTED ", engine_voice_name(km ? T_808 : T_909, v));
}

static POLY_COLD void key_event(int k, int down)
{
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(ui.view==V_REVIEW)return;
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(ui.view==V_CNST
#ifdef X0X_SCOPED_LOCKS_PROJECT
       ||ui.view==V_RLOCK
#endif
    )return;
#endif
#ifdef X0X_MODULATION_PROJECT
    if(ui.view==V_MOD)return;
#endif
    int w = KEY_WHITE[k], bl = KEY_BLACK[k], wp = w >= 0 ? ui.pbank * 16 + w : -1;   /* wp: a white key's pattern */
    if (ui.overlay == O_ASK || ui.view == V_PERF || perf_testing())
        return;
    if (down && w >= 0 && (ui.btn & (1u << B_SAVE))) {     /* SAVE held + white key: paste the pattern here */
        ui.btn_used |= 1u << B_SAVE;
        if (all_on(wp))
            return;
        if (pattern_used(&proj.pat[wp])) {
            char t[24];
            put_s(put_i(put_s(t, "PASTE OVER P"), wp + 1), "?");
            ask(ACT_COPY, wp, t, "IT HAS NOTES");
        } else
            run_action(ACT_COPY, wp);
        return;
    }
    if (ui.view == V_SONG && !(ui.btn & (1u << B_HOME))) {   /* SONG: white = the bar's pattern, black = its mutes */
        int k = ui.song_sel;
        if (!down || k >= NSONG || (w < 0 && bl >= UI_PARTS))
            return;
        if(arrangement_panel_locked()){
            if(w<0){if(bridge_native_block(R_BMUTE,0,bl)<0)say("BLOCK EDIT REFUSED",0);}
            else say("USE BLOCK PATTERN KNOBS",0);
            return;
        }
        song_fill(k);
        if (w >= 0) {
            int p;
            for (p = 0; p < UI_PARTS; p++)
                song()->bar[k].pat[p] = (uint8_t)wp;
            if (k + 1 < NSONG)
                ui.song_sel = (uint8_t)(k + 1);
        } else {
            song()->bar[k].mute ^= (uint8_t)(1u << bl);
        }
        mark_dirty();
        return;
    }
    if (w >= 0 && (ui.view == V_HOME || (ui.btn & (1u << B_HOME)))) {
        if (ui.btn & (1u << B_HOME))
            ui.btn_used |= 1u << B_HOME;
        if (down) {
            if (ui.chain_first >= 0 && ui.chain_first != wp) {
                char t[16], *q = t;
                seq_chain(&seq, ui.chain_first, wp);
                q = put_i(q, (ui.chain_first < wp ? ui.chain_first : wp) + 1);
                *q++ = '-';
                put_i(q, (ui.chain_first < wp ? wp : ui.chain_first) + 1);
                say("CHAIN P", t);
            } else {
                ui.chain_first = (int8_t)wp;
                seq_chain(&seq, 0, 0);
                seq_cue(&seq, wp);
            }
        } else if (ui.chain_first == wp) {
            ui.chain_first = -1;
        }
        return;
    }
    if (bl >= 0 && (ui.btn & (1u << B_HOME)) && (drum_mix_page() >= 0 || (ui.view == V_MIX && cur_page() == 0))) {
        ui.btn_used |= 1u << B_HOME;                  /* MIX + HOME + black key: mute that channel */
        if (down && drum_mix_page() >= 0)
            mute_track(drum_mix_page(), bl);
        else if (down && bl < UI_PARTS)
            mute_part(bl);
        return;
    }
    if (bl >= 0 && ui.view == V_MIX && cur_page() == 0) {   /* MIX's PARTS: black keys 1-5 pick the part */
        if (down && bl < UI_PARTS) {
            ui.mixsel = (uint8_t)bl;
            build_pages();
        }
        return;
    }
    if (bl >= 0 && drum_mix_page() >= 0) {            /* MIX, a drum machine's page: black keys pick the track */
        if (down) {
            int km = drum_mix_page();
            ui.sel[km] = (uint8_t)bl;
            if (proj.set.keysound || !seq.playing)
                engine_drum(km, bl, 0.75f);
            build_pages();
        }
        return;
    }
    if (ui.view == V_HOME && bl >= 0) {
        if (down && bl < UI_PARTS)
            mute_part(bl);
        return;
    }
    if (ui.view == V_MIX || ui.view == V_FX)          /* MASTER, FX: the keys choose nothing (they used to */
        return;                                       /* play the part's steps or the break's slices) */
    if (is_drum() && bl >= 0 && (ui.btn & (1u << B_HOME))) {   /* HOME + black key: mute that track */
        ui.btn_used |= 1u << B_HOME;
        if (down)
            mute_track(ui.part, bl);
        return;
    }
    if (is_drum()) {
        if (bl >= 0)
            drum_key(bl, down);
        else if (w >= 0)
            drum_step(w, down);
    } else if (is_303()) {
        if (kbd_on())                                  /* REC: the keys play and write notes; FREE PLAY: play */
            bass_kbd(k, down);
        else if (w >= 0)
            bass_step_key(w, down);
    } else UI_SAMPLER_IF { /* sampler input belongs to the separate firmware */
        brkpart_t *bp = &cur_pat()->brk;
        if (bl >= 0 && bl < 8 && down && ui.brk_held >= 0) {     /* a step held + black 1-8: its own slice */
            int st = ui.brk_held;
            if(proj.variant.arrangement.flags&POLY_FLAG)engine_lane_break_step(seq.ppat[TRK_BRK],st,1,ui_break_slice(bp,st)==bl+1?0:bl+1);
            else bp->slice[st]=(uint8_t)(bp->slice[st]==bl+1?0:bl+1);
            bp->steps |= 1u << st;
            ui.hold_used = 1;                          /* its release keeps the step */
            ui.brk_pinkeys |= (uint16_t)(1u << bl);
            mark_dirty();
            if (ui_break_slice(bp,st)) {
                char t[24];
                put_i(put_s(put_i(put_s(t, "STEP "), st + 1), ": SLICE "), bl + 1);
                say(t, 0);
            } else
                say("STEP: THE GENERATOR'S SLICE", 0);
        } else if (bl >= 0 && !down && (ui.brk_pinkeys & (1u << bl))) {
            ui.brk_pinkeys &= (uint16_t)~(1u << bl);
        } else if (bl >= 0)
            engine_brk_live(bl, down);
        else if (w >= 0 && down) {                     /* as the drums: empty on at once, a tap takes it off */
            ui.brk_held = (int8_t)w;
            ui.hold_used = 0;
            ui.hold_t0 = STEP_EVENT_MS();STEP_EVENT_SET(hold_generation);
            ui.hold_created = !((bp->steps >> w) & 1u);
            if (ui.hold_created) {
                bp->steps |= 1u << w;
                mark_dirty();
            }
        } else if (w >= 0 && ui.brk_held == w) {
            if (!ui.hold_created && !ui.hold_used && STEP_EVENT_SAME(hold_generation) && STEP_EVENT_MS() - ui.hold_t0 < STEP_TAP_MS) {
                bp->steps &= ~(1u << w);
                mark_dirty();
            }
            if (ui.hold_used)
                lock_release();
            ui.brk_held = -1;
        }
    }
}

static POLY_COLD void list_move(int d)
{
    int s = ui.list_sel, step = d < 0 ? -1 : 1, t;
    for (; d; d -= step) {                             /* a row at a time, over the section headers */
        for (t = s + step; t >= 0 && t < ui.list_n && list_skip(t); t += step)
            ;
        if (t < 0 || t >= ui.list_n)
            break;
        s = t;
    }
    ui.list_sel = (uint8_t)s;
    if (ui.list_sel < ui.list_top)
        ui.list_top = ui.list_sel;
    if (ui.list_sel >= ui.list_top + 6)
        ui.list_top = (uint8_t)(ui.list_sel - 5);
}

static POLY_COLD void list_enter(void)
{
    pref_t r = list_rows[ui.list_sel];
    if (P_KIND(r) != R_ACT)
        return;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(P_A(r)==ACT_MUTES_SAVE){if(project_performance_upgrade_needed())mutes_save_question();else save_project();return;}
#endif
    if(P_A(r)==ACT_COPY_SEQUENCES)open_copy_sequences();
    else if(P_A(r)==ACT_SCOPED_PASTE)copy_native_action(0,0);
    else if(P_A(r)==ACT_BLOCK_DEL)
        ask(ACT_BLOCK_DEL,0,"DELETE THIS BLOCK?","KEEP PATTERNS AND SOUNDS");
    else if(P_A(r)==ACT_BLOCK_DUP)
        ask(ACT_BLOCK_DUP,0,"DUPLICATE BLOCK?","NEW PATTERNS; INSERT AFTER");
    else if (P_A(r) == ACT_CLEAR_PAT)
        ask(ACT_CLEAR_PAT, 0, "CLEAR THIS PATTERN?", "ALL PARTS");
    else if (P_A(r) == ACT_RESET)
        ask(ACT_RESET, 0, "FACTORY RESET?", "SOUND, PATTERNS, SONG");
    else if (P_A(r) == ACT_FREEZE_VOICE || P_A(r) == ACT_FREEZE_ALL)
        ask(P_A(r),0,P_A(r)==ACT_FREEZE_VOICE?"FREEZE THIS VOICE?":"FREEZE ALL EUCLIDEAN?",
            "REPLACES STORED STEPS");
    else if (P_A(r) == ACT_INTRO_128)
        ask(ACT_INTRO_128, 0, "LOAD 128-BAR INTRO?", "USES PATTERNS P1-P18");
    else if (P_A(r) == ACT_SONG_CLR)
        ask(ACT_SONG_CLR, 0, "CLEAR THE SONG?", 0);
    else
        run_action(P_A(r), 0);
}

static void close_overlay(void)
{
#ifdef X0X_NAMED_GROUPS
 if(name_edit.active){open_mutes();say("NAME CANCELLED",0);return;}
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(automatic_active){automatic_active=0;open_global();return;}
#endif
    if(mutes_active){mutes_active=0;open_global();return;}
#endif
    if(copy_sequences_open()){open_global();return;}
    if (ui.view == V_GLO) {
        ui.overlay = O_NONE;
        set_view(ui.prev_view == V_GLO ? V_PART : ui.prev_view);
        return;
    }
    ui.overlay = O_NONE;
}

static POLY_COLD void button_tap(int b)
{
#ifdef X0X_NAMED_GROUPS
 if(name_edit.active&&b!=B_SEL&&b!=B_HOME){say("APPLY / CANCEL NAME",0);return;}
#endif
    if (perf_testing()) {                             /* the test owns the transport: HOME or PLAY stop it */
        if ((b == B_HOME || b == B_PLAY) && perf.phase != 3)
            perf_test_abort();
        return;
    }
#ifdef X0X_EUCLIDEAN_LIVE_UI
    if(ui.overlay==O_NONE&&euclidean_page()&&euclidean_live_ui_button(b))return;
#endif
    if (ui.overlay == O_ASK) {                        /* a question takes SEL or HOME only */
        if (b == B_SEL) {
            ui.overlay = O_NONE;
            /* input() dispatches this tap on release before updating ui.btn.
             * Retire only its stale SELECT bit for kick confirmation, and only
             * when all physical buttons/keys are released. Remote and other
             * ownership/transport/protection guards remain unchanged. */
            if ((ui.ask_act == ACT_KICK_STORE || ui.ask_act == ACT_KICK_RECALL) &&
                !plat_buttons() && !plat_keys())
                ui.btn &= ~(1u << B_SEL);
            run_action(ui.ask_act, ui.ask_arg);
        } else if (b == B_HOME) {
            ui.overlay = O_NONE;
            say("CANCELLED", 0);
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#ifdef X0X_AUTO_BREAK_PROTOTYPE
            if(ui.ask_act==ACT_MUTES_SAVE && automatic_active)open_automatic();else
#endif
            if(ui.ask_act==ACT_MUTES_SAVE && mutes_active)open_mutes();
#endif
        } else
            return;
        if (ui.view == V_GLO)
            ui.overlay = O_LIST;
        return;
    }
    switch (b) {
    case B_PLAY:
        if (ui.btn & (1u << B_HOME)) {               /* HOME + PLAY: redo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(1);
            break;
        }
        if (seq.playing)
            seq_stop(&seq);
        else if (ui.view != V_SONG)
            seq_start_pattern(&seq);
        else {
            if(arrangement_panel_locked() && !song()->len){say("ARRANGEMENT IS EMPTY",0);break;}
            seq.song_start = ui.song_sel < song()->len ? ui.song_sel : 0;
            seq_start(&seq);
        }
        break;
    case B_REC:
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
        if((ui.view==V_CNST
#ifdef X0X_SCOPED_LOCKS_PROJECT
        ||ui.view==V_RLOCK
#endif
        )&&!(ui.btn&(1u<<B_HOME))){say("CONFIG VIEW: REC OFF",0);break;}
#endif
#ifdef X0X_MODULATION_PROJECT
        if(ui.view==V_MOD&&!(ui.btn&(1u<<B_HOME))){say("CONFIG VIEW: REC OFF",0);break;}
#endif
        if (ui.btn & (1u << B_HOME))
 {               /* HOME + REC: undo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(0);
            break;
        }
        if (ui.btn & (1u << B_SAVE)) {               /* SAVE + REC: clear this part (asks) */
            char t[24];
            ui.btn_used |= 1u << B_SAVE;
            put_s(put_s(t, "CLEAR "), PART_N[ui.part]);
            ask(ACT_CLEAR_PART, ui.part, t, "IN THIS PATTERN?");
            break;
        }
        if (ui.view == V_SONG && arrangement_panel_refuse()) break;
        ui.rec = !ui.rec;
        if (ui.rec && is_303())
            ui.wpos[bidx()] = 0;
        say(ui.rec ? "RECORD ON: KEYS + KNOBS" : "RECORD OFF", 0);
        break;
    case B_HOME:                                      /* the pattern; again: the song (a list: back) */
        if (ui.overlay != O_NONE || ui.view == V_GLO)
            close_overlay();
        else if (ui.view == V_HOME) {
            *page_of(V_SONG) = 0;
            set_view(V_SONG);
        } else
            set_view(V_HOME);
        break;
    case B_SEL:
        if (ui.overlay == O_LIST)
            list_enter();
        else
            open_list_of_pages();
        break;
    case B_EDIT:
        if (ui.view == V_PART && ui.overlay == O_NONE)
            *page_of(V_PART) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_PART);
        break;
    case B_ARP:
        if (!is_303() && !is_drum()) {
            warn("PICK A DRUM OR 303 PART", 0);
            break;
        }
        if (ui.view == V_GEN && ui.overlay == O_NONE)  /* the generator; again: its next page */
            *page_of(V_GEN) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_GEN);
        break;
    case B_FX:
        if (ui.view == V_FX && ui.overlay == O_NONE)
            *page_of(V_FX) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_FX);
        break;
    case B_LFO:
        if (ui.view == V_MIX && ui.overlay == O_NONE)
            *page_of(V_MIX) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_MIX);
        break;
    case B_GLO:
        if (ui.view == V_GLO)
            close_overlay();
        else {
            set_view(V_GLO);
            open_global();
        }
        break;
    case B_SEQ:                                       /* the part's steps; again: the next page */
        if (ui.view == V_SEQ && ui.overlay == O_NONE)
            *page_of(V_SEQ) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_SEQ);
        break;
    case B_SAVE: save_project(); break;
    case B_OCTUP:
    case B_OCTDN: {
        int up = b == B_OCTUP;
        if (ui.btn & (1u << B_SAVE)) {               /* SAVE + OCT: the bank a copy goes to */
            ui.btn_used |= 1u << B_SAVE;
            ui.pbank = (uint8_t)up;
            say(up ? "COPY TO P17-32" : "COPY TO P1-16", 0);
            ui.help = 0;
        } else if (steps_view() && is_303() && !ui.rec && ui.held_step >= 0) {   /* a held step: its octave */
            held_note_by(up ? 12 : -12);
        } else if(capture_page()){
            capture_native_action(!up,0,0);
#ifdef X0X_EUCLIDEAN_PROJECT
        } else if(euclidean_page()){
            euclidean_native_action(0,0);
#endif
        } else if (ui.view == V_GEN && le_ui_page()) {
            /* OCT must not reach generation, variation, or Freeze/Store here. */
            say("LIVE: USE KNOBS",0);
        } else if (ui.view == V_GEN && is_drum()) {
            if(cur_page() && cur_page()!=4)variation_native_action(0,!up,0);else drum_generate_native_action(0,up);
        } else if (ui.view == V_GEN && is_303() && cur_page()>=3) {
            variation_native_action(0,!up,0);
        } else if (ui.view == V_GEN && cur_page()==2) {
            generate_native_action(0,up);
        } else if (ui.view == V_GEN) {
#ifdef X0X_SCOPED_LOCKS_PROJECT
            if(ui_legacy_locked_action(up))break;
#endif
            bpart_t *bp = &cur_pat()->bass[bidx()];
            if (up) {
                char t[20];
                bp->gen.seed = tb3po_new_seed(plat_ms() ^ (ui.frame << 7));
                tb3po_generate(bp);
                ui.gen_stale[bidx()] = 0;
                put_hex(put_s(t, "NEW LINE "), bp->gen.seed & 0xFFFFu, 4);
                say(t, 0);
            } else {
                uint32_t r = bp->gen.seed ^ plat_ms();
                tb3po_mutate(bp, &r);
                ui.gen_stale[bidx()] = 0;
                say("MUTATED", 0);
            }
            mark_dirty();
        } else if (kbd_on() && steps_view()) {        /* the keyboard's octave */
            if (ui.btn & (1u << B_LFO)) {                 /* LFO + OCT: a tie; ENV + OCT: a rest */
                ui.btn_used |= 1u << B_LFO;
                bass_write(bidx(), 0, G_TIE);
            } else if (ui.btn & (1u << B_ENV)) {
                ui.btn_used |= 1u << B_ENV;
                bass_write(bidx(), 0, G_REST);
            } else {
                char t[12];
                ui.oct = (int8_t)(ui.oct + (up ? 1 : -1));
                ui.oct = ui.oct < -2 ? -2 : ui.oct > 3 ? 3 : ui.oct;
                put_i(put_s(t, "OCTAVE "), ui.oct);
                say(t, 0);
            }
        } else if (ui.view == V_HOME || ui.view == V_SONG) {   /* the pattern bank: 1-16, 17-32 */
            ui.pbank = (uint8_t)up;
            say(up ? "PATTERNS 17-32" : "PATTERNS 1-16", 0);
        } else {
            char t[20];
            int pg_ = ui.spage + (up ? 1 : -1);
            ui.spage = (uint8_t)(pg_ < 0 ? 0 : pg_ > (is_drum()||is_303()?7:3) ? (is_drum()||is_303()?7:3) : pg_);
            put_i(put_s(put_i(put_s(t, "STEPS "), ui.spage * 16 + 1), "-"), ui.spage * 16 + 16);
            say(t, 0);
        }
        break;
    }
    default: break;
    }
}

#include "song_audition_protocol.h"
#include "song_audition.inc"

#include "../seq/step_timing.h"

static int ui_timing_target(int *step,int *lane)
{
    if(ui.view!=V_SEQ || ui.overlay!=O_NONE || ui.rec || seq.playing ||
       seq.req_start || seq.req_cont || le_ui_page())return 0;
    if(is_drum()){
        *step=ui.hold_step;
        *lane=ui.part*NDRUM+ui.sel[ui.part];
        return *step>=0 && ui.sel[ui.part]<NDRUM && seq.lane_enabled;
    }
    if(is_303()){
        *step=ui.held_step;
        *lane=22+bidx();
        return *step>=0 && cur_pat()->bass[bidx()].dir!=DIR_RANDOM;
    }
    return 0;
}

static int ui_timing_set(unsigned pattern,unsigned lane,unsigned step,int value)
{
    if(value<-STEP_TIMING_LIMIT)value=-STEP_TIMING_LIMIT;
    if(value>STEP_TIMING_LIMIT)value=STEP_TIMING_LIMIT;
    if(step_timing_get(pattern,lane,step)==value)return 1;
    uint32_t irq=plat_control_enter();
    int ok=step_timing_set(pattern,lane,step,value);
    plat_control_leave(irq);
    if(ok)mark_dirty();
    else say("STEP TIMING FULL",0);
    return ok;
}

static POLY_COLD void input(void)
{
    if (seq.song_audition) {
        uint32_t buttons = plat_buttons();
        if ((buttons & ~ui.btn & (1u << B_PLAY)) ||
            (!plat_midi_connected() && (seq.playing || seq.req_start || seq.req_cont)))
            ui_song_audition_cc(AUDITION_CC_STOP);
        ui.btn = buttons;
        ui.keys = plat_keys();
        for (unsigned i = 0; i < NE; ++i) enc(i);
        audition_finish_if_stopped();
        return;
    }
#ifdef X0X_EUCLIDEAN_LIVE_UI
    euclidean_live_ui_poll();
#endif
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int e;
#ifdef X0X_COMPOSITION_STAGING
    if(btn!=ui.btn||keys!=ui.keys)review_stage_reset();
#endif
    ch = btn ^ ui.btn;
#ifdef X0X_HOME_FILTER_FINE
    if(ch)fine_clicks=0;
#endif
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            any_button = 1;
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_REC || i == B_PLAY)             /* transport acts on the press: timing */
                button_tap((int)i);
        } else if (!(ui.btn_used & m) && i != B_REC && i != B_PLAY &&
                   (i != B_SAVE || !copy_prompt_shown)) {
            button_tap((int)i);
        }
    }
    if (btn || keys || btn != ui.btn || keys != ui.keys)
        ui.act_t = plat_ms();                         /* held or changed: being played */
    copy_tick(btn, keys);
    help_tick(btn, keys);
    ui.btn = btn;
#ifdef X0X_INPUT_EVENT_DELIVERY
    input_event_t event;unsigned budget=INPUT_EVENT_CAP;
    while(budget--&&plat_input_event(&event)){
        uint32_t bit=1u<<event.key;
        if(!!(ui.keys&bit)==event.down)continue;
        ui.keys=event.down?(ui.keys|bit):(ui.keys&~bit);
        key_scan_ms=event.ms;key_scan_generation=event.generation;key_scan_active=1;
        key_scan_replay=(uint8_t)(event.down&&!(keys&bit));key_event(event.key,event.down);key_scan_replay=key_scan_active=0;
    }
    if(plat_input_events_lost()&INPUT_EVENT_OVERFLOW)say("INPUT TOO BUSY",0);
#endif
    ch = keys ^ ui.keys;
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++)
        if (ch & (1u << i)) {
#ifdef X0X_INPUT_SCAN_TIMING
            key_scan_ms=plat_ms();key_scan_generation=0;
            (void)plat_key_event((int)i,(keys>>i)&1u,&key_scan_ms,&key_scan_generation);key_scan_active=1;
#endif
            key_event((int)i, (keys >> i) & 1u);
#ifdef X0X_INPUT_SCAN_TIMING
            key_scan_active=0;
#endif
        }
    build_pages();
    if (!seq.playing && !seq.req_start && !seq.req_cont)
        seq.pattern_preview = 0;
    if (!seq.pattern_preview && (arrangement_panel_locked() || !seq.playing))
        seq.song_on = (uint8_t)(arrangement_panel_locked() || ui.view == V_SONG);
    seq.song_rec = (uint8_t)(seq.song_on && ui.rec && !arrangement_panel_locked()); /* arrangement uses acknowledged lab edits */
    if (ui.overlay == O_ASK) {                         /* a question: the knobs wait */
        for (i = 0; i < NE; i++)
            enc((int)i);
        return;
    }
    if (perf_testing()) {                              /* the test owns the knobs too */
        for (i = 0; i < NE; i++)
            enc((int)i);
        return;
    }
    if ((e = enc(EN_SELECT)) != 0) {             /* SELECT: move; with HOME held: tempo */
        int step,lane;
        if(!ui.btn && ui_timing_target(&step,&lane)){
            unsigned pattern=seq.ppat[ui.part];
            ui_timing_set(pattern,(unsigned)lane,(unsigned)step,step_timing_get(pattern,lane,step)+e);
            if(is_drum())ui.hold_used=1;
            else ui.step_edited=1;
        } else if (held_any_step() >= 0 && !(ui.btn & (1u << B_HOME))) {
            prob_turn(e);                             /* a step held: its chance */
        } else if (ui.btn & (1u << B_HOME)) {
            float bpm = seq.bpm + (float)accel(EN_SELECT, e, 200);
            seq.bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
            ui.btn_used |= 1u << B_HOME;
            ui.touched = 4;
            ui.touch_until = plat_ms() + 900u;
            mark_dirty();
        } else if (ui.overlay == O_LIST) {
            list_move(e > 0 ? 1 : -1);
        } else {
            int p = cur_page() + (e > 0 ? 1 : -1);
            *page_of(ui.view) = (uint8_t)(p < 0 ? 0 : p >= pg.n ? pg.n - 1 : p);
        }
    }
    if ((e = enc(EN_ALGO)) != 0) {               /* ALGORITHM: the part; in a list, the value */
        if (ui.overlay == O_LIST) {
            turn_ref(list_rows[ui.list_sel], e, EN_ALGO);
        } else {
            int p = ui.part + (e > 0 ? 1 : -1);
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
            if(ui.view==V_CNST
#ifdef X0X_SCOPED_LOCKS_PROJECT
             ||ui.view==V_RLOCK
#endif
            )p=ui.part;
#endif
#ifdef X0X_MODULATION_PROJECT
            if(ui.view==V_MOD)p=p<PART_303A?PART_303A:p>PART_303B?PART_303B:p;
#endif
            ui.part = (uint8_t)(p < 0 ? 0 : p >= UI_PARTS ? UI_PARTS - 1 : p);
            if (ui.view == V_GEN && !is_303() && !is_drum())         /* TB-3PO is a 303's */
                set_view(V_PART);
            UI_OUTLINE_INVALIDATE();
            build_pages();
            if (ui.view == V_MIX) {                   /* MIX follows: a drum machine's tracks, else that part on PARTS */
                int k;
                ui.mixsel = ui.part;
                build_pages();
                *page_of(V_MIX) = 0;
                for (k = 1; is_drum() && k < pg.n; k++)
                    if (drum_mix_kit((unsigned)k) == ui.part) {
                        *page_of(V_MIX) = (uint8_t)k;
                        break;
                    }
            }
        }
    }
    if ((e = enc(EN_PRESET)) != 0)
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
      if(ui.view!=V_CNST
#ifdef X0X_SCOPED_LOCKS_PROJECT
         &&ui.view!=V_RLOCK
#endif
        )
#endif
    {             /* PRESETS: a part's screen, that part; else all five */
        int part = part_view() ? ui.part : PART_909, c = seq_cue_of(&seq, part);
        int p = (c >= 0 ? c : seq.ppat[part]) + (e > 0 ? 1 : -1);
        p = p < 0 ? 0 : p >= NPAT ? NPAT - 1 : p;
        seq_chain(&seq, 0, 0);
        if (part_view())
            seq_cue_part(&seq, part, p);
        else
            seq_cue(&seq, p);
        ui.pbank = (uint8_t)(p / 16);                 /* HOME shows the bank it is in */
    }
    for (i = 0; i < 4; i++) {
        if ((e = enc(EN_K1 + (int)i)) == 0)
            continue;
        if (lock_step() >= 0) {                         /* EDIT, a step held: its p-lock */
            if(P_KIND(pg.r[cur_page()][i])==R_KVEL)turn_ref(pg.r[cur_page()][i],e,EN_K1+(int)i);else lock_turn(pg.r[cur_page()][i], e, EN_K1 + (int)i);
            continue;
        }
        if (ui.view == V_SEQ && is_303() && ui.held_step >= 0) {     /* SEQ, a held step's knobs edit it */
            bpart_t *bp = &cur_pat()->bass[bidx()];
            bstep_t value=ui_bass_at(bp,ui.held_step),*st=&value;
            ui.step_edited = 1;
            mark_dirty();
            if (i == 0) {
                held_note_by(e);
            } else if (i == 1) {
                st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | (bstep_gate(st) + (e > 0 ? 1 : 2)) % 3);
            } else if (i == 2) {
                st->flags ^= BS_ACCENT;
            } else {
                st->flags ^= BS_SLIDE;
            }
            if(i)ui_bass_store(bp,ui.held_step,value);
            continue;
        }
        if (ui.btn & (1u << B_SAVE)) {                  /* SAVE + knob: forget that knob's motion */
            ui.btn_used |= 1u << B_SAVE;
            motion_forget(pg.r[cur_page()][i]);
            continue;
        }
        if (ui.btn & (1u << B_ENV)) {                   /* ENV + knob: back to its power-on value (#19) */
            pref_t r = pg.r[cur_page()][i];
            const x0x_param_t *d = pref_desc(r);
            ui.btn_used |= 1u << B_ENV;
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
            if(P_KIND(r)==R_CNST){nc_ui_set(P_C(r),P_B(r),0,1);continue;}
#ifdef X0X_SCOPED_LOCKS_PROJECT
            if(P_KIND(r)==R_RLOCK){sl_ui_set(P_C(r),0,1);continue;}
#endif
#endif
#ifdef X0X_MODULATION_PROJECT
            if(P_KIND(r)==R_MOD){mod_ui_set(P_A(r),P_C(r),P_B(r),0,1);continue;}
#endif
#ifdef X0X_ARP_PROTOTYPE
            int power_on=d?xp_default(d):0;
#ifdef X0X_ARP_PROTOTYPE
            if(P_KIND(r)==R_ARP && P_A(r)==1 && P_C(r)>=1 && P_C(r)<=4)power_on+=36;
#endif
            if (d && P_KIND(r) != R_ACT && P_KIND(r) != R_STRIPDEFAULT && P_KIND(r) != R_HDR && pref_get(r) != power_on) {
                pref_set(r, power_on);
#else
            if (d && P_KIND(r) != R_ACT && P_KIND(r) != R_STRIPDEFAULT && P_KIND(r) != R_HDR && pref_get(r) != xp_default(d)) {
                pref_set(r, xp_default(d));
#endif
                motion_touch(r);
            }
        } else
            turn_ref(pg.r[cur_page()][i], e, EN_K1 + (int)i);
        ui.touched = (int8_t)i;
        ui.touch_until = plat_ms() + 900u;
    }
}

/* ================================================================== drawing === */
#define HDR_H 20
#define MAIN_Y 20
#define BAND_H 69                     /* the main area: two bands of 69 (the knob row takes the 6 below) */
#define KNOB_Y 158
#define KNOB_H 82

static uint32_t blit_hash[4];
static void ui_draw_invalidate(void)
{
    int i;
    UI_OUTLINE_INVALIDATE();
    for (i = 0; i < 4; i++) blit_hash[i] = 0;
}
static uint32_t cv_hash(void)
{
    uint32_t i, h = 2166136261u, n = cv_w * cv_h;
    for (i = 0; i < n; i++)
        h = (h ^ cv_px[i]) * 16777619u;
    return h ^ (cv_w << 16) ^ cv_h;
}
static void cv_commit(int region, uint32_t x, uint32_t y)
{
    uint32_t h = cv_hash();
    if (h != blit_hash[region]) {
        blit_hash[region] = h;
        cv_blit(x, y);
    }
}

/* the main area sends only the rectangle that changed: the panel has no tearing-effect line the
 * FM-1 can see, so a transfer the panel's refresh overtakes shows half old, half new. The whole
 * area is 69 KB, 18 ms at 30 MHz, longer than a refresh, so every playhead step sheared; the two
 * columns a step changes are ~3 ms. Rows and 8-pixel column blocks are hashed against the last
 * frame sent; the changed rectangle is packed to the front of the canvas (it is rebuilt every
 * frame) and sent as one transfer. blit_hash[region] == 0 (a reset) sends it all. */
#ifdef X0X_TILED_MAIN_CANVAS
#define MAIN_ROWS BAND_H
#else
#define MAIN_ROWS (2 * BAND_H)
#endif
#define MAIN_COLB (240 / 8)
#ifdef X0X_COMPACT_DISPLAY_CACHE
#define MAIN_HASH_GROUP 4u
#else
#define MAIN_HASH_GROUP 1u
#endif
#define MAIN_HASH_ROWS ((MAIN_ROWS+MAIN_HASH_GROUP-1u)/MAIN_HASH_GROUP)
#ifdef X0X_TILED_MAIN_CANVAS
static uint32_t main_rowh[2][MAIN_HASH_ROWS],main_colh[MAIN_COLB];
static uint32_t main_colh_second[MAIN_COLB] __attribute__((section(".noinit")));
#define MAIN_OLD_ROW(r) main_rowh[band][r]
#define MAIN_OLD_COL(c) (band?main_colh_second[c]:main_colh[c])
#define MAIN_SENT (1u<<band)
#define MAIN_RESET (!(blit_hash[region]&MAIN_SENT))
#else
static uint32_t main_rowh[MAIN_HASH_ROWS], main_colh[MAIN_COLB];
#define MAIN_OLD_ROW(r) main_rowh[r]
#define MAIN_OLD_COL(c) main_colh[c]
#define MAIN_SENT 1u
#define MAIN_RESET (!blit_hash[region])
#endif
static void cv_commit_rect(int region, uint32_t x, uint32_t y
#ifdef X0X_TILED_MAIN_CANVAS
 ,unsigned band
#endif
 )
{
    uint32_t rowh[MAIN_HASH_ROWS], colh[MAIN_COLB], r, c, r0 = MAIN_ROWS, r1 = 0, c0 = MAIN_COLB, c1 = 0, w, h, k;
    for (c = 0; c < MAIN_COLB; c++)
        colh[c] = 2166136261u;
    for (r = 0; r < MAIN_ROWS; r++) {
        const uint16_t *q = cv_px + r * 240u;
        uint32_t hr = (r%MAIN_HASH_GROUP)?rowh[r/MAIN_HASH_GROUP]:2166136261u;
        for (c = 0; c < MAIN_COLB; c++) {
            uint32_t hc = colh[c];
            for (k = 0; k < 8u; k++) {
                hr = (hr ^ q[k]) * 16777619u;
                hc = (hc ^ q[k]) * 16777619u;
            }
            colh[c] = hc;
            q += 8;
        }
        rowh[r/MAIN_HASH_GROUP] = hr;
    }
    if (MAIN_RESET) {                               /* after a reset: all of it */
        r0 = c0 = 0;
        r1 = MAIN_ROWS - 1;
        c1 = MAIN_COLB - 1;
    } else {
        for (r = 0; r < MAIN_HASH_ROWS; r++)
            if (rowh[r] != MAIN_OLD_ROW(r)) {
                if (r0 == MAIN_ROWS)
                    r0 = r*MAIN_HASH_GROUP;
                r1 = (r+1u)*MAIN_HASH_GROUP-1u;
                if(r1>=MAIN_ROWS)r1=MAIN_ROWS-1u;
            }
        for (c = 0; c < MAIN_COLB; c++)
            if (colh[c] != MAIN_OLD_COL(c)) {
                if (c0 == MAIN_COLB)
                    c0 = c;
                c1 = c;
            }
        if (r0 == MAIN_ROWS || c0 == MAIN_COLB)
            return;                                     /* nothing changed */
    }
#ifdef X0X_TILED_MAIN_CANVAS
    blit_hash[region] |= MAIN_SENT;
#else
    blit_hash[region] = 1;
#endif
    for (r = 0; r < MAIN_HASH_ROWS; r++)
        MAIN_OLD_ROW(r) = rowh[r];
    for (c = 0; c < MAIN_COLB; c++)
#ifdef X0X_TILED_MAIN_CANVAS
        if(!band)main_colh[c] = colh[c];else main_colh_second[c] = colh[c];
#else
        main_colh[c] = colh[c];
#endif
    w = (c1 - c0 + 1u) * 8u;
    h = r1 - r0 + 1u;
    for (r = 0; r < h; r++) {                         /* pack: the destination never passes the source */
        const uint16_t *src = cv_px + (r0 + r) * 240u + c0 * 8u;
        uint16_t *dst = cv_px + r * w;
        for (k = 0; k < w; k++)
            dst[k] = src[k];
    }
    lcd_blit(x + c0 * 8u, y + r0, w, h, cv_px);
}

static uint16_t blend(uint16_t a, uint16_t b, int t)  /* a..b, t of 16 */
{
    int r = ((a >> 11) * (16 - t) + (b >> 11) * t) >> 4, g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) >> 4,
        bl = ((a & 31) * (16 - t) + (b & 31) * t) >> 4;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
static uint16_t part_col(void) { return PART_COL[ui.part]; }
static uint16_t dim(uint16_t c, int t) { return blend(C_BLACK, c, t); }

static int32_t tw(const felucca_font_t *f, const char *s) { return text_w(f, s); }

/* a font's capital line: the first and last rows of 'H' (rounded half coverage), measured
 * once from the glyph bitmap, so text is centred on what the eye sees rather than on the
 * font's cell (which differs per face and size) */
typedef struct { const felucca_font_t *f; int8_t top, bot; } capm_t;
static capm_t capm[6];
static POLY_COLD const capm_t *caps(const felucca_font_t *f)
{
    int i;
    for (i = 0; i < 6 && capm[i].f; i++)
        if (capm[i].f == f)
            return &capm[i];
    if (i == 6)
        i = 5;
    {
        uint32_t gi = ((uint32_t)'H' <= f->last ? 'H' : '0') - f->first, w = font_bitmap_width(f,gi), bpr = (w + 1u) / 2u, x, y;
        const uint8_t *gd = f->data + font_offset(f,gi);
        int top = -1, bot = 0;
#if FONT_RLE
        font_reader_t reader = {.p = gd, .end = f->data + font_offset(f,gi + 1u)};
#if !FONT_COLUMN_MAJOR
        uint32_t packed = 0;
#endif
        (void)bpr;
#endif
#if FONT_COLUMN_MAJOR
        /* A column packet holds two successive rows. Scan both coverage
         * bits together; capital extents are order-independent min/max. */
        for (x = 0; x < w; x++)
            for (y = 0; y < font_height(f); y += 2u) {
#if FONT_RLE
                uint32_t a = font_next(&reader);
#else
                uint32_t a = gd[x * ((font_height(f) + 1u) / 2u) + y / 2u];
#endif
                if (a & 0x88u) {
                    uint32_t first = y + !(a & 0x80u), last = y + !!(a & 8u);
                    if (top < 0 || first < (uint32_t)top) top = (int)first;
                    if (last > (uint32_t)bot) bot = (int)last;
                }
            }
#else
        for (y = 0; y < font_height(f); y++)
            for (x = 0; x < w; x++) {
#if FONT_RLE
                if (!(x & 1u))
                    packed = font_next(&reader);
                uint32_t a = packed;
#else
                uint32_t a = gd[y * bpr + x / 2u];
#endif
                a = (x & 1u) ? (a & 15u) : (a >> 4);
                if (a >= 8u) {
                    if (top < 0)
                        top = (int)y;
                    bot = (int)y;
                }
            }
#endif
        capm[i].f = f;
        capm[i].top = (int8_t)(top < 0 ? 0 : top);
        capm[i].bot = (int8_t)bot;
    }
    return &capm[i];
}
/* parts of a line ("A 909 GR", "B 909 FL") with a real gap between them: a proportional face's
 * space is too narrow to separate them. A NULL ends the list. */
static int32_t segs(int32_t x, int32_t y, const felucca_font_t *f, uint16_t c, int32_t gap, const char *a,
                    const char *b, const char *d, const char *e)
{
    const char *p[4] = {a, b, d, e};
    int i;
    for (i = 0; i < 4 && p[i]; i++)
        x = cv_text(x, y, f, p[i], c) + gap;
    return x;
}

/* the y to draw f at so its capitals sit centred in [y0, y0 + h) */
static int32_t vc(const felucca_font_t *f, int32_t y0, int32_t h)
{
    const capm_t *m = caps(f);
    int32_t ch = m->bot - m->top + 1;
    return y0 + (h - ch + 1) / 2 - m->top;
}
/* the y to draw g at so its baseline matches f drawn at y */
static int32_t base_y(const felucca_font_t *f, int32_t y, const felucca_font_t *g)
{
    return y + caps(f)->bot - caps(g)->bot;
}
static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - tw(f, s) / 2, y, f, s, c);
}
static void text_r(int32_t rx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(rx - tw(f, s), y, f, s, c);
}

/* ---- anti-aliased shapes. Coverage is 0..16; a pixel is blended over what is there. ---- */
static POLY_COLD void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

/* corner coverage of a radius-r quarter circle, pixel (x, y) of the r x r corner square,
 * 4 x 4 supersampled; and of its 1-px ring (for outlines). Built once. */
#define RMAX 8
#ifdef X0X_COMPACT_DISPLAY_CACHE
#include "corner_coverage.h"
static void corners_init(void) {}
static POLY_COLD unsigned corner_value(unsigned r,unsigned x,unsigned y,unsigned ring){
    if(x>y){unsigned swap=x;x=y;y=swap;}
    return corner_coverage[corner_base[r]+y*(y+1u)/2u+x][ring];
}
#else
static uint8_t corner_fill[RMAX + 1][RMAX][RMAX], corner_ring[RMAX + 1][RMAX][RMAX];
static void corners_init(void)
{
    int r, x, y, sx, sy;
    for (r = 1; r <= RMAX; r++)
        for (y = 0; y < r; y++)
            for (x = 0; x < r; x++) {
                int in = 0, ring = 0;
                for (sy = 0; sy < 4; sy++)
                    for (sx = 0; sx < 4; sx++) {
                        float dx = (float)r - ((float)x + (sx + 0.5f) / 4.0f);
                        float dy = (float)r - ((float)y + (sy + 0.5f) / 4.0f);
                        float d2 = dx * dx + dy * dy;
                        if (d2 <= (float)(r * r)) {
                            in++;
                            if (d2 >= (float)((r - 1) * (r - 1)))
                                ring++;
                        }
                    }
                corner_fill[r][y][x] = (uint8_t)in;
                corner_ring[r][y][x] = (uint8_t)ring;
            }
}

#define corner_value(r,x,y,ring) ((ring)?corner_ring[r][y][x]:corner_fill[r][y][x])
#endif

/* a filled rounded rectangle; r is clamped to fit */
static POLY_COLD void rbox(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    int32_t i, j;
    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    if (r > RMAX)
        r = RMAX;
    if (r < 1) {
        cv_rect(x, y, w, h, c);
        return;
    }
    cv_rect(x + r, y, w - 2 * r, h, c);
    cv_rect(x, y + r, r, h - 2 * r, c);
    cv_rect(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = corner_value((unsigned)r,(unsigned)i,(unsigned)j,0);
            px_blend(x + i, y + j, c, a);
            px_blend(x + w - 1 - i, y + j, c, a);
            px_blend(x + i, y + h - 1 - j, c, a);
            px_blend(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

/* a 1-px rounded outline */
static POLY_COLD void rframe(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    int32_t i, j;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    if (r > RMAX)
        r = RMAX;
    if (r < 1)
        r = 1;
    cv_rect(x + r, y, w - 2 * r, 1, c);
    cv_rect(x + r, y + h - 1, w - 2 * r, 1, c);
    cv_rect(x, y + r, 1, h - 2 * r, c);
    cv_rect(x + w - 1, y + r, 1, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = corner_value((unsigned)r,(unsigned)i,(unsigned)j,1);
            px_blend(x + i, y + j, c, a);
            px_blend(x + w - 1 - i, y + j, c, a);
            px_blend(x + i, y + h - 1 - j, c, a);
            px_blend(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

/* the radius that suits a box of height h: soft, never round */
static int32_t rad_of(int32_t h) { return h >= 30 ? 6 : h >= 18 ? 4 : h >= 9 ? 3 : 2; }
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rbox(x, y, w, h, rad_of(h < w ? h : w), c); }
static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rframe(x, y, w, h, rad_of(h < w ? h : w), c); }

/* an anti-aliased disc of radius r (float) at (cx, cy) */
static POLY_COLD void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            float a = fm_clampf(r - d + 0.5f, 0.0f, 1.0f);
            px_blend(x, y, c, (uint32_t)(a * 16.0f + 0.5f));
        }
}
static void dot(int32_t x, int32_t y, int32_t r, uint16_t c) { disc((float)x + 0.5f, (float)y + 0.5f, (float)r + 0.3f, c); }

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static POLY_COLD float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, thickness th, anti-aliased, round ends; the
 * value filled from the start (or from the top, for a bipolar value) and a round handle */
static POLY_COLD void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;  /* start at 135 degrees, in turns */
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f;
    float lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f, hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x + 0.5f - 0.5f, dy = (float)y + 0.5f - 0.5f, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;                              /* the gap at the bottom; the caps close it */
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {   /* round ends: the track's, then the fill's, then the handle */
        float e0 = (a0) * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, C_BLACK);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, C_WHITE);
    }
}

static POLY_COLD void play_icon(int32_t x, int32_t y, uint16_t c)
{
    int32_t i, j;
    for (j = 0; j < 11; j++)                           /* a triangle, edges anti-aliased */
        for (i = 0; i < 9; i++) {
            float fy = (float)j + 0.5f - 5.5f, fx = (float)i + 0.5f;
            float edge = 8.0f - fx - fm_fabsf(fy) * 1.3f;
            float a = fm_clampf(edge * 0.7f + 0.5f, 0.0f, 1.0f) * fm_clampf(fx + 0.5f, 0.0f, 1.0f);
            px_blend(x + i, y + j, c, (uint32_t)(a * 16.0f + 0.5f));
        }
}

/* the length of the part on screen, when its keys are steps (0: they are not) */
static int steps_len(void)
{
    if (is_drum())
        return ui_drum_length(cur_pat(),ui.part,ui.sel[ui.part]);
    if (is_303() && !ui.rec)
        return ui_bass_length(bidx());
    return 0;
}

/* -------------------------------------------------------------- header --- */
static POLY_COLD void draw_header(void)
{
    char b[24];
    int32_t x;
    cv_begin(240, HDR_H, C_BLACK);
    cv_rect(0, HDR_H - 1, 240, 1, C_LINE);
    if (ui.msg_until && (int32_t)(ui.msg_until - plat_ms()) > 0) {   /* what a button just did */
        box(0, 0, 240, HDR_H - 1, part_col());
        text_c(120, vc(&FONT_B, 0, HDR_H - 1), &FONT_B, ui.msg, C_BLACK);
        cv_commit(0, 0, 0);
        return;
    }
    ui.msg_until = 0;
    if (part_view()) {                                /* the part chip, then where we are */
        int32_t w = tw(&FONT_B, PART_N[ui.part]) + 12;
        box(0, 1, w, 17, part_col());
        cv_text(6, vc(&FONT_B, 1, 17), &FONT_B, PART_N[ui.part], C_BLACK);
        x = w + 6;
        if (ui.view == V_GEN)
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, (euclidean_page()||le_ui_page())?"EUCLIDEAN":is_drum()?"RHYTHM":"TB-3PO", C_HI) + 6;
        else if (ui.view == V_SEQ)
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, !kbd_on() ? "SEQ" : ui.rec ? "SEQ KEYS" : "FREE PLAY",
                        kbd_on() ? C_AMB : C_HI) + 6;
        else if (kbd_on())                            /* REC: KEYS (written); FREE PLAY: said so */
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, ui.rec ? "KEYS" : "FREE PLAY", C_AMB) + 6;
    } else {
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        x = cv_text(4, vc(&FONT_B, 1, 17), &FONT_B, (mutes_active
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 ||automatic_active
#endif
 ) ? list_title : VIEW_N[ui.view], C_HI) + 6;
#else
        x = cv_text(4, vc(&FONT_B, 1, 17), &FONT_B, VIEW_N[ui.view], C_HI) + 6;
#endif
        if (drum_mix_page() >= 0)                     /* MIX: 909 / MIX: 808 (whose tracks these are) */
            x = cv_text(x - 6, vc(&FONT_B, 1, 17), &FONT_B, drum_mix_page() ? ": 808" : ": 909",
                        PART_COL[drum_mix_page()]) + 6;
    }
    {   /* the pattern of the part on screen (else the 909's), its cue; in SONG mode the bar */
        int part = part_view() ? ui.part : PART_909, cue = seq_cue_of(&seq, part);
        if (seq.song_on) {
            b[0] = 'S';
            put_i(b + 1, (seq.playing ? seq.song_pos : ui.song_sel) + 1);
            x = cv_text(132, vc(&FONT_B, 1, 17), &FONT_B, b, seq.song_rec ? RGB(255, 90, 80) : C_AMB);
        } else {
            b[0] = 'P';
            put_i(b + 1, seq.ppat[part] + 1);
            x = cv_text(132, vc(&FONT_B, 1, 17), &FONT_B, b, C_WHITE);
        }
        if (cue >= 0 && cue != seq.ppat[part] && !seq.song_on) {
            b[0] = '>';
            put_i(b + 1, cue + 1);
            cv_text(x + 2, vc(&FONT_S, 1, 17), &FONT_S, b, (ui.frame & 16u) ? C_WHITE : C_GRAY);
        } else if (seq.chain_a != seq.chain_b && !seq.song_on) {
            cv_text(x + 3, vc(&FONT_XS, 1, 17), &FONT_XS, "CHN", C_AMB);
        } else if (steps_view() && steps_len() > 16) {   /* the 16 steps the keys show */
            put_i(put_s(put_i(b, ui.spage * 16 + 1), "-"), ui.spage * 16 + 16);
            cv_text(x + 4, vc(&FONT_XS, 1, 17), &FONT_XS, b, C_GRAY);
        }
    }
    {   /* following an external clock, the measured tempo wanders a little from clock to clock: the
         * display averages it over about a second, and moves only when that is half a BPM away */
        static float avg;
        static int shown;
        float t = seq_tempo(&seq);
        if (!seq.ext || avg < 1.0f)
            avg = t;
        avg += (t - avg) * 0.03f;
        if (!seq.ext || fm_fabsf(avg - (float)shown) > 0.6f)
            shown = (int)(avg + 0.5f);
        put_i(b, shown);
    }
    text_r(212, vc(&FONT_S, 1, 17), &FONT_S, b, seq.ext ? C_AMB : C_HI);
    if (seq.playing)
        play_icon(217, 4, (eng_step[TRK_DRUM] & 3) == 0 ? C_WHITE : C_HI);
    if (ui.rec)
        dot(231, 9, 4, RGB(255, 50, 50));
    else if (ui.dirty)
        dot(233, 9, 1, C_GRAY);
    cv_commit(0, 0, 0);
}

/* -------------------------------------------------------------- the views --- */
static int step_of(int col) { return ui.spage * 16 + col; }
#define GX 27
static int32_t col_x(int c) { return GX + c * 13 + (c >> 2); }   /* a pixel between beats */

#include "live_drum_overlay.inc"

#define DROW 11                                    /* drum rows: 12 of them over both bands, a gap under */
static POLY_COLD void draw_drum(int band)
{
    int k = ui.part, v, c;
    const dpart_t *d = &cur_pat()->drum[k];

    live_drum_overlay_t live = live_drum_overlay();
    uint16_t col = part_col(), on_dim = dim(col, 8);
    uint32_t lmarks = lock_marks(k == PART_909 ? T_909 : T_808, ui.sel[k], ui.spage * 16) |
                      lock_marks(T_PROB, k << 4 | ui.sel[k], ui.spage * 16);
    for (v = 0; v <= NDRUM; v++) {
        int y = v * DROW + 1 - band * BAND_H, sel = v < NDRUM && v == ui.sel[k];
        const char *nm = v < NDRUM ? engine_voice_name(k == PART_909 ? T_909 : T_808, v) : "AC";
        const uint32_t *bits = v < NDRUM ? d->hit[v] : d->accent;
        int muted = v < NDRUM && ((seq.mute | seq.vmute) & (1u << (k * NDRUM + v)));
        if (y < -DROW || y >= BAND_H)
            continue;
        int voice = v < NDRUM ? v : ui.sel[k];
        int len = ui_drum_length(cur_pat(),k,voice);
        int ph = seq.playing ? (seq.lane_enabled?seq_lane_position(&seq,k*11+voice):eng_step[TRK_DRUM+k]) : -1;
        if (sel)
            box(0, y - 1, 24, DROW, col);
        cv_text(5, vc(&FONT_XS, y - 1, DROW - 1), &FONT_XS, nm, sel ? C_BLACK : muted ? C_LINE : v < NDRUM ? C_GRAY : C_WHITE);
        for (c = 0; c < 16; c++) {
            int s=step_of(c),x=col_x(c),hit=long_drum_at(d,seq.ppat[k],k,v,s);
            if (s >= len) {
                cv_rect(x + 5, y + 3, 2, 2, C_LINE);
                continue;
            }
            if (v == NDRUM) {                          /* the accent row: white marks */
                if (hit)
                    box(x + 2, y + 1, 8, 6, C_WHITE);
                else
                    rbox(x + 2, y + 3, 8, 2, 1, C_LINE);
                continue;
            }
            box(x, y, 12, DROW - 2, hit ? (muted ? C_DIM : sel ? col : on_dim) : (s == ph ? C_DIM : C_LINE));
            /* Stored fill remains the editable base; the small amber strip is
             * this pass's accepted prefix. White is the current accepted gate. */
            int observed = s<NSTEPS && live.active && sel && live_drum_hit(&live,s);
            if (observed)
                box(x + 2, y + DROW - 4, 8, 1, C_AMB);
            if ((live.active && sel ? observed && s == live.step : hit && s == ph))
                box(x + 2, y + 2, 8, DROW - 6, C_WHITE);
            if (hit && sel && ((lmarks >> c) & 1u))      /* the step's own values (p-locks): a notch */
                cv_rect(x + 8, y + 1, 3, 3, C_BLACK);
        }
    }
}

#define ROLL_TOP 4                                 /* the 303's line: from here (both bands) ... */
#define ROLL_BOT 92                                /* ... to here; then AC, SL and the step's line */
static int note_y(int n, int lo, int hi) { return ROLL_BOT - (n - lo) * (ROLL_BOT - ROLL_TOP) / (hi - lo); }

/* the note step s sounds: a TIE holds the note of the NOTE it follows (its own is not played) */
static int held_note_of(const bpart_t *bp, int s)
{
    if(s>=NSTEPS || long_bank.length[seq.ppat[ui.part]][ui.part]){
        const int len=ui_bass_length(bidx());
        int pos=s%len;
        for(int k=0;k<len;k++){
            const bstep_t value=ui_bass_at(bp,pos);
            if(bstep_gate(&value)!=G_TIE)return value.note;
            pos=(pos+len-1)%len;
        }
        return ui_bass_at(bp,s).note;
    }
    int k;
    for (k = 0; k < bp->len && bstep_gate(&bp->step[s]) == G_TIE; k++)
        s = s ? s - 1 : bp->len - 1;
    return bp->step[s].note;
}

static POLY_COLD void draw_303(int band, int gen)
{
    int b = bidx(), c, o = band * BAND_H, n;       /* o: drawn in the screen's rows, minus the band's */
    const bpart_t *bp = &cur_pat()->bass[b];
    int ph = seq.playing ? eng_step[TRK_BASS0 + b] : -1, lo = 127, hi = 0;
    uint16_t col = part_col();
    uint32_t lmarks = gen ? 0 : lock_marks(-1, -1, ui.spage * 16);
    char t[40], *q = t;
    (void)gen;
    for(c=0;c<ui_bass_length(b);c++){
        bstep_t event=ui_bass_at(bp,c);
        if(bstep_gate(&event)==G_REST)continue;
        if(event.note<lo)lo=event.note;
        if(event.note>hi)hi=event.note;
    }
    if (lo > hi)
        lo = hi = 12 * (bp->gen.base_oct + 1) + bp->gen.root;
    lo -= 2;
    hi += 2;
    if (hi - lo < 14)
        hi = lo + 14;
    for (n = lo; n <= hi; n++)                     /* the line: pitch by height, the root's octaves ruled */
        if ((n - bp->gen.root) % 12 == 0) {
            int y = note_y(n, lo, hi) - o;
            put_note(t, n);
            cv_rect(GX, y + 2, 213, 1, C_LINE);
            cv_text(1, y - 4, &FONT_XS, t, C_DIM);
        }
    for (c = 0; c < 16; c++) {
        int s = step_of(c), x = col_x(c), g;
        const bstep_t value=ui_bass_at(bp,s),*st=&value;
        if(s>=ui_bass_length(b)) {
            cv_rect(x + 5, ROLL_BOT + 4 - o, 2, 2, C_LINE);
            continue;
        }
        g = bstep_gate(st);
        if (s == ph)
            cv_rect(x, ROLL_TOP - 4 - o, 12, ROLL_BOT - ROLL_TOP + 10, dim(col, 2));
        if (g != G_REST) {
            int hn = held_note_of(bp, s), y = note_y(hn, lo, hi) - o;
            uint16_t fc = s == ui.held_step ? C_WHITE : (st->flags & BS_ACCENT) ? col : dim(col, 9);
            box(x, y, 12, 5, fc);
            if ((lmarks >> c) & 1u)                  /* the step's own values (p-locks): a notch */
                cv_rect(x + 5, y - 3, 2, 2, C_WHITE);
            if (g == G_TIE && c > 0)                 /* a tie: one brick with the note it holds */
                cv_rect(col_x(c - 1) + 6, y, x - col_x(c - 1), 5, fc);
            if ((st->flags & BS_SLIDE) && c < 15) {
                int nx=s+1<ui_bass_length(b)?s+1:0,ny=note_y(ui_bass_at(bp,nx).note,lo,hi)-o;
                cv_line(x + 11, y + 2, x + 14, ny + 2, C_WHITE);
            }
        }
        rbox(x + 1, 101 - o, 10, 4, 2, g && (st->flags & BS_ACCENT) ? C_WHITE : C_LINE);   /* its accent, its slide */
        rbox(x + 1, 113 - o, 10, 4, 2, g && (st->flags & BS_SLIDE) ? col : C_LINE);
    }
    cv_text(3, vc(&FONT_XS, 99, 8) - o, &FONT_XS, "AC", C_GRAY);
    cv_text(3, vc(&FONT_XS, 111, 8) - o, &FONT_XS, "SL", C_GRAY);
    if (ui.held_step >= 0 || ui.rec) {   /* the step held (or being written) */
        int s = ui.held_step >= 0 ? ui.held_step : ui.wpos[b];
        const bstep_t value=ui_bass_at(bp,s),*st=&value;
        q = put_s(q, ui.held_step >= 0 ? "STEP " : "WRITE ");
        q = put_i(q, s + 1);
        q = put_s(q, "  ");
        q = put_note(q, held_note_of(bp, s) + bp->transpose - 24);
        if (bstep_gate(st) == G_TIE)
            q = put_s(q, " TIE");
        if (st->flags & BS_ACCENT)
            q = put_s(q, " ACC");
        if (st->flags & BS_SLIDE)
            put_s(q, " SLIDE");
        cv_text(4, vc(&FONT_B, 122, 16) - o, &FONT_B, t, C_WHITE);
    } else {                                           /* else the line's scale and seed */
        char t2[16];
        if(ui.view==V_GEN && cur_page()==2){
            q=put_s(q,GEN_MODE_N[ui.gen_mode[b]]);
            if(ui.gen_mode[b]==GEN_CHORD || ui.gen_mode[b]==GEN_BOTH)put_i(put_s(q," B"),ui.song_sel+1);
        }else{
            q = put_s(q, ROOT_N[bp->gen.root % 12]);
            q = put_s(q, " ");
            put_s(q, TB3PO_SCALE_NAMES[bp->gen.scale % TB3PO_NSCALES]);
        }
        put_hex(put_s(t2, "SEED "), bp->gen.seed & 0xFFFFu, 4);
#ifdef X0X_SCOPED_LOCKS_PROJECT
        if(gen){int reason=engine_generation_status((unsigned)b);if(reason)put_s(t2,reason==3?"AUTO LOCK ISSUE":reason==2?"AUTO NO NOTES":"AUTO INVALID");}
#endif
        segs(4, vc(&FONT_S, 122, 16) - o, &FONT_S, C_GRAY, 18, t, t2, 0, 0);
    }
}

#ifdef X0X_MAIN_SAMPLER_SEPARATION
static POLY_COLD void draw_break(int band)
{
    if (band == 0) cv_text(4, 18, &FONT_S, "BREAK unavailable", C_GRAY);
}
#else
static POLY_COLD void draw_break(int band)
{
    const brkpart_t *bp = &cur_pat()->brk;
    int c, ph = seq.playing ? eng_step[TRK_BRK] : -1, slice, bank, div, running;
    uint16_t col = part_col();
    uint32_t lmarks = lock_marks(-1, -1, 0);           /* (the break: its 16 steps) */
    engine_brk_state(&slice, &bank, &div, &running);
    if (!ui.outline_ok || ui.outline_slot != bp->slot_a) {
        ui.outline_ok = (uint8_t)engine_brk_outline(0, ui.outline, 232);
        ui.outline_slot = bp->slot_a;
    }
    if (band == 0) {                                   /* loop A, its 8 slices, the one sounding */
        int x;
        for (c = 0; c < 8; c++) {
            int x0 = 4 + c * 29;
            char t[2] = {(char)('1' + c), 0};
            if (running && c == slice && bank == 0)
                box(x0, 1, 28, 56, dim(col, 5));
            text_c(x0 + 14, 59, &FONT_XS, t, running && c == slice && bank == 0 ? C_WHITE : C_DIM);
        }
        for (x = 0; x < 232 && ui.outline_ok; x++) {
            int h = ui.outline[x] * 26 / 255, sl = x / 29;
            if (h)
                cv_rect(4 + x, 29 - h, 1, 2 * h, running && sl == slice && bank == 0 ? C_WHITE : col);
        }
        for (c = 1; c < 8; c++)
            cv_rect(4 + c * 29, 1, 1, 56, C_LINE);
    } else {
        const char *const *sn = engine_brk_slot_names();
        int ns = engine_brk_nslots();
        char t[40], *q = t;
        for (c = 0; c < 16; c++) {
            int x = col_x(c), on = (bp->steps >> c) & 1u;
            box(x, 2, 12, 10, on ? (c == ph ? C_WHITE : col) : (c == ph ? C_DIM : C_LINE));
            if (on && ((lmarks >> c) & 1u))            /* the step's own values (p-locks): a notch */
                cv_rect(x + 8, 3, 3, 3, C_BLACK);
            if (ui_break_slice(bp,c)) {                        /* the step's own slice */
                char d[2] = {(char)('0' + ui_break_slice(bp,c)), 0};
                text_c(x + 6, vc(&FONT_XS, 2, 10), &FONT_XS, d, on ? C_BLACK : C_GRAY);
            }
        }
        cv_text(3, 1, &FONT_XS, "ON", C_GRAY);
        {
            char ta[16], tb[16];
            put_s(put_s(ta, "A  "), sn[bp->slot_a % ns]);
            put_s(put_s(tb, "B  "), sn[bp->slot_b % ns]);
            segs(4, 18, &FONT_S, C_HI, 18, ta, tb, 0, 0);
            (void)q;
        }
        if (running) {
            q = put_s(t, bank ? "PLAYING B" : "PLAYING A");
            if (div > 1)
                put_i(put_s(q, "   RETRIG X"), div);
            cv_text(4, 36, &FONT_S, t, bank ? C_AMB : C_GRAY);
        }
    }
}

#endif

/* a part's lane on HOME: the 16 steps of the page its playhead is on (bits: those 16, from base) */
static POLY_COLD void lane(int y, int p, uint32_t bits, int ph, int len, int base)
{
    int c, muted = part_muted(p);
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    /* HOME has full part names; compact song/FX columns use PART_S. */
    cv_text(3, y, &FONT_XS, PART_N[p], muted ? C_DIM : PART_COL[p]);
#else
    cv_text(3, y, &FONT_XS, PART_S[p], muted ? C_DIM : PART_COL[p]);
#endif
    for (c = 0; c < 16 && base + c < len; c++) {
        uint16_t fc = (bits >> c & 1u) ? (muted ? C_DIM : PART_COL[p]) : C_LINE;
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
        int x=46+c*12+(c>>2);
        box(x, y + 2, 10, 9, fc);
        if (seq.playing && (ph & 15) == c)
            rbox(x + 2, y + 12, 6, 2, 1, C_WHITE);
#else
        box(col_x(c), y + 2, 12, 9, fc);
        if (seq.playing && (ph & 15) == c)
            rbox(col_x(c) + 2, y + 12, 8, 2, 1, C_WHITE);
#endif
    }
}

static POLY_COLD void draw_home(int band)
{
    int p, c;
    if (band == 0) {                                   /* the 16 patterns; in each, a bar per part playing it */
        int cue = seq_cue_of(&seq, PART_909), c0 = ui.pbank * 16;
        for (c = c0; c < c0 + 16; c++) {
            int x = 4 + (c - c0) * 14 + (c - c0 >= 8 ? 4 : 0);
            int in_chain = seq.chain_a != seq.chain_b &&
                           c >= (seq.chain_a < seq.chain_b ? seq.chain_a : seq.chain_b) &&
                           c <= (seq.chain_a < seq.chain_b ? seq.chain_b : seq.chain_a);
            box(x, 3, 12, 18, pattern_used(&proj.pat[c]) ? C_DIM : C_LINE);
            for (p = 0; p < UI_PARTS; p++) {               /* a line per part with notes here: bright where it */
                int used = part_used(&proj.pat[c], p);   /* plays now; a part playing it empty, a faint one */
                if (used || seq.ppat[p] == c)
                    rbox(x + 2, 5 + p * 3, 8, 2, 1, seq.ppat[p] == c ? (used ? PART_COL[p] : dim(PART_COL[p], 4))
                                                                     : dim(PART_COL[p], 7));
            }
            if (c == cue && c != seq.ppat[PART_909] && (ui.frame & 16u))
                frame(x - 1, 2, 14, 20, C_WHITE);
            if (in_chain)
                cv_rect(x, 30, 12, 2, C_AMB);
            if ((c & 3) == 0) {                         /* every fourth: its number (and so the bank) */
                char t[4];
                put_i(t, c + 1);
                cv_text(x + 1, 21, &FONT_XS, t, ui.pbank ? C_AMB : C_GRAY);
            }
        }
        for (p = 0; p < 2; p++) {
            const dpart_t *d = &pat_of(p)->drum[p];
            uint32_t bits = 0;
            int v, base = seq.playing ? (eng_step[TRK_DRUM + p] & ~15) : 0;
            for (v = 0; v < NDRUM; v++)
                bits |= d->hit[v][base >> 5] >> (base & 31);
            lane(32 + p * 16, p, bits & 0xFFFFu, eng_step[TRK_DRUM + p], ui_drum_length(pat_of(p),p,0), base);
        }
    } else {
        for (p = 2; p < UI_PARTS; p++) {
            uint32_t bits = 0;
            int s;
            if (p < PART_BRK) {
                const bpart_t *bp = &pat_of(p)->bass[p - NKIT];
                int base = seq.playing ? (eng_step[TRK_BASS0 + p - NKIT] & ~15) : 0;
                for (s = 0; s < 16; s++)
                    if (bstep_gate(&bp->step[base + s]) != G_REST)
                        bits |= 1u << s;
                lane((p - 2) * 16 + 1, p, bits, eng_step[TRK_BASS0 + p - NKIT], bp->len, base);
            } else {
                lane((p - 2) * 16 + 1, p, pat_of(p)->brk.steps, eng_step[TRK_BRK], 16, 0);
            }
        }
    }
}

/* SONG: a table of bars, twelve rows across the two bands (the first is the heading) */
static POLY_COLD void draw_song(int band)
{
    const song_t *sg = song();
    int r, p, top = ui.song_sel > 5 ? ui.song_sel - 5 : 0;
    for (r = 0; r < 6; r++) {
        int row = band * 6 + r, y = r * 11, k = top + row - 1;
        char t[8];
        if (row == 0) {                                /* the heading */
            cv_text(4, vc(&FONT_XS, y, 11), &FONT_XS, "BLOCK", C_GRAY);
            for (p = 0; p < UI_PARTS; p++)
                text_c(58 + p * 36, vc(&FONT_XS, y, 11), &FONT_XS, PART_S[p], PART_COL[p]);
            continue;
        }
        if (k > sg->len || k >= NSONG)
            break;
        if (k == ui.song_sel)
            box(0, y, 236, 11, C_LINE);
        put_i(t, k + 1);
        cv_text(4, vc(&FONT_XS, y, 11), &FONT_XS, t, k == ui.song_sel ? C_WHITE : C_GRAY);
        if (seq.song_on && seq.playing && k == seq.song_pos)
            play_icon(26, y + 1, seq.song_rec ? RGB(255, 80, 70) : C_WHITE);
        if(arrangement_panel_locked() && seq.playing && k==seq.arrangement.queued)
            cv_text(36,vc(&FONT_XS,y,11),&FONT_XS,"Q",C_WHITE);
        if (k == sg->len) {                            /* one past the end: where the song grows */
            cv_text(50, vc(&FONT_XS, y, 11), &FONT_XS, k ? "END" :
                    arrangement_panel_locked() ? "EMPTY: USE PATTERN KNOBS" : "EMPTY: WHITE KEYS ADD BARS", C_DIM);
            continue;
        }
        for (p = 0; p < UI_PARTS; p++) {
            int muted = sg->bar[k].mute >> p & 1u;
            t[0] = 'P';
            put_i(t + 1, sg->bar[k].pat[p] + 1);
            text_c(58 + p * 36, vc(&FONT_XS, y, 11), &FONT_XS, muted ? "-" : t, muted ? C_DIM : PART_COL[p]);
        }
        int repeats=arrangement_panel_locked()?(int)ARR_BARS(&sg->bar[k],proj.variant.arrangement.degree[k]):SONG_REP(&sg->bar[k]);
        if (repeats > 1) {               /* a bar played more than once: x2 .. x8 */
            t[0] = 'x';
            put_i(t + 1, repeats);
            text_r(238, vc(&FONT_XS, y, 11), &FONT_XS, t, C_WHITE);
        }
    }
}

static POLY_COLD void draw_fx(int band)
{
    int p;
    if (band == 0) {                                   /* five parts x reverb / delay */
        cv_text(52, 0, &FONT_XS, "REVERB", C_GRAY);
        cv_text(148, 0, &FONT_XS, "DELAY", C_GRAY);
        for (p = 0; p < UI_PARTS; p++) {
            int y = 14 + p * 11, rv = proj.sound.v[T_MIX][p][1], dl = proj.sound.v[T_MIX][p][2];
            cv_text(3, y - 2, &FONT_XS, PART_S[p], PART_COL[p]);
            rbox(52, y + 2, 88, 6, 3, C_LINE);
            if (rv)
                rbox(52, y + 2, 6 + rv * 82 / 127, 6, 3, PART_COL[p]);
            rbox(148, y + 2, 88, 6, 3, C_LINE);
            if (dl)
                rbox(148, y + 2, 6 + dl * 82 / 127, 6, 3, PART_COL[p]);
        }
    } else {
        char a[16], u[8], t[40], *q;
        pref_value(PR(R_ENG, T_FX, 0, FX_DL_TIME), a, u);
        q = put_s(put_s(t, "DELAY "), a);
        pref_value(PR(R_ENG, T_FX, 0, FX_DL_TYPE), a, u);
        put_s(put_s(q, "  "), a);
        cv_text(4, 4, &FONT_B, t, C_HI);
        {
            char t2[20];
            put_s(put_i(put_s(t, "FEEDBACK "), proj.sound.v[T_FX][0][FX_DL_FDBK] * 100 / 127), "%");
            put_i(put_s(t2, "REVERB "), proj.sound.v[T_FX][0][FX_RV_DECAY] * 100 / 127);
            segs(4, 24, &FONT_S, C_GRAY, 18, t, t2, 0, 0);
            (void)q;
        }
    }
}

/* MIX, a drum machine's page: its eleven tracks' levels (and pans), the selected one lit */
static POLY_COLD void draw_drum_mix(int band, int k)
{
    int t = k ? T_808 : T_909, v, o = band * BAND_H;
    uint16_t col = PART_COL[k];
    for (v = 0; v < NDRUM; v++) {
        int x = 4 + v * 21, sel = v == ui.sel[k];
        pref_t lv = find_ref(t, v, "Level"), pn = find_ref(t, v, "Pan");
        int l = P_KIND(lv) ? proj.sound.v[t][v][P_C(lv)] : 0, pa = P_KIND(pn) ? proj.sound.v[t][v][P_C(pn)] : 64;
        int muted = (seq.mute | seq.vmute) & (1u << (k * NDRUM + v)), fh = 96, f = l * fh / 127;
        if (sel)
            box(x, 0 - o, 19, 134, dim(col, 3));
        rbox(x + 7, 4 - o, 5, fh, 2, C_LINE);
        if (f)                                        /* the level, dim; a hit lights it up to the level */
            rbox(x + 7, 4 + fh - f - o, 5, f, 2, muted ? C_DIM : dim(col, sel ? 6 : 4));
        {
            int hf = f * eng_hit[k][v] / 255;
            if (hf > 1 && !muted)
                rbox(x + 7, 4 + fh - hf - o, 5, hf, 2, sel ? C_WHITE : col);
        }
        text_c(x + 10, vc(&FONT_XS, 104, 12) - o, &FONT_XS, engine_voice_name(t, v), sel ? C_WHITE : muted ? C_LINE : C_GRAY);
        rbox(x + 3, 123 - o, 13, 3, 1, C_LINE);          /* the pan, a mark from the middle */
        rbox(x + 3 + (pa * 10) / 127, 121 - o, 3, 7, 1, sel ? C_WHITE : C_GRAY);
    }
}

#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
static POLY_COLD void draw_constraints(int band){
 if(!band){cv_text(8,6,&FONT_B,"PAD LIMITS",C_HI);cv_text(8,31,&FONT_S,"EXTERNAL CHORD OUTPUT",C_DIM);cv_text(8,52,&FONT_S,"303 ENGINES STAY MONO",C_DIM);}
 else{cv_text(8,4,&FONT_B,pg.title[cur_page()],C_HI);
 const char *line=cur_page()>=3?"LOCKS FOR GENERATED SETTINGS":cur_page()==2?"BYTE 1 HIGH TO BYTE 4 LOW":cur_page()==1?"CAPTURED MIDI OWNERSHIP":"STOP / DRAIN MIDI TO EDIT";
 cv_text(8,28,&FONT_XS,line,C_DIM);
 if(cur_page()==2){uint32_t seed;char text[16];engine_pad_constraint_field(6,&seed);put_hex(put_s(text,"0x"),seed,8);cv_text(8,49,&FONT_S,text,C_HI);}
 else cv_text(8,49,&FONT_S,cur_page()>=3?"MANUAL EDITS STILL ALLOWED":"ENV + KNOB: RESET FIELD",C_DIM);}
}
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
static POLY_COLD void draw_scoped_locks(int band){
 char text[32];
 if(!band){cv_text(8,5,&FONT_B,"303 NOTE LOCKS",C_HI);char *q=put_i(put_s(text,"P"),lock_target[0]+1);q=put_i(put_s(q,"  SYNTH "),lock_target[1]+1);put_i(put_s(q,"  B"),lock_target[2]+1);cv_text(8,31,&FONT_S,text,C_GRAY);cv_text(8,53,&FONT_XS,"NOTES AND SELECTED SEED",C_DIM);}
 else{cv_text(8,4,&FONT_B,pg.title[cur_page()],C_HI);
 if(cur_page()==0){cv_text(8,29,&FONT_XS,"BLOCK IS EXPLICIT ROLL CONTEXT",C_DIM);cv_text(8,50,&FONT_XS,"AUTO USES ONLY AN ACTIVE BLOCK",C_DIM);}
 else if(cur_page()==1){char *q=put_i(put_s(text,"NODE "),(int)sl_ui_node());put_i(put_s(q,"  LOCAL "),sl_ui_value(17));cv_text(8,29,&FONT_S,text,C_GRAY);cv_text(8,51,&FONT_XS,"KEY/SCALE IS GLOBAL",C_DIM);}
 else if(cur_page()==2){cv_text(8,29,&FONT_S,"ONLY NOTE PITCH IS LOCKED",C_DIM);cv_text(8,51,&FONT_XS,"EFFECTIVE INCLUDES ANCESTORS",C_DIM);}
 else if(cur_page()==3){cv_text(8,29,&FONT_S,"ANCESTORS CANNOT BE CLEARED",C_DIM);cv_text(8,51,&FONT_XS,"MANUAL NOTE EDITS STILL ALLOWED",C_DIM);}
 else{int origin=engine_generation_origin(lock_target[1]),reason=engine_generation_status(lock_target[1]);const char *line=origin==255?"NO AUTOMATIC RESULT YET":reason==3?"LOCKED NOTE CONFLICT":reason==2?"NO LEGAL AUTO NOTES":reason==1?"INVALID AUTO CONTEXT":"LAST RESULT FOR THIS SYNTH";cv_text(8,29,&FONT_S,line,C_DIM);cv_text(8,51,&FONT_XS,"ORIGIN MAY DIFFER FROM ACTIVE P",C_DIM);}}
}
#endif
static POLY_COLD void draw_modulation(int band){
 if(!is_303()){if(!band)cv_text(8,20,&FONT_B,"PICK SYNTH 1 OR 2",C_HI);return;}
 unsigned p=(unsigned)bidx();uint32_t w[7];engine_modulation_status(p,w);
 if(!band){
  cv_text(8,6,&FONT_B,"MODULATION",part_col());
  cv_text(8,31,&FONT_S,engine_modulation_field(p,0)?"ON":"OFF",C_HI);
  cv_text(56,31,&FONT_S,engine_synth_get(p,0)?"PHASE":"CLASSIC 303",C_DIM);
  cv_text(8,52,&FONT_S,"STOP / RELEASE TO EDIT",C_DIM);
 }else{
  cv_text(8,4,&FONT_B,pg.title[cur_page()],C_HI);
  if(cur_page()>=10){unsigned length=(unsigned)engine_modulation_field(p,20),first=(unsigned)(cur_page()-10)*4u;
   for(unsigned i=0;i<32;i++){int h=engine_modulation_field(p,26+i)*24/127;uint16_t color=i>=length?C_LINE:i>=first&&i<first+4?part_col():C_DIM;cv_rect(8+(int)i*7,54-h,5,h?h:1,color);}
  }else{cv_text(8,28,&FONT_S,w[0]==w[1]?"CONFIG INITIALIZED":"CONFIG WAITING",C_DIM);cv_text(8,49,&FONT_S,"ENV + KNOB: RESET FIELD",C_DIM);}
 }
}
#endif
static POLY_COLD void draw_mix(int band)
{
    int p;
    if (drum_mix_page() >= 0) {
        draw_drum_mix(band, drum_mix_page());
        return;
    }
    if (band == 0 && cur_page() == pg.n - 1) {         /* MASTER: the level over the last moments, not */
        static uint8_t hist[98];                       /* the parts (it shows the pump and the comp) */
        static uint8_t hw;
        int x, pk = 0;
        for (p = 0; p < UI_PARTS; p++)
            pk = eng_peak[p] > pk ? eng_peak[p] : pk;
        hist[hw++ % 98u] = (uint8_t)(pk * 62 / 32768);
        for (x = 0; x < 98; x++) {
            int h = hist[(hw + (unsigned)x) % 98u];
            cv_rect(4 + x * 2, 66 - h, 2, h + 1, part_col());
        }
    }
    if (band == 0 && cur_page() != pg.n - 1) {         /* channel strips */
        for (p = 0; p < UI_PARTS; p++) {
            int x = 6 + p * 38, lvl = proj.sound.v[T_MIX][p][0], pk = eng_peak[p] * 64 / 32768;
            if (cur_page() == 0 && p == ui.mixsel)       /* PARTS: the part the knobs set */
                box(x - 2, 0, 30, BAND_H, dim(PART_COL[p], 3));
            rbox(x + 10, 4, 6, 64, 3, C_LINE);
            if (pk > 1)
                rbox(x + 10, 68 - pk, 6, pk, 3, part_muted(p) ? C_DIM : PART_COL[p]);
            rbox(x + 4, 67 - lvl * 64 / 127, 18, 3, 1, C_WHITE);
        }
    }
    if (band == 0) {                                   /* the master's gain reduction */
        {
            int gr = (int)(engine_gr_db() * 64.0f / 24.0f);
            gr = gr > 64 ? 64 : gr;
            rbox(206, 4, 8, 64, 4, C_LINE);
            if (gr > 1)
                rbox(206, 4, 8, gr, 4, RGB(255, 80, 60));
            cv_text(218, 2, &FONT_XS, "GR", C_GRAY);
        }
    } else {
        char t[24], a[12], u[8], *q;
        for (p = 0; p < UI_PARTS && cur_page() != pg.n - 1; p++)   /* the strips' names (not on MASTER) */
            text_c(6 + p * 38 + 13, 0, &FONT_XS, PART_S[p], part_muted(p) ? C_LINE : PART_COL[p]);
        if ((int)(engine_gr_db() + 0.5f))
            put_s(put_i(put_s(t, "COMP -"), (int)(engine_gr_db() + 0.5f)), "dB");
        else
            put_s(t, "COMP 0dB");
        cv_text(4, 20, &FONT_B, t, engine_gr_db() > 0.5f ? RGB(255, 110, 90) : C_GRAY);
        pref_value(PR(R_ENG, T_MST, 0, MST_PUMP), a, u);
        q = put_s(put_s(t, "PUMP "), a);
        put_s(q, u);
        cv_text(124, 20, &FONT_B, t, proj.sound.v[T_MST][0][MST_PUMP] ? C_HI : C_GRAY);
        put_s(put_i(a, (int)plat_cpu_pct()), "%");
        cv_text(4, 50, &FONT_XS, "AUDIO LOAD", C_DIM);
        cv_text(70, 50, &FONT_XS, a, plat_cpu_pct() > 85u ? RGB(255, 60, 60) : C_GRAY);
        if (engine_guard_active())                    /* the overload guard is saving the CPU */
            cv_text(100, 50, &FONT_XS, "GUARD", C_AMB);
    }
}

/* PERF: the live window, or the test's progress and table */
static char *put_pct10(char *q, int v)                /* 123 -> "12.3%" */
{
    q = put_i(q, v / 10);
    *q++ = '.';
    q = put_i(q, v % 10);
    return put_s(q, "%");
}
static POLY_COLD void draw_perf(int band)
{
    static const char *const SN[ENG_PROF_N] = {"PS-909", "PS-808", "303A", "303B", "BREAK", "FX", "MASTER", "SEQ"};
    char t[40], *q;
    int k;
    if (band == 0) {
        q = put_s(t, "CLOCK ");
        if (perf.mhz10) {
            q = put_i(q, perf.mhz10 / 10);
            put_s(q, " MHz");
        } else
            put_s(q, plat_cycles_cpu() ? "..." : "? (NO CYCLE COUNTER)");
        cv_text(4, 2, &FONT_B, t, C_WHITE);
        q = put_i(t, plat_sysvdd_mv() / 1000);        /* SYSVDD / VDC14 as X0X set them (fm1_sys.h), under the cores */
        *q++ = '.';
        q = put_i(q, plat_sysvdd_mv() / 10 % 100);
        q = put_i(put_s(q, " / "), plat_vdc14_mv() / 1000);
        *q++ = '.';
        q = put_i(q, plat_vdc14_mv() / 10 % 100);
        put_s(q, "V");
        text_r(236, 14, &FONT_XS, t, C_DIM);
        if (plat_cpu2_on())                           /* the cores: one after the second gave up (fm1-x0x#10) */
            text_r(236, 4, &FONT_XS, "2 CORES", C_GRAY);
        else {
            q = put_s(t, "1 CORE");
            if (plat_cpu2_gave_up() == 1)
                put_i(put_s(q, ": BAD READS "), (int)plat_cpu2_bad());
            else if (plat_cpu2_gave_up() == 2)
                put_s(q, ": 2ND TIMED OUT");
            else if (plat_cpu2_gave_up() == 3)
                put_s(q, " TILL POWER-OFF");
            else if (proj.set.one_core)
                put_s(q, " (GLO)");
            text_r(236, 4, &FONT_XS, t, plat_cpu2_gave_up() ? RGB(255, 80, 60) : C_GRAY);
        }
        if (perf.test >= 0) {
            int done = perf.phase == 4;
            q = put_s(t, done ? "PERF TEST DONE" : "PERF TEST ");
            if (!done) {
                q = put_i(q, perf.test + 1);
                q = put_s(q, "/3  ");
                put_s(q, PT_N[perf.test < 3 ? perf.test : 2]);
            }
            cv_text(4, 24, &FONT_S, t, done ? C_HI : C_AMB);
            if (!done)
                cv_text(4, 46, &FONT_XS, "HOME OR PLAY: STOP", C_DIM);
            else
                cv_text(4, 46, &FONT_XS, "SHARE OF THE CPU (PEAK)  CYCLES / SAMPLE", C_DIM);
            return;
        }
        q = put_s(t, "LOAD ");
        q = put_i(q, perf.load);
        q = put_s(q, "%  PEAK ");
        q = put_i(q, perf.peak);
        q = put_s(q, "%  DROPOUTS ");
        put_i(q, (int)plat_xruns());
        cv_text(4, 24, &FONT_S, t, C_HI);
        if (perf.stalls_on) {
            q = put_s(t, "STALLS  FETCH ");
            q = put_i(q, perf.stall[0]);
            q = put_s(q, "%  READ ");
            q = put_i(q, perf.stall[1]);
            q = put_s(q, "%  WRITE ");
            put_s(put_i(q, perf.stall[2]), "%");
        } else
            put_s(t, "STALLS OFF (KNOB 1)");
        cv_text(4, 46, &FONT_XS, t, perf.stalls_on ? C_GRAY : C_DIM);
        if (!perf.stalls_on && plat_irq_stack_size()) {   /* the interrupts' 8 KiB: the deepest so far */
            q = put_s(t, "IRQ STACK ");
            q = put_i(q, (int)plat_irq_stack_used());
            q = put_s(q, " / ");
            put_s(put_i(q, (int)plat_irq_stack_size()), " B");
            text_r(236, 46, &FONT_XS, t, plat_irq_stack_used() * 4u > plat_irq_stack_size() * 3u ? RGB(255, 80, 60) : C_GRAY);
        }
        return;
    }
    if (perf.test >= 0) {                             /* the table, so far */
        for (k = 0; k < 3; k++) {
            int y = k * 14 + 2;
            cv_text(4, y, &FONT_S, PT_N[k], perf.test == k && perf.phase != 4 ? C_AMB : C_GRAY);
            if (!perf.res_load[k])
                continue;
            q = put_pct10(t, perf.res_load[k]);
            q = put_s(q, " (");
            q = put_i(q, perf.res_peak[k]);
            put_s(q, "%)");
            cv_text(112, y, &FONT_S, t, C_WHITE);
            if (perf.res_cps[k]) {
                put_i(t, perf.res_cps[k]);
                text_r(236, y, &FONT_S, t, C_HI);
            }
        }
        if (perf.phase == 4)
            cv_text(4, 50, &FONT_XS, "SEL: RUN IT AGAIN", C_DIM);
        if (plat_irq_stack_size()) {                 /* the interrupts' stack, the deepest so far (after the test too) */
            q = put_s(t, "IRQ STACK ");
            q = put_i(q, (int)plat_irq_stack_used());
            q = put_s(q, " / ");
            put_s(put_i(q, (int)plat_irq_stack_size()), " B");
            text_r(236, 50, &FONT_XS, t, plat_irq_stack_used() * 4u > plat_irq_stack_size() * 3u ? RGB(255, 80, 60) : C_GRAY);
        }
        return;
    }
    for (k = 0; k < ENG_PROF_N; k++) {                /* each stage's share of the CPU */
#ifdef X0X_SYNTH_DRUM_FIRMWARE
        if(k==4)continue; /* Reserved legacy profiler slot has no active part. */
        int visible=k-(k>4);
#else
        int visible=k;
#endif
        int x = (visible & 1) * 118 + 4, y = (visible >> 1) * 12;
        cv_text(x, y, &FONT_XS, SN[k], C_GRAY);
        put_pct10(t, perf.stage[k]);
        text_r(x + 108, y, &FONT_XS, t, C_WHITE);
    }
    {
        uint32_t c[5];
        if (plat_last_crash(c)) {                     /* a crash since power-on: its red screen's numbers, to photograph */
            q = put_hex(put_s(t, "CRASH  PC "), c[1], 8);
            put_hex(put_s(q, "  RA "), c[4], 8);
            cv_text(4, 46, &FONT_XS, t, RGB(255, 80, 60));
            q = put_hex(put_s(t, "EMU "), c[2], 8);
            put_hex(put_s(q, "  DBG "), c[3], 8);
            cv_text(4, 56, &FONT_XS, t, RGB(255, 80, 60));
        } else {
            if (perf.cps) {
                q = put_s(t, "RENDER ");
                q = put_i(q, perf.cps);
                put_s(q, " CYCLES / SAMPLE");
                cv_text(4, 44, &FONT_XS, t, C_GRAY);
            }
            cv_text(4, 55, &FONT_XS, "SEL: RUN PERF TEST", C_DIM);
        }
    }
    q = put_s(t, engine_guard_active() ? "GUARD ON  " : "GUARD ");   /* the overload guard: engaged, times */
    put_s(put_i(q, (int)eng_guard_count), "x");
    text_r(236, 55, &FONT_XS, t, engine_guard_active() ? C_AMB : C_DIM);
}

/* the readout: the knob being turned, large, across the bottom band */
/* the readout's knob (ui.touched) and its name: TEMPO, a track's own "BD  TUNE", the pattern's "P3  LENGTH" */
static const char *readout_name(pref_t *rp)
{
    static char t[24];
    const char *nm;
    pref_t r;
    if (ui.touched == 4) {
        *rp = PR(R_TEMPO, 0, 0, 0);
        return "TEMPO";
    }
    r = *rp = pg.r[cur_page()][ui.touched];
    nm = caps_of(pref_name(r));
    if (track_page()) {
        put_s(put_s(put_s(t, engine_voice_name(ui.part == PART_909 ? T_909 : T_808, ui.sel[ui.part])), "  "), nm);
        nm = t;
    } else if (in_pattern(r)) {                          /* (it changes with the pattern) */
        int pp = P_KIND(r) == R_DLEN || P_KIND(r) == R_DRATE ? P_A(r) : P_KIND(r) >= R_BLEN && P_KIND(r) <= R_BTRANS ? NKIT + P_A(r)
                 : P_KIND(r) == R_SWING ? PART_909 : part_view() ? ui.part : PART_909;
        put_s(put_s(put_i(put_s(t, "P"), seq.ppat[pp] + 1), "  "), nm);
        nm = t;
    }
    return nm;
}

static POLY_COLD void draw_readout(void)
{
    char num[16], unit[8];
    pref_t r;
    int32_t w, x;
    const char *nm = readout_name(&r);
    pref_value(r, num, unit);
    {   /* one row: the name on the left, the value (+ unit) on the right, both on the box's middle */
        const int32_t bx = 8, by = 14, bw = 224, bh = 50;
        const felucca_font_t *vf = &FONT_L;           /* the big face has numbers only: a name in the next size */
        int32_t ly, uw = unit[0] ? tw(&FONT_S, unit) + 3 : 0;
        const char *q;
        for (q = num; *q; q++)
            if ((uint8_t)*q > '9')
                vf = &FONT_M;
        ly = vc(vf, by, bh);
        box(bx, by, bw, bh, C_BLACK);
        frame(bx, by, bw, bh, part_col());
        cv_text(bx + 12, vc(&FONT_B, by, bh), &FONT_B, nm, C_GRAY);
        w = tw(vf, num);
        x = bx + bw - 12 - uw - w;
        cv_text(x, ly, vf, num, C_WHITE);
        if (unit[0])
            cv_text(bx + bw - 12 - uw + 3, base_y(vf, ly, &FONT_S), &FONT_S, unit, C_GRAY);
    }
}

/* a list over the main area: six rows of 24 px */
static POLY_COLD void draw_list(int band)
{
    int i;
    for (i = 0; i < 3; i++) {
        int row = ui.list_top + band * 3 + i, y = i * 23, sel = row == ui.list_sel;
        pref_t r;
        char num[16], unit[8];
        const x0x_param_t *d;
        if (row >= ui.list_n)
            break;
        r = list_rows[row];
        if (P_KIND(r) == R_HDR) {                         /* a section: whose values follow */
            char t[28];
            hdr_name(P_A(r), t);
            cv_text(8, vc(&FONT_XS, y + 4, 16), &FONT_XS, t, C_AMB);
            cv_rect(8, y + 19, 220, 1, C_LINE);
            continue;
        }
        d = pref_desc(r);
        if (sel)
            box(0, y + 1, 232, 21, dim(part_col(), 6));
        cv_text(8, vc(sel ? &FONT_B : &FONT_S, y + 1, 18), sel ? &FONT_B : &FONT_S, caps_of(pref_name(r)), sel ? C_WHITE : C_GRAY);
        if (P_KIND(r) == R_ACT) {                         /* an action: the return arrow */
            uint16_t ac = sel ? C_WHITE : C_DIM;
            cv_rect(212, y + 12, 12, 2, ac);
            cv_rect(222, y + 6, 2, 7, ac);
            cv_line(212, y + 13, 216, y + 9, ac);
            cv_line(212, y + 13, 216, y + 17, ac);
            continue;
        }
        pref_value(r, num, unit);
        {
            const felucca_font_t *nf = sel ? &FONT_B : &FONT_S;
            int32_t ny = vc(nf, y + 1, 18), ux = 226 - tw(&FONT_XS, unit);
            cv_text(ux, base_y(nf, ny, &FONT_XS), &FONT_XS, unit, C_GRAY);
            text_r(unit[0] ? ux - 2 : 226, ny, nf, num, sel ? C_WHITE : C_HI);
        }
        if (d && !xp_has_names(d) && xp_max(d) >= 24) {          /* a continuous value: its bar */
            int v = pref_get(r);
            rbox(108, y + 18, 70, 3, 1, C_LINE);
            if (v)
                rbox(108, y + 18, 3 + v * 67 / xp_max(d), 3, 1, sel ? part_col() : C_DIM);
        }
    }
    if (ui.list_n > 6) {                               /* the scrollbar */
        int h = 2 * BAND_H * 6 / ui.list_n, y = 2 * BAND_H * ui.list_top / ui.list_n - band * BAND_H;
        rbox(235, 0, 3, BAND_H, 1, C_LINE);
        rbox(235, y, 3, h, 1, C_HI);
    }
}

static POLY_COLD void draw_ask(int band)
{
    uint16_t red = RGB(255, 80, 60);
    if (band == 0) {
        frame(6, 10, 228, 62, red);
        cv_rect(7, 71, 226, 1, C_BLACK);
        text_c(120, 24, &FONT_B, ui.ask_q[0], C_WHITE);
        text_c(120, 46, &FONT_S, ui.ask_q[1], C_GRAY);
    } else {
        cv_rect(6, 0, 1, 44, red);
        cv_rect(233, 0, 1, 44, red);
        cv_rect(7, 44, 226, 1, red);
        box(22, 10, 92, 24, red);
        text_c(68, vc(&FONT_B, 10, 24), &FONT_B, "SEL  YES", C_BLACK);
        frame(126, 10, 92, 24, C_GRAY);
        text_c(172, vc(&FONT_B, 10, 24), &FONT_B, "HOME  NO", C_GRAY);
    }
}

static POLY_COLD void draw_help(int band)
{
    HELP_LINE_STORAGE(l);
    int n = help_lines(ui.help - 1, l), k;
    uint16_t c = part_col();
    if (band == 0) {
        box(6, 4, 228, 24, c);
        text_c(120, vc(&FONT_B, 4, 24), &FONT_B, BTN_LABEL[ui.help - 1], C_BLACK);
    }
    for (k = 0; k < n; k++) {                            /* evenly spaced; a line across the bands in both */
        int32_t y = (n > 6 ? 33 : 34) + k * (n > 6 ? 15 : 18) - band * BAND_H;
        if (y > -18 && y < BAND_H)
            text_c(120, y, &FONT_XS, l[k], C_WHITE);
    }
}

#ifdef X0X_HOST
/* every card, on every kind of screen, fits the screen: 1 = yes (prints the first that does not) */
static POLY_COLD int help_fits(void)
{
    static const uint8_t views[] = {V_PART, V_SEQ, V_HOME, V_SONG, V_GEN, V_FX, V_MIX};
    HELP_LINE_STORAGE(l);
    ui_t keep = ui;
    uint8_t keep_any = any_button;
    int b, p, v, kb, n, k, ok = 1;
    for (v = 0; v < (int)sizeof views; v++)
        for (p = 0; p < UI_PARTS; p++)
            for (kb = 0; kb < 2; kb++)
                for (b = 0; b < NB; b++) {
                    ui.view = views[v];
                    ui.part = (uint8_t)p;
                    ui.rec = (uint8_t)kb;
                    {
                        FOOTER_STORAGE(fa,fb,fc);
                        int32_t w;
                        ui.overlay = (uint8_t)(b % 3);           /* none, a list, a question */
                        ui.gen_stale[0] = (uint8_t)(b & 1);
                        ui.rec = (uint8_t)(b & 2);
                        any_button = (uint8_t)(b != 0);
                        FOOTER_TEXT(fa,fb,fc);
                        w = 4 + tw(&FONT_T, fa) + (fb ? FOOT_GAP + tw(&FONT_T, fb) : 0) + (fc ? FOOT_GAP + tw(&FONT_T, fc) : 0);
                        if (w > 236) {
                            if (ok)
                                printf("footer too wide: \"%s / %s / %s\" (%d px)\n", fa, fb ? fb : "", fc ? fc : "", (int)w);
                            ok = 0;
                        }
                    }
                    n = help_lines(b, l);
                    if (n < 1 || n > HELP_LINES)
                        ok = 0;
                    for (k = 0; k < n; k++)
                        if (tw(&FONT_XS, l[k]) > 224) {
                            if (ok)
                                printf("help card too wide: %s: \"%s\" (%d px)\n", BTN_LABEL[b], l[k], (int)tw(&FONT_XS, l[k]));
                            ok = 0;
                        }
                }
    ui = keep;
    any_button = keep_any;
    return ok;
}
#endif

/* the footer: one line at the bottom of the main area, what the keys do on this screen (until the
 * first button, how to find out what any of them does) */
#ifndef X0X_HELP_TEXT_PACK
static POLY_COLD uint16_t footer_text(const char **a, const char **b, const char **c)
{
#ifdef X0X_EUCLIDEAN_LIVE_UI
    if(euclidean_page()&&seq.playing&&ui.overlay==O_NONE){euclidean_live_ui_footer(a,b,c);return part_col();}
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(ui.view==V_REVIEW&&ui.overlay==O_NONE&&!ui.help){*a="SEL: REVIEW LIST";*b="HOME: BACK";*c="KEYS OFF";return C_DIM;}
#endif
#ifdef X0X_MODULATION_PROJECT
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(ui.view==V_RLOCK&&ui.overlay==O_NONE&&!ui.help){*a="SEL: LIST";*b="ENV: RESET";*c="KEYS OFF";return C_DIM;}
#endif
    if(ui.view==V_CNST&&ui.overlay==O_NONE&&!ui.help){*a="SEL: LIST";*b="ENV: RESET";*c="KEYS OFF";return C_DIM;}
#endif
    if(ui.view==V_MOD&&ui.overlay==O_NONE&&!ui.help){*a="SEL: LIST";*b="ENV: RESET";*c="KEYS OFF";return C_DIM;}
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(le_ui_page()&&ui.overlay==O_NONE&&!ui.help){*a="LIVE: USE KNOBS";*b=ui.view==V_GEN?"ARP: NEXT PAGE":"SEQ: NEXT PAGE";*c="BASE STEPS KEPT";return C_DIM;}
#endif
    *a = *b = *c = 0;
    if (!any_button) {
        *a = "HOLD ANY BUTTON: WHAT IT DOES";
        return C_GRAY;
    }
    if (ui.overlay == O_ASK) {
        *a = "SEL: YES";
        *b = "HOME: NO";
    } else if (ui.overlay == O_LIST) {
        *a = "SELECT: MOVE";
        *b = "ALGO: CHANGE";
        *c = "HOME: BACK";
    } else if (ui.view == V_HOME) {
        *a = "WHITE: PATTERN";
        *b = "TWO: CHAIN";
        *c = "BLACK: MUTE";
    } else if (ui.view == V_SONG) {
        *a = "WHITE: THE BAR'S PATTERN";
        *b = "BLACK: MUTE";
    } else if (ui.view == V_MIX && cur_page() == 0) {
        *a = "BLACK 1-5: PART";
        *b = "HOME+BLK: MUTE";
    } else if (drum_mix_page() >= 0) {
        *a = "BLACK: TRACK";
        *b = "HOME+BLK: MUTE";
    } else if (ui.view == V_FX || ui.view == V_MIX) {
        *a = "AGAIN: NEXT PAGE";
        *b = "SEL: ALL AS A LIST";
    } else if (ui.view == V_GEN) {
#ifdef X0X_EUCLIDEAN_PROJECT
        if(euclidean_page()){*a="OCT: APPLY";*b="SEL: CONFIRM";*c="STOP TO CHANGE";return part_col();}
#endif
        if(capture_page()){*a="OCT+: FREEZE";*b="OCT-: STORE";*c="STOP TO STORE";return part_col();}
        if((is_drum() && cur_page() && cur_page()!=4) || (is_303() && cur_page()>=3)){*a="OCT+: ARM";*b="OCT-: OFF";*c="STOP TO CHANGE";return part_col();}
        if(is_drum()){*a="OCT+: NEW";*b="OCT-: REPEAT";*c="BLACK: TRACK";return part_col();}
        if(cur_page()==2){*a="OCT+: NEW";*b="OCT-: REPEAT";return part_col();}
        *a = ui.gen_stale[bidx()] ? "OCT+: NEW LINE *" : "OCT+: NEW LINE";
        *b = "OCT-: MUTATE";
        return ui.gen_stale[bidx()] ? C_WHITE : C_AMB;
    } else if (is_drum()) {
        *a = "BLACK: TRACK";
        *b = "WHITE: STEP";
        *c = "HOME+BLK: MUTE";
    } else if (is_303() && ui.rec) {
        *a = "KEYS WRITE NOTES";
        *b = "ENV+OCT: REST";
        *c = "LFO+OCT: TIE";
    } else if (kbd_on()) {
        *a = "FREE PLAY: KEYS PLAY";
        *b = "OCT: OCTAVE";
        *c = "REC: WRITE";
    } else if (is_303()) {
        *a = "PRESS: ON";
        *b = "TAP: OFF";
        *c = "HOLD + KNOBS: EDIT";
    } else {
        *a = "STEP + 1-8: PIN A SLICE";                /* (1-8 play the slices numbered above) */
        *b = "9 REV 10 HALF 11 STUT";
    }
    return C_DIM;
}
#else
#ifdef X0X_EUCLIDEAN_LIVE_UI
#define footer_text euclidean_live_footer_base
#endif
#include "footer_text_packed.inc"
#ifdef X0X_EUCLIDEAN_LIVE_UI
#undef footer_text
static POLY_COLD uint16_t footer_text(char rows[3][40],const char **a,const char **b,const char **c){
 if(euclidean_page()&&seq.playing&&ui.overlay==O_NONE){euclidean_live_ui_footer(a,b,c);return part_col();}
 return euclidean_live_footer_base(rows,a,b,c);
}
#endif
#endif

#define FOOT_Y 71                     /* in the knob row: its last line, in the tiny face */
static POLY_COLD void draw_footer(void)
{
    FOOTER_STORAGE(a,b,c);
    uint16_t col = FOOTER_TEXT(a,b,c);
    segs(4, vc(&FONT_T, FOOT_Y, 9), &FONT_T, col, FOOT_GAP, a, b, c, 0);
}

#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#ifdef X0X_NATIVE_EUCLIDEAN_RING
/* Screen-only preview: no settings writes, oscillator state or added voice storage. */
static POLY_COLD void draw_le_ring(int band){
 static const int8_t arc[17]={0,5,9,13,18,22,26,29,33,36,38,41,43,44,45,46,46};
 unsigned voice=le_ui_voice(),pattern=seq.ppat[ui.part];le_voice c;
 if(!le_runtime_get(pattern,voice,&c))return;
 uint32_t irq=plat_control_enter();const le_voice_result *r=le_runtime_effective(pattern,voice);
 unsigned length=c.base[1],hits=c.base[0],rot=c.base[2],pos=seq_lane_position(&seq,voice);
 uint32_t mask[4]={0};int live=c.enabled&&r;
 if(live){length=r->length;hits=r->hits;rot=r->rotation;memcpy(mask,r->words,sizeof mask);}
 plat_control_leave(irq);
 if(!length||length>LE_MAX_STEPS)return;
 if(hits>length)hits=length;rot%=length;
 int dy=band*BAND_H;uint16_t color=c.enabled?part_col():C_DIM;
 if(!band)cv_text(8,3,&FONT_XS,!c.enabled?"OFF":seq.playing?"RUN":"HELD",color);
 for(unsigned i=0;i<length;i++){
  unsigned a=i*128/length,q=a>>5,t=(a&31)/2,odd=a&1;
  int sin=(arc[t]+(odd?arc[t+1]:arc[t]))/2;
  int cos=(arc[16-t]+(odd?arc[15-t]:arc[16-t]))/2;
  int x=q&1?cos:sin,y=q&1?sin:cos;
  if(q>=2)x=-x;if(q==0||q==3)y=-y;
  unsigned hit=live?((mask[i>>5]>>(i&31))&1):((((i+length-rot)%length)*hits)%length<hits);
  dot(120+x,66+y-dy,(length>64?0:length>32?1:2)+hit,hit?RGB(255,184,70):C_LINE);
  if(live&&pos==i&&(voice>=22||seq.lane_enabled))dot(120+x,66+y-dy,3,C_WHITE);
 }
}
static int le_ui_scope(void){return le_ui_page();}
#else
static int le_ui_scope(void){return le_ui_page()&&P_A(pg.r[cur_page()][0])>=5&&P_A(pg.r[cur_page()][0])<33;}
#endif
static POLY_COLD void draw_le_scope(int band){
#ifdef X0X_NATIVE_EUCLIDEAN_RING
 if(P_A(pg.r[cur_page()][0])<5){draw_le_ring(band);return;}
#endif
 le_voice c;unsigned voice=le_ui_voice(),pattern=seq.ppat[ui.part],q=(P_A(pg.r[cur_page()][0])-5)/7;
 if(q>=4||!le_runtime_get(pattern,voice,&c))return;
 const le_lfo *l=&c.lfo[q];uint32_t irq=plat_control_enter();uint64_t ticks=le_runtime_position();
 const le_voice_result *r=le_runtime_effective(pattern,voice);unsigned valid=r!=0,last=r?(&r->hits)[q]:0;plat_control_leave(irq);
 unsigned phase=le_lfo_phase(l,ticks,384),active=c.enabled&&l->enabled;int dy=band*BAND_H,py=0;
 uint16_t color=active?part_col():C_DIM;
 if(!band){cv_text(8,3,&FONT_XS,"SHAPE PREVIEW",C_GRAY);cv_text(164,3,&FONT_XS,!active?"OFF":seq.playing?"RUN":"HELD",color);}
 cv_line(8,22-dy,232,22-dy,C_LINE);cv_line(8,112-dy,232,112-dy,C_LINE);
 for(unsigned i=0;i<=32;i++){
  unsigned sample=i==32?65535u:i*2048u;int y=112-(int)(le_lfo_wave(l->shape,l->levels,sample)*90u>>16)-dy;
  if(i){int x=8+(int)i*7,steps=l->shape==LE_SQUARE||l->shape==LE_STEPPED;cv_line(x-7,py,x,steps?py:y,color);if(steps&&py!=y)cv_line(x,py,x,y,color);}py=y;
 }
 if(active){int x=8+(int)(phase*224u>>16),y=112-(int)(le_lfo_wave(l->shape,l->levels,phase)*90u>>16)-dy;cv_line(x,22-dy,x,112-dy,C_GRAY);dot(x,y,2,C_WHITE);}
 if(band){char n[16],u[8];cv_text(8,51,&FONT_XS,"NORMALIZED",C_DIM);if(valid){pref_value_of(PR(R_LEVOICE,q+1,0,0),(int)last,n,u);cv_text(cv_text(120,51,&FONT_XS,"LAST ",C_GRAY),51,&FONT_XS,n,C_HI);}}
}
#else
#define le_ui_scope() 0
#endif

static POLY_COLD void draw_main(void)
{
    int band, readout = ui.touched >= 0 && (int32_t)(ui.touch_until - plat_ms()) > 0 && ui.overlay == O_NONE;
    if (!readout)
        ui.touched = -1;
#ifndef X0X_TILED_MAIN_CANVAS
    cv_begin(240, 2 * BAND_H, C_BLACK);           /* both bands, then one transfer: no tear between them */
#endif
    for (band = 0; band < 2; band++) {
#ifdef X0X_TILED_MAIN_CANVAS
        cv_begin(240,BAND_H,C_BLACK);
        cv_band(0,BAND_H);
#else
        cv_band(band * BAND_H, BAND_H);
#endif
        if (ui.help)
            draw_help(band);
        else if (ui.overlay == O_ASK)
            draw_ask(band);
        else if (ui.overlay == O_LIST)
            draw_list(band);
#ifdef X0X_COMPOSITION_REVIEW_UI
        else if(ui.view==V_REVIEW)review_draw(band);
#endif
        else if (ui.view == V_HOME)
            draw_home(band);
        else if (ui.view == V_FX)
            draw_fx(band);
        else if (ui.view == V_MIX)
            draw_mix(band);
#ifdef X0X_MODULATION_PROJECT
        else if(ui.view==V_MOD)draw_modulation(band);
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
        else if(ui.view==V_CNST)draw_constraints(band);
#ifdef X0X_SCOPED_LOCKS_PROJECT
        else if(ui.view==V_RLOCK)draw_scoped_locks(band);
#endif
#endif
#endif
        else if (ui.view == V_SONG)
            draw_song(band);
        else if (ui.view == V_PERF)
            draw_perf(band);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        else if(le_ui_scope())draw_le_scope(band);
#endif
        else if (is_drum())
            draw_drum(band);
        else if (is_303())
            draw_303(band, ui.view == V_GEN);
        else
            UI_SAMPLER_IF draw_break(band);
        if (band == 1 && readout && !le_ui_scope())
            draw_readout();
#ifdef X0X_TILED_MAIN_CANVAS
        cv_commit_rect(1,0,MAIN_Y+band*BAND_H,(unsigned)band);
#endif
    }
#ifndef X0X_TILED_MAIN_CANVAS
    cv_band(0, 2 * BAND_H);
    cv_commit_rect(1, 0, MAIN_Y);
#endif
}

/* -------------------------------------------------------------- knob strip --- */
static void cell_value(int cx, int y, const char *num, const char *unit, uint16_t c)
{
    int32_t w = tw(&FONT_B, num) + (unit[0] ? tw(&FONT_XS, unit) + 1 : 0), x = cx - w / 2;
    x = cv_text(x, y, &FONT_B, num, c);
    if (unit[0])
        cv_text(x + 1, base_y(&FONT_B, y, &FONT_XS), &FONT_XS, unit, C_GRAY);
}

/* what the knob strip shows, hashed: it is only redrawn when this changes (the arcs cost a
 * square root and an arctangent per pixel; most frames nothing in the strip moves) */
static POLY_COLD uint32_t knobs_sig(void)
{
    uint32_t h = 2166136261u, i;
    int pgi = cur_page();
#define MIXIN(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIXIN(ui.view);
#ifdef X0X_HOME_FILTER_FINE
    MIXIN(ui.btn&(1u<<B_SEL));
#endif
    MIXIN(ui.part);
    MIXIN(pgi);
    MIXIN(ui.touched);
    MIXIN(ui.held_step);
    {
        int step,lane;
        if(ui_timing_target(&step,&lane)) MIXIN((step+1)*32+step_timing_get(seq.ppat[ui.part],lane,step)+16);
    }
    MIXIN(lock_step() + 1);
    MIXIN(proj.set.palette);
    MIXIN(ui.sel[0] | ui.sel[1] << 8);
    MIXIN(seq.ppat[ui.part]);
    MIXIN(ui.song_sel);
    if(ui.view==V_GEN && seq.freeze)MIXIN(seq.freeze->state | (seq.freeze->destination<<8));
    if(ui.view==V_GEN && ((is_drum() && pgi && pgi!=4) || (is_303() && pgi>=3)))MIXIN(seq.variation.lane | (seq.variation.pattern<<8));
    {
        FOOTER_STORAGE(fa,fb,fc);
        MIXIN(FOOTER_TEXT(fa,fb,fc));
        MIXIN(FOOTER_KEY(fa,fb,fc));
        MIXIN(pg.n);
    }
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[pgi][i];
        MIXIN(r);
        MIXIN(pref_get(r));
        MIXIN(has_motion(r) | (motion_now(r) + 1) << 1);
        MIXIN(lock_of(r, lock_step()) + 1);
    }
    if (ui.held_step >= 0) {
        const bstep_t value=ui_bass_at(&cur_pat()->bass[bidx()],ui.held_step),*st=&value;
        MIXIN(st->note | st->flags << 8);
    }
#undef MIXIN
    return h;
}

static int strcmp_s(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a != *b;
}

/* the knob row's tag: whose knobs these are (BD, 909 KIT, P3 PATTERN, 909 MIX: BD, 303A STEP 5) */
static POLY_COLD void knob_tag(char *t)
{
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(le_ui_page()){
      const char *sound=is_drum()?engine_voice_name(ui.part==PART_909?T_909:T_808,ui.sel[ui.part]):ui.part==PART_303A?"SYNTH 1":"SYNTH 2";
      put_s(put_s(put_i(put_s(put_s(t,sound)," P"),seq.ppat[ui.part]+1)," "),pg.title[cur_page()]);return;
    }
#endif
    int g = pg.group[cur_page()], dm = drum_mix_page();
    const char *ti = pg.title[cur_page()];
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    if(ui.view==V_CNST){put_s(t,ti);return;}
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(ui.view==V_RLOCK){put_s(t,ti);return;}
#endif
#endif
    if (lock_step() >= 0)
        put_i(put_s(put_s(t, is_drum() ? engine_voice_name(ui.part == PART_909 ? T_909 : T_808, ui.sel[ui.part])
                                        : PART_N[ui.part]), " P-LOCK STEP "), lock_step() + 1);
    else if (ui.view == V_SEQ && is_303() && ui.held_step >= 0)
        put_i(put_s(put_s(t, PART_N[ui.part]), " STEP "), ui.held_step + 1);
    else if (dm >= 0)
        put_s(put_s(put_s(t, ti), ": "), engine_voice_name(dm ? T_808 : T_909, ui.sel[dm]));
    else if (ui.view == V_MIX && cur_page() == 0)
        put_s(put_s(t, "PARTS: "), PART_N[ui.mixsel]);
    else if(!euclidean_page() && ui.view==V_GEN && ((is_drum() && cur_page() && cur_page()!=4) || (is_303() && cur_page()>=3))){
        if(seq.variation.lane<22){int lane=seq.variation.lane;put_s(put_i(put_s(put_s(put_s(put_s(t,PART_N[lane/11])," "),engine_voice_name(lane/11?T_808:T_909,lane%11))," P"),seq.variation.pattern+1)," LIVE");}
        else if(seq.variation.lane<24)put_s(put_i(put_s(put_s(t,PART_N[seq.variation.lane-20])," P"),seq.variation.pattern+1)," LIVE");
        else put_s(t,"VARIATION OFF");
        if(seq.variation.lane<24 && seq.freeze && seq.freeze->state){char *q=t;while(*q)q++;q-=4;put_s(q,seq.freeze->state==FREEZE_HELD?"FROZEN":"WAIT");}
    }
    else if (g == GR_PAT)
        put_s(put_s(put_i(put_s(t, "P"), seq.ppat[ui.part] + 1), " "), ti);
    else if (g == GR_KIT || g == GR_SOUND)
        put_s(put_s(put_s(t, PART_N[ui.part]), " "), ti);
    else
        put_s(t, ti);
    {   /* a section over several pages (same name): which of them, "BD (1/2)" */
        int p = cur_page(), a = p, b = p;
        while (a > 0 && !strcmp_s(pg.title[a - 1], ti))
            a--;
        while (b + 1 < pg.n && !strcmp_s(pg.title[b + 1], ti))
            b++;
        if (b > a) {
            char *q = t;
            while (*q)
                q++;
            put_s(put_i(put_s(put_i(put_s(q, " ("), p - a + 1), "/"), b - a + 1), ")");
        }
    }
}

static POLY_COLD void draw_knobs(void)
{
    static uint32_t last_sig;
    int i, pgi = cur_page();
    uint32_t sig = knobs_sig();
    if (sig == last_sig && blit_hash[3])
        return;
    last_sig = sig;
    cv_begin(240, KNOB_H, C_BLACK);
    {
        int step,lane;
        if(ui_timing_target(&step,&lane)){
            const int value=step_timing_get(seq.ppat[ui.part],lane,step);
            char label[24],*end=put_i(put_s(label,"STEP "),step+1);
            put_s(end," TIMING");
            text_c(120,20,&FONT_XS,label,C_HI);
            cv_rect(30,37,181,2,C_LINE);
            cv_rect(120,33,1,10,C_WHITE);
            dot(120+value*9,38,4,C_AMB);
            put_s(put_i(label,value),"%");
            text_c(120,63,&FONT_XS,label,C_WHITE);
            cv_text(20,61,&FONT_XS,"EARLY",C_GRAY);
            cv_text(190,61,&FONT_XS,"LATE",C_GRAY);
            cv_commit(3,0,KNOB_Y);
            return;
        }
    }
    {   /* the rule; at its right end, where you are: the tag, then the page dots */
        char t[28];
        int dots = pg.n > 1 && ui.view != V_GLO;
        int32_t xd = 237 - (dots ? pg.n * 5 : 0), xt;
        knob_tag(t);
        xt = xd - (dots ? 5 : 0) - tw(&FONT_XS, t);
        cv_rect(0, 5, xt - 5, 1, C_LINE);
        cv_text(xt, vc(&FONT_XS, 0, 11), &FONT_XS, t, C_HI);
        if (dots) {
            int k;
            for (k = 0; k < pg.n; k++)
                cv_rect(xd + k * 5, 4, 3, 3, k == cur_page() ? C_HI : C_LINE);
        }
    }
    draw_footer();
    if (ui.view == V_SEQ && is_303() && ui.held_step >= 0) {     /* SEQ: the held step's own knobs */
        static const char *const SN[4] = {"NOTE", "GATE", "ACCENT", "SLIDE"};
        static const char *const G[3] = {"REST", "NOTE", "TIE"};
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        const bstep_t value=ui_bass_at(bp,ui.held_step),*st=&value;
        for (i = 0; i < 4; i++) {
            char v[12];
            int cx = i * 60 + 30;
            if (i)
                cv_rect(i * 60, 14, 1, 50, C_LINE);
            if (i == 0)
                put_note(v, held_note_of(bp, ui.held_step) + bp->transpose - 24);
            else if (i == 1)
                put_s(v, G[bstep_gate(st)]);
            else
                put_s(v, (st->flags & (i == 2 ? BS_ACCENT : BS_SLIDE)) ? "ON" : "OFF");
            text_c(cx, vc(&FONT_XS, 13, 10), &FONT_XS, SN[i], C_GRAY);
            text_c(cx, vc(&FONT_M, 30, 34), &FONT_M, v, C_WHITE);
        }
        cv_commit(3, 0, KNOB_Y);
        return;
    }
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[pgi][i];
        const x0x_param_t *d = pref_desc(r);
        char num[16], unit[8];
        int cx = i * 60 + 30, val, touched = ui.touched == i;
        uint16_t col = drum_mix_page() >= 0 ? PART_COL[drum_mix_page()] : part_col();   /* MIX: 909 in the 909's */
        if (i)
            cv_rect(i * 60, 14, 1, 50, C_LINE);
        if (P_KIND(r) == R_SACTIVE) {
            pref_value(r, num, unit);
            text_c(cx, vc(&FONT_XS, 13, 10), &FONT_XS, pref_name(r), C_GRAY);
            cell_value(cx, vc(&FONT_B, 30, 26), num, unit, C_HI);
            continue;
        }
        if (!d)
            continue;
        if (touched)
            box(i * 60 + 2, 11, 56, 56, dim(col, 4));
        text_c(cx, vc(&FONT_XS, 13, 10), &FONT_XS, caps_of(pref_name(r)), touched ? C_WHITE : C_GRAY);
        val = pref_get(r);
        if (lock_step() >= 0) {                        /* a held step: its own value (amber mark: locked) */
            int lv = lock_of(r, lock_step());
            if (lv >= 0)
                val = lv;
            if (lockable(r))
                dot(i * 60 + 52, 17, 2, lv >= 0 ? C_AMB : C_LINE);
        } else if (has_motion(r)) {                    /* recorded motion: a mark, and what it plays now */
            int mv = motion_now(r);
            dot(i * 60 + 52, 17, 2, mv >= 0 ? C_WHITE : C_DIM);
            if (mv >= 0)
                val = mv;
        }
        if (xp_has_names(d) && xp_max(d) < 12) {                 /* a switch: its positions as pips (more: a ring) */
            int n = xp_max(d) + 1, k, pw = n > 6 ? 3 : 6, gap = 2, w0 = n * (pw + gap) - gap;
            for (k = 0; k < n; k++)
                box(cx - w0 / 2 + k * (pw + gap), 33, pw, 9, k == val ? col : C_LINE);
        } else {
            arc(cx, 38, 12, xp_max(d) ? (float)val / (float)xp_max(d) : 0.0f, C_LINE, col,
                P_KIND(r) == R_BTRANS || is_pan(r) || (P_KIND(r) == R_ENG && P_A(r) == T_MST && P_C(r) == MST_DJF));   /* from the middle */
        }
        pref_value_of(r, val, num, unit);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        if(P_KIND(r)==R_LEVOICE&&P_A(r)==0)
            text_c(cx,vc(&FONT_XS,53,13),&FONT_XS,num,touched?C_WHITE:C_HI);
        else
#endif
        cell_value(cx, vc(&FONT_B, 53, 13), num, unit, touched ? C_WHITE : C_HI);
    }
    cv_commit(3, 0, KNOB_Y);
}

/* ===================================================================== LEDs === */
static void leds(void)
{
    uint32_t b = 0, k = 0, d = 0, i;
    int blink = (ui.frame & 8u) != 0;
    if (seq.playing && eng_step[TRK_DRUM] % 4 == 0)
        b |= 1u << B_PLAY;
    if (ui.rec)
        b |= 1u << B_REC;
    if (ui.view == V_HOME || ui.view == V_SONG || (seq.song_on && blink))
        b |= 1u << B_HOME;
    if (ui.view == V_SEQ)
        b |= 1u << B_SEQ;
    if (ui.view == V_PART)
        b |= 1u << B_EDIT;
    if (ui.view == V_GEN)
        b |= 1u << B_ARP;
    if (ui.view == V_FX)
        b |= 1u << B_FX;
    if (ui.view == V_MIX
#ifdef X0X_MODULATION_PROJECT
        ||ui.view==V_MOD
#endif
       )b |= 1u << B_LFO;
    if (ui.view == V_GLO)
        b |= 1u << B_GLO;
    if (ui.overlay != O_NONE)
        b |= 1u << B_SEL;
    if (ui.view == V_HOME || ui.view == V_SONG ? ui.pbank : ui.spage)
        b |= 1u << B_OCTUP;
    if (ui.dirty && blink && ui.view == V_GLO)
        b |= 1u << B_SAVE;
#ifdef X0X_COMPOSITION_REVIEW_UI
    if (proj.set.keyled&&ui.view!=V_REVIEW) {
#else
    if (proj.set.keyled) {
#endif                           /* bright: on / chosen; dim: there, not chosen */
        if (ui.view == V_HOME || ui.view == V_SONG) {
            const song_t *sg = song();
            int bar = ui.view == V_SONG && ui.song_sel < sg->len;
            int pp = (bar ? sg->bar[ui.song_sel].pat[PART_909] : seq.ppat[PART_909]) - ui.pbank * 16;
            int cu = seq_cue_of(&seq, PART_909) - ui.pbank * 16;
            for (i = 0; i < 16; i++)                  /* patterns with notes */
                if (pattern_used(&proj.pat[ui.pbank * 16 + i]))
                    d |= 1u << WHITE_KEY[i];
            if (pp >= 0 && pp < 16 && (ui.view == V_HOME || bar))
                k |= 1u << WHITE_KEY[pp];
            if (ui.view == V_HOME && seq_cue_of(&seq, PART_909) >= 0 && blink && cu >= 0 && cu < 16)
                k |= 1u << WHITE_KEY[cu];
            for (i = 0; i < UI_PARTS; i++) {            /* the parts: playing bright, muted dim */
                int muted = ui.view == V_HOME ? part_muted((int)i) : bar ? (int)(sg->bar[ui.song_sel].mute >> i & 1u) : 1;
                if (muted)
                    d |= 1u << BLACK_KEY[i];
                else
                    k |= 1u << BLACK_KEY[i];
            }
        } else if (ui.view == V_MIX && (cur_page() == 0 || drum_mix_page() >= 0)) {
            int dm = drum_mix_page(), n = dm >= 0 ? NDRUM : UI_PARTS, on = dm >= 0 ? ui.sel[dm] : ui.mixsel;
            for (i = 0; i < (uint32_t)n && i < 11u; i++) {  /* the knobs' channel bright (blinking: muted), */
                int mu = dm >= 0 ? track_muted(dm, (int)i) : part_muted((int)i);   /* the others dim, muted dark */
                if ((int)i == on ? !mu || blink : 0)
                    k |= 1u << BLACK_KEY[i];
                else if ((int)i != on && !mu)
                    d |= 1u << BLACK_KEY[i];
            }
        } else if (ui.view == V_MIX || ui.view == V_FX) {
            /* the master and the effects: the keys have nothing to choose */
        } else if (is_drum()) {
            const dpart_t *d0 = &cur_pat()->drum[ui.part];
            const uint32_t *bits = (ui.btn & (1u << B_ENV)) ? d0->accent : d0->hit[ui.sel[ui.part]];
            live_drum_overlay_t live = live_drum_overlay();
            int ph = ui.live_overlay && seq.lane_enabled ? seq_lane_position(&seq,ui.part*NDRUM+ui.sel[ui.part]) : eng_step[TRK_DRUM + ui.part];
            for (i = 0; i < 16; i++) {
                int s = step_of((int)i), on = s < ui_drum_length(cur_pat(),ui.part,ui.sel[ui.part]) && long_drum_at(d0,seq.ppat[ui.part],ui.part,(ui.btn&(1u<<B_ENV))?NDRUM:ui.sel[ui.part],s);
                if (s<NSTEPS && live.active && !(ui.btn & (1u << B_ENV))) {
                    if (on) d |= 1u << WHITE_KEY[i]; /* base stays visible, dim */
                    if (s == live.step && live_drum_hit(&live,s))
                        k |= 1u << WHITE_KEY[i];    /* accepted trigger, bright */
                } else {
                    if (seq.playing && s == ph) on = !on;
                    if (on) k |= 1u << WHITE_KEY[i];
                }
            }
            for (i = 0; i < NDRUM && i < 11u; i++) {    /* the track bright (blinking: muted), the others */
                int mu = track_muted(ui.part, (int)i);  /* with hits dim, muted dark */
                if ((int)i == ui.sel[ui.part] ? !mu || blink : 0)
                    k |= 1u << BLACK_KEY[i];
                else if ((int)i != ui.sel[ui.part] && sm_any(d0->hit[i]) && !mu)
                    d |= 1u << BLACK_KEY[i];
            }
        } else if (is_303() && !kbd_on()) {           /* notes bright, ties dim */
            const bpart_t *bp = &cur_pat()->bass[bidx()];
            int ph = eng_step[TRK_BASS0 + bidx()];
            for (i = 0; i < 16; i++) {
                int s = step_of((int)i), g=s<ui_bass_length(bidx())?(ui_bass_at(bp,s).flags&BS_GATE_MASK):G_REST, on = g == G_NOTE;
                if (seq.playing && s == ph)
                    on = !on;
                if (on)
                    k |= 1u << WHITE_KEY[i];
                else if (g == G_TIE)
                    d |= 1u << WHITE_KEY[i];
            }
        } else if (is_303()) {                        /* the keyboard: its Cs dim, to find your place */
            for (i = 0; i < NKEYS; i++)
                if (i % 12u == 7u)                    /* F3 = 0: C4 = 7, C5 = 19 */
                    d |= 1u << i;
        } else if (UI_SAMPLER_AND ui.part == PART_BRK) {
            int ph = eng_step[TRK_BRK];
            for (i = 0; i < 16; i++) {
                int on = (cur_pat()->brk.steps >> i) & 1u;
                if (seq.playing && (int)i == ph)
                    on = !on;
                if (on)
                    k |= 1u << WHITE_KEY[i];
            }
            for (i = 0; i < 8; i++)                   /* the slice pads */
                d |= 1u << BLACK_KEY[i];
        }
    }
    k |= ui.keys;
    plat_keys_dim(d & ~k);
    plat_glow(proj.set.keyled == 1);
    plat_play_red(ui.rec);                           /* PLAY green; red while recording */
    plat_leds(b, k);
}

/* ===================================================================== frame === */
/* ============================================================ screen reader === */
/* The screen as text for a screen reader on the computer (announce.c; web/reader): a screen or a page
 * once it settles, with its knobs; a knob's value as it turns; what a button did (say); the help cards;
 * questions; a list's rows; steps put on and off; play and stop. WHERE (the reader asks, or it has just
 * started listening) is everything on the screen. Nothing is built while no reader listens. */
static struct {
    uint32_t ctx;                      /* the screen, hashed: a change is said */
    char knob[ANN_MAX + 1];            /* the readout said last */
    int16_t list_sel, list_v;
    int8_t playing, pat;
    uint8_t started;
} sp X0X_LIVE_CONTROL_STATE;
static char sp_buf[ANN_MAX + 1] X0X_LIVE_CONTROL_STATE;
static uint32_t sp_n;

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static ARP_UI_COLD void sp_int(int v)
{
    char b[12];
    put_i(b, v);
    sp_cat(b);
}
static ARP_UI_COLD void sp_value(pref_t r)                        /* "64", "-6 DB", "OFF" */
{
    char num[16], unit[8];
    pref_value(r, num, unit);
    sp_cat(num);
    if (unit[0]) {
        sp_cat(" ");
        sp_cat(unit);
    }
}
static ARP_UI_COLD void sp_row(pref_t r)                          /* a list row or a knob: "DECAY 64" */
{
    char t[28];
    if (P_KIND(r) == R_NONE)
        return;
    if (P_KIND(r) == R_HDR) {
        hdr_name(P_A(r), t);
        sp_cat(t);
        return;
    }
    sp_cat(caps_of(pref_name(r)));
    if (P_KIND(r) == R_ACT)
        return;
    sp_cat(" ");
    sp_value(r);
}

/* where we are: the screen, the knobs' owner, the four knobs */
static void sp_screen(void)
{
    char t[28];
    int i, pgi = cur_page();
    if (part_view()) {
        sp_cat(PART_N[ui.part]);
#ifdef X0X_MODULATION_PROJECT
        if(ui.view==V_MOD)sp_cat(" MODULATION");
#endif
        if (ui.view == V_GEN)
            sp_cat((euclidean_page()||le_ui_page())?" EUCLIDEAN":is_drum()?" RHYTHM":" TB-3PO");
        else if (ui.view == V_SEQ)
            sp_cat(!kbd_on() ? " SEQ" : ui.rec ? " SEQ KEYS" : " FREE PLAY");
        else if (kbd_on())
            sp_cat(ui.rec ? " KEYS" : " FREE PLAY");
    } else {
        sp_cat(VIEW_N[ui.view]);
    }
    if (pg.n) {
        uint32_t k = 0;
        knob_tag(t);
        while (k < sp_n && t[k] == sp_buf[k])
            k++;
        if (k < sp_n || (t[k] && t[k] != ' ')) {     /* "PS-909 KIT" after "PS-909": not "909. 909 KIT" */
            sp_cat(". ");
            sp_cat(t);
        } else {
            sp_cat(t + k);
        }
        for (i = 0; i < 4; i++)
            if (P_KIND(pg.r[pgi][i]) != R_NONE) {
                sp_cat(i ? ", " : ": ");
                sp_row(pg.r[pgi][i]);
            }
    }
}

/* the steps the white keys show, on: "STEPS 1-16 ON: 1 5 9 13" */
static void sp_steps(void)
{
    int c, any = 0, len = steps_len();
    if (!steps_view() || (!is_drum() && !is_303()))
        return;
    sp_cat(". STEPS ");
    sp_int(ui.spage * 16 + 1);
    sp_cat("-");
    sp_int(ui.spage * 16 + 16);
    sp_cat(" ON:");
    for (c = 0; c < 16; c++) {
        int s = step_of(c), on;
        if (s >= len)
            break;
        on = is_drum()?long_drum_at(&cur_pat()->drum[ui.part],seq.ppat[ui.part],ui.part,ui.sel[ui.part],s)
                     :(ui_bass_at(&cur_pat()->bass[bidx()],s).flags&BS_GATE_MASK)!=G_REST;
        if (on) {
            sp_cat(" ");
            sp_int(s + 1);
            any = 1;
        }
    }
    if (!any)
        sp_cat(" NONE");
}

/* a card's line, as a sentence after the last: a line going on from the one before (indented, or after a
 * comma or a colon) joins it; two things on one line (three spaces apart) are two sentences */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ' || p == ',' || p == ':')
        sp_cat(" ");
    else
        sp_cat(". ");
    while (*s == ' ')
        s++;
    while (*s && sp_n < ANN_MAX) {
        if (s[0] == ' ' && s[1] == ' ') {
            while (*s == ' ')
                s++;
            sp_cat(". ");
            continue;
        }
        sp_buf[sp_n++] = *s++;
    }
    sp_buf[sp_n] = 0;
}

/* a list row with where it is: "TUNE 66, 2 OF 14" (the section names not counted) */
static void sp_list_row(void)
{
    int i, k = 0, n = 0;
    pref_t r = list_rows[ui.list_sel];
    for (i = 0; i < ui.list_n; i++)
        if (P_KIND(list_rows[i]) != R_HDR) {
            n++;
            if (i <= ui.list_sel)
                k = n;
        }
    sp_row(r);
    if (P_KIND(r) == R_ACT)
        sp_cat(", ACTION");
    sp_cat(", ");
    sp_int(k);
    sp_cat(" OF ");
    sp_int(n);
}

/* what is in front: a help card, a question, a list, or the screen */
static void sp_front(int all)
{
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.help) {
        HELP_LINE_STORAGE(l);
        int n = help_lines(ui.help - 1, l), k;
        sp_cat(BTN_LABEL[ui.help - 1]);
        sp_cat(" BUTTON");
        for (k = 0; k < n; k++)
            sp_line(l[k]);
    } else if (ui.overlay == O_ASK) {
        sp_cat(ui.ask_q[0]);
        if (ui.ask_q[1][0]) {
            sp_cat(" ");
            sp_cat(ui.ask_q[1]);
        }
        sp_cat(". SEL: YES. HOME: NO");
    } else if (ui.overlay == O_LIST) {
        int i, h = -1;
        sp_cat(list_title);
        sp_cat(" LIST. ");
        for (i = ui.list_sel; i >= 0 && h < 0; i--)   /* the section it is in */
            if (P_KIND(list_rows[i]) == R_HDR)
                h = i;
        if (h >= 0) {
            sp_row(list_rows[h]);
            sp_cat(". ");
        }
        sp_list_row();
    } else {
        sp_screen();
        if (all)
            sp_steps();
    }
}

/* the readout as said ("STEP 5 BD  TUNE 37"); empty when there is none */
static void sp_readout(void)
{
    pref_t r;
    const char *nm;
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.touched < 0 || (int32_t)(ui.touch_until - plat_ms()) <= 0 || ui.overlay != O_NONE)
        return;
    nm = readout_name(&r);
    if (lock_step() >= 0 && ui.touched < 4) {
        sp_cat("STEP ");
        sp_int(lock_step() + 1);
        sp_cat(" ");
    }
    sp_cat(nm);
    sp_cat(" ");
    sp_value(r);
}

static uint32_t sp_ctx_sig(void)
{
    uint32_t h = 2166136261u;
#define MIXIN(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(ui.view==V_REVIEW)MIXIN(review_revision());
#endif
    MIXIN(ui.view);

    MIXIN(ui.part);
    MIXIN(cur_page());
    MIXIN(ui.overlay);
    MIXIN(ui.help);
    MIXIN(ui.part<NKIT?ui.sel[ui.part]:0);
    MIXIN(ui.mixsel);
    MIXIN(kbd_on());
    MIXIN(ui.overlay == O_ASK ? ui.ask_act : 0);
    MIXIN(ui.overlay == O_LIST ? (uint32_t)list_title[0] << 8 | (uint32_t)list_title[1] : 0);
#undef MIXIN
    return h;
}

/* a step a key just put on or took off: "STEP 5 ON", "STEP 5 ON C3", "STEP 5 ACCENT" */
static void sp_step(int s, int accent)
{
    char t[32], *q;
    if (!ann_on())
        return;
    q = put_i(put_s(t, "STEP "), s + 1);
    if (is_drum()) {
        const dpart_t *d = &cur_pat()->drum[ui.part];
        if (accent)
            put_s(q, long_drum_at(d,seq.ppat[ui.part],ui.part,NDRUM,s) ? " ACCENT" : " NO ACCENT");
        else
            put_s(q, long_drum_at(d,seq.ppat[ui.part],ui.part,ui.sel[ui.part],s) ? " ON" : " OFF");
    } else if (is_303()) {
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        if ((ui_bass_at(bp,s).flags&BS_GATE_MASK)==G_REST)
            put_s(q," OFF");
        else
            put_note(put_s(q, " ON "), held_note_of(bp, s) + bp->transpose - 24);
    }
    ann_say(t, 0, ANN_NOW);
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where();
#ifdef X0X_COMPOSITION_REVIEW_UI
    if(review_announce(where,now))return;
#endif
    if (!ann_on()) {
        sp.started = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen */
        sp.started = 1;
        sp.ctx = sp_ctx_sig();
        sp_readout();
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.playing = (int8_t)seq.playing;
        sp.pat = (int8_t)seq.ppat[part_view() ? ui.part : PART_909];
        sp_front(1);
        ann_say(sp_buf, 0, ANN_NOW);
        return;
    }
    if (seq.playing != sp.playing) {
        sp.playing = (int8_t)seq.playing;
        ann_say(seq.playing ? "PLAY" : "STOP", 0, ANN_NOW);
    }
    {
        int pat = seq.ppat[part_view() ? ui.part : PART_909];
        if (pat != sp.pat) {
            char t[8];
            sp.pat = (int8_t)pat;
            put_i(put_s(t, "P"), pat + 1);
            ann_later(t, 0, 150u, now);
        }
    }
    c = sp_ctx_sig();
    if (c != sp.ctx) {                                /* a new screen, page, card or list: said when it settles */
        sp.ctx = c;
        sp_readout();                                 /* (a readout left from the page before is not news) */
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.list_v = ui.overlay == O_LIST ? (int16_t)pref_get(list_rows[ui.list_sel]) : 0;
        sp_front(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    if (ui.overlay == O_LIST && ui.list_sel < ui.list_n) { /* a row moved to, or its value changed */
        pref_t r = list_rows[ui.list_sel];
        int v = P_KIND(r) == R_ACT || P_KIND(r) == R_HDR ? 0 : pref_get(r);
        if (ui.list_sel != sp.list_sel || v != sp.list_v) {
            sp.list_sel = ui.list_sel;
            sp.list_v = (int16_t)v;
            sp_n = 0;
            if (ui.list_sel > 0 && list_skip(ui.list_sel - 1)) {   /* the first row of a section: its name first */
                sp_row(list_rows[ui.list_sel - 1]);
                sp_cat(". ");
            }
            sp_list_row();
            ann_later(sp_buf, ANN_NOW, 120u, now);
        }
        return;
    }
    sp_readout();                                     /* a knob turning */
    if (sp_n && strcmp_s(sp_buf, sp.knob))
        ann_later(sp_buf, ANN_NOW, 120u, now);
    put_s(sp.knob, sp_buf);
}


#ifdef X0X_HOST
/* every screen, page, list row, value name and help card as a screen reader gets them (the "speakdump" command):
 * KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const uint8_t views[] = {V_PART, V_SEQ, V_GEN, V_FX, V_MIX, V_HOME, V_SONG, V_PERF};
    ui_t keep = ui;
    int v, p, q, i, b, x;
    for (v = 0; v < (int)sizeof views; v++)
        for (p = 0; p < UI_PARTS; p++) {
            ui.view = views[v];
            ui.part = (uint8_t)p;
            ui.overlay = O_NONE;
            ui.help = 0;
            if ((ui.view == V_GEN && !is_303() && !is_drum()) || (!part_view() && p))
                continue;
            build_pages();
            for (q = 0; q < pg.n; q++) {
                *page_of(ui.view) = (uint8_t)q;
                sp_front(1);
                sp_print("SCREEN", sp_buf);
                for (i = 0; i < 4; i++) {
                    pref_t r = pg.r[q][i];
                    if (P_KIND(r) == R_NONE)
                        continue;
                    ui.touched = (int8_t)i;
                    ui.touch_until = plat_ms() + 1000u;
                    sp_readout();
                    sp_print("KNOB", sp_buf);
                    ui.touched = -1;
                }
            }
            *page_of(ui.view) = 0;
            open_list_of_pages();
            for (i = 0; i < ui.list_n; i++) {
                const x0x_param_t *d = pref_desc(list_rows[i]);
                if (list_skip(i))
                    continue;                                /* (a section's name: never selected) */
                ui.list_sel = (uint8_t)i;
                sp_front(0);
                sp_print("ROW", sp_buf);
                if (d && xp_has_names(d) && P_KIND(list_rows[i]) != R_ACT)
                    for (x = 0; x <= xp_max(d); x++) {
                        char num[16], unit[8];
                        pref_value_of(list_rows[i], x, num, unit);
                        put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(list_rows[i]))), " "), num), " "), unit);
                        sp_print("VALUE", sp_buf);
                    }
            }
            ui.overlay = O_NONE;
            for (b = 0; b < NB; b++)
                for (x = 0; x < 2; x++) {
                    ui.rec = (uint8_t)x;
                    ui.help = (uint8_t)(b + 1);
                    sp_front(0);
                    sp_print("HELP", sp_buf);
                }
            ui.help = 0;
            ui.rec = 0;
        }
    ui.view = V_GLO;
    open_global();
    for (i = 0; i < ui.list_n; i++) {
        const x0x_param_t *d = pref_desc(list_rows[i]);
        if (list_skip(i))
            continue;
        ui.list_sel = (uint8_t)i;
        sp_front(0);
        sp_print("ROW", sp_buf);
        if (d && xp_has_names(d) && P_KIND(list_rows[i]) != R_ACT)
            for (x = 0; x <= xp_max(d); x++) {
                char num[16], unit[8];
                pref_value_of(list_rows[i], x, num, unit);
                put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(list_rows[i]))), " "), num), " "), unit);
                sp_print("VALUE", sp_buf);
            }
    }
    ui = keep;
    build_pages();
}
#endif

void ui_init(void)
{
#ifdef X0X_PARAM_TEXT_BOOT_PACK
    xp_text_init();
#endif
#ifdef X0X_INPUT_EVENT_DELIVERY
    ui_input_retire();
#endif
#ifdef X0X_INPUT_SCAN_TIMING
    key_scan_active=0;
#endif
#ifdef X0X_COMPOSITION_REVIEW_UI
    review_reset();
#endif
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
    scoped_locks_reset();
#endif
    cc_generation_reset();
    cc_set_mode(0);                   /* session-only diagnostic mode; FULL on init/load/reboot */
    int i;
    for (i = 0; i < NKEYS; i++) {
        if (KEY_WHITE[i] >= 0)
            WHITE_KEY[KEY_WHITE[i]] = (uint8_t)i;
        if (KEY_BLACK[i] >= 0)
            BLACK_KEY[KEY_BLACK[i]] = (uint8_t)i;
    }
    corners_init();
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    mutes_active=mutes_lane=mutes_group=0;mutes_save_epoch=0;
#ifdef X0X_NAMED_GROUPS
    memset(&name_edit,0,sizeof name_edit);
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    automatic_active=automatic_lane=0;
#endif
    /* A load starts a new input session. Consume pre-load detents and suppress
     * release actions for buttons already held across the swap. */
    ui.btn=plat_buttons();ui.btn_used=ui.btn;ui.keys=plat_keys();
    for(i=0;i<NE;i++){plat_enc(i);ui.enc_run[i]=0;ui.enc_t[i]=plat_ms();}
    save_wait=0;ui.dirty=0;ui.rec=0;ui.last_autosave=0;
    ui.help=0;ui.msg[0]=0;ui.msg_until=0;ui.ask_act=0;ui.ask_arg=0;
#endif
    ui.view = V_HOME;
    ui.live_overlay = 0;              /* never saved; default OFF on init/load/reboot */
    ui.prev_view = V_PART;
    ui.part = PART_909;
    random_opts[0]=random_opts[1]=0;
    for(i=0;i<NBASS;i++)ui.gen_mode[i]=GEN_SCALE;
#ifdef X0X_EUCLIDEAN_PROJECT
    ui.euclidean[0]=5;ui.euclidean[1]=ui.euclidean[2]=0;
#ifdef X0X_EUCLIDEAN_LIVE_UI
    euclidean_live_ui_reset();
#endif
#endif
    ui.drum_gen[0]=50;ui.drum_gen[1]=ui.drum_gen[2]=ui.drum_gen[3]=0;
    ui.held_step = -1;
    ui.brk_held = -1;
    ui.hold_step = -1;
    ui.chain_first = -1;
    ui.touched = -1;
    ui.overlay = O_NONE;
    UI_OUTLINE_INVALIDATE();
    palette_set(proj.set.palette);
    for (i = 0; i < 4; i++)
        blit_hash[i] = 0;
    build_pages();
    undo_start();                                   /* the project as loaded is where undo stops */
    variant_apply();
}

/* AUTOSAVE: changes are saved by themselves while the pattern is stopped and nothing has been touched
 * for AUTOSAVE_QUIET ms, at most every AUTOSAVE_GAP ms. Stopped only: a flash erase silences the
 * audio. Only the objects that changed are written (project.c), usually one or two sectors. */
#define AUTOSAVE_QUIET 4000u
#define AUTOSAVE_GAP 20000u
static POLY_COLD void autosave(void)
{
    uint32_t now = plat_ms();
    if (save_hold)
        return;
    if (save_wait && !seq.playing && !seq.req_stop) { /* SAVE pressed while playing: now */
        save_project();
        return;
    }
    if (!ui.dirty || reset_checkpoint_hold || external_edit || (proj.set.autosave_off && !ui.last_autosave) || seq.playing || seq.req_stop || ui.rec || perf_testing() ||
        ui.overlay == O_ASK || now - ui.act_t < AUTOSAVE_QUIET || (ui.saved_t && now - ui.saved_t < AUTOSAVE_GAP))
        return;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    /* Reverted edits are already durable. Check both stored fields and their
     * runtime projection before skipping an automatic save; explicit SAVE and
     * changed-content format/failure guards retain their existing behavior. */
    uint32_t saved;
    if (project_checkpoint_read(&saved) && saved == project_fingerprint() &&
        saved == project_performance_save_witness()) {
        ui.dirty = 0;
        ui.last_autosave = 0;
        return;
    }
#endif
    ui.saved_t = now;
    ui.last_autosave = 0;
    switch (project_save()) {
    case 0:
        ui.dirty = 0;
        say("AUTOSAVED", 0);
        break;
    case -7:
        warn("MEMORY FULL: NOT SAVED", 0);
        break;
    default:
        break;
    }
}

POLY_COLD void ui_frame(void)
{
    uint32_t i;
    input();
#ifdef X0X_COMPOSITION_REVIEW_UI
    review_tick();
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(mutes_active && ui.overlay==O_LIST)mutes_title();
#ifdef X0X_AUTO_BREAK_PROTOTYPE
    if(automatic_active && ui.overlay==O_LIST)automatic_title();
#endif
#endif
    undo_tick();
    autosave();
    perf_test_tick();
    if (ui.view == V_PERF && !perf_testing())
        perf_window(0);
    for (i = 0; i < NPARTS; i++)
        eng_peak[i] = (uint16_t)(eng_peak[i] - (eng_peak[i] >> 3));
    for (i = 0; i < NKIT * NDRUM; i++) {              /* the drum tracks' hits fall as the part meters do */
        volatile uint8_t *h = &eng_hit[i / NDRUM][i % NDRUM];
        *h = (uint8_t)(*h - (*h >> 3) - (*h ? 1 : 0));
    }
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    ui.frame++;
}

void ui_input_only(void){input();
#ifdef X0X_COMPOSITION_REVIEW_UI
review_tick();
#endif
}
int ui_dirty(void) { return ui.dirty != 0; }
int ui_pattern_query_busy(void)
{
    return seq.playing || seq.req_start || seq.req_stop || seq.req_cont ||
        seq.transport_stage || seq.transport_hold || ui.rec || ui.keys || ui.btn ||
        external_edit || perf_testing() || save_wait || ui_saves_held() ||
        engine_queue_read()!=engine_queue_written();
}
#include "autosave_off.inc"
void ui_say(const char *a, const char *b) { say(a, b); }

POLY_COLD int ui_strip_default_action(unsigned strip,int apply)
{
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(strip==24)return VR_UNSUPPORTED;
#endif

    int rc;sound_strip_config_t config;
    if(project_write_protected())return VR_PROTECTED;
    if(strip>=VARIANT_STRIPS)return VR_INVALID;
    if(external_edit||ui.rec||ui.btn||ui.keys||perf_testing()||seq.transport_stage||seq.transport_hold||
       engine_queue_written()!=engine_queue_read()||!engine_transport_reserve())return VR_BUSY;
    if(!apply)rc=project_strip_default_save(strip);
    else {
        rc=project_strip_default_get(strip,&config);
        if(rc==VR_OK){
            if(!engine_strip_restore_prepare(strip,&config))rc=VR_BUSY;
            else {
                ui_external_edit(1);
                engine_strip_restore_commit(strip,&config);
                ui_external_changed();
                ui_external_edit(0);
            }
        }
    }
    engine_transport_release();return rc;
}
int ui_kick_control_ready(void){return !external_edit&&!perf_testing()&&ui.overlay!=O_ASK&&!seq.transport_hold&&!seq.transport_stage&&!project_write_protected();}
int ui_kick_edit_ready(void){return !external_edit&&!ui.rec&&!ui.btn&&!ui.keys&&!perf_testing()&&ui.overlay!=O_ASK&&!seq.playing&&!seq.req_start&&!seq.req_stop&&!seq.req_cont&&!seq.transport_hold&&!seq.transport_stage&&!project_write_protected()&&engine_kick_idle();}
POLY_COLD int ui_kick_preset_action(unsigned slot,int load){
 kick_preset_t preset;int rc;
 if(slot>=KICK_PRESET_SLOTS)return VR_INVALID;if(project_write_protected())return VR_PROTECTED;
 if(!ui_kick_edit_ready() || ui_cc_action_ready(ACT_SAVE)!=CA_OK || !engine_transport_reserve())return VR_BUSY;
 if(!engine_kick_preset_reserve()){engine_transport_release();return VR_BUSY;}
 if(!load){rc=project_kick_preset_save(slot);if(rc==VR_OK)variant_changed();}
 else {rc=project_kick_preset_get(slot,&preset);if(rc==VR_OK&&preset.kick.cfg[HK_SOURCE]==4&&preset.kick.sample_fingerprint!=engine_kick_sample_fingerprint())rc=VR_MISSING;if(rc==VR_OK){
  if(!engine_queue_space())rc=VR_BUSY;
  else {ui_external_edit(1);uint32_t saved=plat_control_enter();
   for(int f=0;f<engine_nparams(T_808,0);f++)proj.sound.v[T_808][0][f]=preset.base[f];
   proj.kick=preset.kick;proj.kick.active=1;proj.variant.strip[11]=preset.strip;(void)engine_kick_recall_commit();
   plat_control_leave(saved);ui_external_changed();ui_external_edit(0);
  }
 }}
 engine_kick_preset_release();engine_transport_release();return rc;
}
void ui_warn(const char *a, const char *b) { warn(a, b); }

/* ---- backup and restore over USB (backup.c) ---- */
/* a backup, stopped: what is not saved yet saved first (the flash is what it sends); ui_dirty() after it says
 * whether it worked */
void ui_flush(void)
{
    if (!save_hold && !seq.playing && !seq.req_stop && ui.dirty && project_save() == 0) {
        ui.dirty = 0;
        save_wait = 0;
    }
}
int ui_saves_held(void) { return save_hold || seq.song_audition; }
void ui_hold_saves(int on) { save_hold = (uint8_t)(on != 0); }
void ui_redraw(void)
{
    int i;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (i = 0; i < 4; i++)
        blit_hash[i] = 0;
}
/* a restore wrote the project: all of it from the flash again, as at power-on (stopped: a restore is refused while
 * playing); undo starts over from it */
int app_restored(void)
{
    project_flash_changed();
    int load_rc=project_load();
    if (load_rc != 0) { ui_warn("RESTORE LOAD REJECTED",0); return load_rc; }
    engine_apply_sound(&proj.sound);
    seq.bpm = (float)proj.set.bpm_x10 / 10.0f;
    seq.accent_q7 = proj.set.accent_q7;
    project_apply_io();
    engine_motion_reset();
    engine_brk_loops();
    save_wait = 0;
    ui.dirty = 0;
    ui.song_sel = 0;
    ui_redraw();
    ui_init();
    return 0;
}

#ifdef X0X_COMPOSITION_REVIEW_UI
#include "composition_review_ui.inc"
#ifdef X0X_COMPOSITION_STAGING
#include "composition_staging.inc"
#ifdef X0X_COMPOSITION_SESSION
#include "composition_session.inc"
#endif
#endif
#ifdef X0X_COMPOSITION_WIRE
#include "composition_wire.inc"
#endif
#endif

#ifdef X0X_AUTO_BREAK_PROTOTYPE
int ui_auto_break_busy(void){return
#ifdef X0X_NAMED_GROUPS
 name_edit.active||
#endif
 ui.rec||ui.keys||ui.btn||external_edit||perf_testing()||save_wait||ui_saves_held()||ui.overlay==O_ASK||ui.held_step>=0||ui.hold_step>=0;}
#endif
