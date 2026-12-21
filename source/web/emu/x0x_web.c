/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X in the browser: the host simulator (host/x0x_host.c: the whole app, UI, sequencer, engines,
 * against a simulated FM-1) compiled to WebAssembly and run in an AudioWorklet. The worklet asks
 * for audio; producing it advances the device's clock one millisecond at a time, which runs the
 * engine every 256 samples (the I2S half buffer) and the UI every 16 ms, as on the FM-1. The page
 * sends input, and reads the screen, the lights and the saved objects back through these exports.
 *
 *   web/emu/build.sh   ->  build/emu/x0x.wasm (+ the page) */
#include <stdint.h>

static void web_audio(const int32_t *blk, uint32_t n);
#define X0X_WEB_SYSEX 1
#if defined(X0X_WEB) && defined(X0X_BROWSER_WIDER_BANK_SAVE)
static int browser_wider_save_prepare(unsigned,uint8_t *);
static void browser_wider_save_finish(int);
#define X0X_BROWSER_PROJECT_BANK_PREPARE(f,p) browser_wider_save_prepare(f,p)
#define X0X_BROWSER_PROJECT_BANK_FINISH(rc) browser_wider_save_finish(rc)
#endif
#if defined(X0X_WEB) && defined(X0X_BROWSER_WIDER_BANK_OWNER)
static int browser_wider_bank_load(const void *,uint8_t *);
#define X0X_WIDER_PROJECT_BANK_LOAD(ref,payload) browser_wider_bank_load(ref,payload)
#endif
#if defined(X0X_LIVE_EUCLIDEAN_RUNTIME) && !defined(X0X_LE_NATIVE_STORAGE)
static int web_le_save_prepare(void);
static void web_le_save_finish(int);
static void web_le_load_saved(void);
#define X0X_LE_SAVE_PREPARE() web_le_save_prepare()
#define X0X_LE_SAVE_FINISH(rc) web_le_save_finish(rc)
#define X0X_LE_LOAD() web_le_load_saved()
#endif
#if defined(X0X_LIVE_EUCLIDEAN_RUNTIME) && defined(X0X_LE_NATIVE_STORAGE)
static void web_le_load_saved(void);
static void web_le_save_finish(int);
#define X0X_LE_NATIVE_MIGRATE() web_le_load_saved()
#define X0X_LE_SAVE_FINISH(rc) web_le_save_finish(rc)
#endif
#include "../../host/x0x_host.c"

#include "../../firmware/src/app/variant.h"
#ifdef X0X_PARAM_DICTIONARY
#include "../../firmware/src/dsp/param_dictionary_data.inc"
#endif

#undef __attribute__

#if defined(X0X_WEB) && defined(X0X_LONG_PATTERN_TEST)
__attribute__((export_name("web_long_length")))
int web_long_length(unsigned part,int length)
{
    if(part>=4 || length>128 || length==0)return -1;
    ui.part=(uint8_t)part;
    if(length>0)pref_set(PR(part<NKIT?R_DLEN:R_BLEN,part%NKIT,0,0),length-1);
    return seq_part_len(&seq,part);
}
__attribute__((export_name("web_long_key")))
void web_long_key(unsigned part,unsigned step,unsigned accent)
{
    if(part>=4 || step>=128)return;
    ui.part=(uint8_t)part;ui.spage=(uint8_t)(step/16);
    if(part<NKIT){
        const uint32_t buttons=ui.btn;
        if(accent)ui.btn|=1u<<B_ENV;
        drum_step(step%16,1);drum_step(step%16,0);
        ui.btn=buttons;
    }else{
        bass_step_key(step%16,1);bass_step_key(step%16,0);
    }
}
__attribute__((export_name("web_long_read")))
int web_long_read(unsigned part,unsigned step,unsigned accent)
{
    if(part>=4 || step>=128)return -1;
    unsigned pattern=seq.ppat[part];
    if(part<NKIT)return long_drum_at(&proj.pat[pattern].drum[part],pattern,part,accent?NDRUM:ui.sel[part],step);
    const bstep_t value=long_bass_at(&proj.pat[pattern].bass[part-NKIT],pattern,part-NKIT,step);
    return value.note*16+value.flags;
}
__attribute__((export_name("web_long_direction")))
int web_long_direction(unsigned part,int direction)
{
    if(part<NKIT || part>=4 || direction<0 || direction>=NDIRS)return 0;
    pref_set(PR(R_BDIR,part-NKIT,0,0),direction);return 1;
}
__attribute__((export_name("web_long_step")))
int web_long_step(unsigned part)
{
    return part<4 && seq.t[part].started?eng_step[part]:-1;
}
__attribute__((export_name("web_long_edit_action")))
void web_long_edit_action(unsigned operation,unsigned pattern)
{
    if(pattern>=NPAT)return;
    if(operation==0)run_action(ACT_COPY,(int)pattern);
    else{
        for(unsigned part=0;part<NTRACKS;part++)seq.ppat[part]=(uint8_t)pattern;
        if(operation==2)run_action(ACT_CLEAR_PAT,0);
    }
}
__attribute__((export_name("web_long_probability")))
int web_long_probability(unsigned enabled)
{
    pattern_variation_t recipe = {0};
    recipe.lane = enabled ? 0 : 255;
    recipe.pattern = seq.ppat[0];
    recipe.every = 1;
    recipe.amount = 8;
    recipe.anchor = 3;
    recipe.mode = 1;
    recipe.options = VAR_NATURAL | VAR_WINDOW_MASK;
    return ui_variation_config(&recipe);
}

__attribute__((export_name("web_long_cycle")))
unsigned web_long_cycle(void) { return seq_lane_cycles(&seq,0); }
__attribute__((export_name("web_long_persist")))
int web_long_persist(unsigned save){return save?project_save():project_load();}
#endif

__attribute__((used,visibility("default"))) uint32_t *web_audition_status(void)
{
    static uint32_t words[AUDITION_WORDS];
    ui_audition_snapshot(words);
    return words;
}
#if defined(X0X_WEB) && defined(X0X_BROWSER_WIDER_BANK_OWNER)
#include "browser-wider-bank.inc"
#if defined(X0X_BROWSER_WIDER_BANK_SAVE)
#include "browser-wider-save.inc"
#ifdef X0X_BROWSER_STORAGE_IMAGE
#include "browser-storage-image.inc"
#endif
#endif
#endif

/* Bounded browser MIDI FIFO. Host strips attributes; exports live here after undef. */
__attribute__((used,visibility("default"))) int web_midi_ready(int ready) {return host_web_midi_ready(ready);}
__attribute__((used,visibility("default"))) uint32_t web_midi_epoch(void) {return host_web_midi_epoch();}
__attribute__((used,visibility("default"))) uint32_t web_midi_transport_epoch(void) {return host_web_midi_transport_epoch();}
__attribute__((used,visibility("default"))) uint32_t web_midi_output_version(void) {return host_web_midi_output_version();}
__attribute__((used,visibility("default"))) uint32_t web_midi_cancel(void) {return host_web_midi_cancel();}
__attribute__((used,visibility("default"))) uint32_t web_midi_pending(void) {return host_web_midi_pending();}
__attribute__((used,visibility("default"))) int web_midi_batch(int max) {return host_web_midi_batch(max);}
__attribute__((used,visibility("default"))) uint32_t web_midi_packet(int index) {return host_web_midi_packet(index);}
__attribute__((used,visibility("default"))) int web_midi_ack(int prefix) {return host_web_midi_ack(prefix);}
/* Main/worklet message context only: explicit selected input is source2.
 * Return0 is bounded input-ring acceptance, not audio application/delivery. */
__attribute__((used,visibility("default"))) int web_midi_ingest(uint32_t packet,int source){return host_web_midi_ingest(packet,source);}
__attribute__((used,visibility("default"))) void web_cc_reset_source(int source){if(source>=0&&source<CC_SOURCES)cc_reset_source((uint8_t)source);}
__attribute__((used,visibility("default"))) uint32_t web_cc_source(int source,int field){return source<0||source>=CC_SOURCES||field<0?0xffffffffu:cc_source_field((uint8_t)source,(unsigned)field);}
__attribute__((used,visibility("default"))) uint32_t web_cc_stat(int index){return index<0||index>=6?0xffffffffu:((uint32_t *)&cc_stats)[index];}
__attribute__((used,visibility("default"))) uint32_t web_cc_pending(void){return mi_w-mi_r;}
__attribute__((used,visibility("default"))) uint32_t web_cc_version(void){return 0x00010001u;} /* ABI1 / map1; partial candidate, not complete coverage */
__attribute__((used,visibility("default"))) uint32_t web_cc_mode(void){return cc_mode();}
static uint32_t web_generation_words[25];
__attribute__((used,visibility("default"))) uint32_t *web_generation_snapshot(unsigned source,unsigned page,unsigned index){int n=cc_generation_snapshot(source,page,index,web_generation_words+1);if(n<0)return 0;web_generation_words[0]=(uint32_t)n;return web_generation_words;}
/* Browser slice CC ABI1. Host-only: no firmware capability or MIDI-source0/1 claim.
 * Exact take returns0 success,-1 invalid21-bit domain,-2 mismatch/context.
 * Route admission belongs to the correlated worklet request, not this C ABI. */
__attribute__((used,visibility("default"))) uint32_t web_slice_cc_version(void){return 0x00010001u;}
__attribute__((used,visibility("default"))) int web_cc_take_exact(uint32_t parameter,uint32_t value){
    cc_source_t *s=&cc_sources[2];
    if(parameter<1104u||parameter>1116u||value>0x1fffffu)return -1;
    if(!s->ready||s->exact_parts!=7||s->parameter!=parameter||s->exact!=value)return -2;
    s->exact_parts=0;return 0; /* selectors/native arm/edge/destination untouched */
}
/* Bit0 running,1 pendingtransport,2 reservation/stage,3 C ownership,
 * 4 benchmark/save job,5 queued audio commands or MIDI ingress. */
__attribute__((used,visibility("default"))) uint32_t web_slice_control_state(void){
    return (seq.playing?1u:0u)|((seq.req_start||seq.req_stop||seq.req_cont)?2u:0u)|
      ((seq.transport_hold||seq.transport_stage)?4u:0u)|
      ((external_edit||ui.rec||ui.btn||ui.keys||ui.overlay==O_ASK
#ifdef X0X_NAMED_GROUPS
||ui_group_name_editing()
#endif
)?8u:0u)|
      ((perf_testing()||save_wait)?16u:0u)|
      ((engine_queue_read()!=engine_queue_written()||mi_w!=mi_r)?32u:0u);
}

static uint32_t web_clock_words[10],web_clock_generation;
__attribute__((used,visibility("default"))) uint32_t web_clock_version(void){return CLOCK_PROTOCOL;}
__attribute__((used,visibility("default"))) int web_clock_command(uint32_t protocol,unsigned role,unsigned source,unsigned policy){return engine_clock_request(protocol,role,source,policy,&web_clock_generation);}
__attribute__((used,visibility("default"))) int web_clock_retire(uint32_t protocol,unsigned source){return engine_clock_source_retire(protocol,source,&web_clock_generation);}
__attribute__((used,visibility("default"))) uint32_t web_clock_expected(void){return web_clock_generation;}
__attribute__((used,visibility("default"))) uint32_t *web_clock_snapshot(uint32_t protocol){return engine_clock_status(protocol,web_clock_words)?0:web_clock_words;}

#ifdef X0X_FOLLOW_CONTROL
static uint32_t web_follow_words[18];
__attribute__((used,visibility("default"))) uint32_t *web_follow_snapshot(void){engine_follow_snapshot(web_follow_words);web_follow_words[16]=0;web_follow_words[17]=0;return web_follow_words;}
__attribute__((used,visibility("default"))) int web_follow_request(uint32_t fw,uint32_t generation,uint32_t epoch,unsigned old_role_source,unsigned role){uint32_t accepted;if(fw!=X0X_FIRMWARE_ID)return -3;return engine_follow_request(generation,epoch,old_role_source,role,&accepted);}
#endif

/* Fixed-size, shared-engine editor bridge. Never expose live project memory. */
static variant_reply_t web_variant_reply;
static variant_snapshot_t web_variant_view;
__attribute__((used, visibility("default"))) variant_reply_t *web_variant_command(
    int abi, int op, uint32_t request, int target, int voice, int index, int32_t value)
{
    web_variant_reply = (variant_reply_t){request, 0, 0, VR_INVALID};
    /* Rejected transport fields still acknowledge current progress. */
    if (variant_snapshot(VS_INFO, 0, 0, &web_variant_view) == VR_OK) {
        web_variant_reply.revision = web_variant_view.revision;
        web_variant_reply.ticket = web_variant_view.value[3];
    }
    if (abi < 0 || abi > 65535 || op < 0 || op > 65535 ||
        target < 0 || target > 255 || voice < 0 || voice > 255 || index < 0 || index > 255)
        return &web_variant_reply;
    variant_command_t command = {(uint16_t)abi, (uint16_t)op, request,
        (uint8_t)target, (uint8_t)voice, (uint8_t)index, 0, value};
    variant_command(&command, &web_variant_reply);
    return &web_variant_reply;
}
__attribute__((used, visibility("default"))) variant_snapshot_t *web_variant_snapshot(int section, int target, int voice)
{
    return variant_snapshot(section, target, voice, &web_variant_view) == VR_OK ? &web_variant_view : 0;
}

/* output ring, stereo float, filled by run_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r;
static void web_audio(const int32_t *blk, uint32_t n)
{
    uint32_t k;
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_w++ % RING) * 2u;
        ring[i] = (float)blk[2 * k] / 8388608.0f;
        ring[i + 1] = (float)blk[2 * k + 1] / 8388608.0f;
    }
}

static float out_l[1024], out_r[1024];
__attribute__((used, visibility("default"))) float *web_out_l(void) { return out_l; }
__attribute__((used, visibility("default"))) float *web_out_r(void) { return out_r; }

/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
__attribute__((used, visibility("default"))) void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        run_ms(1);
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#include "browser-live-euclidean.inc"
#endif
__attribute__((used, visibility("default"))) void web_boot(void) {
#if defined(X0X_WEB) && defined(X0X_BROWSER_WIDER_BANK_OWNER)
    browser_wider_booted=1;
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    le_runtime_defaults();
#endif
    boot();
}
#if defined(X0X_WEB) && defined(X0X_BROWSER_PROJECT_LOAD_RESULT)
/* The actual loader result before fallback; querying it never loads/writes. */
__attribute__((used, visibility("default"))) int web_project_load_result(void) { return browser_boot_project_result; }
#endif

/* the screen reader (announce.c): the page hands the device a reader's SysEx (between F0 and F7) and takes
 * what it says back, whole F0..F7 frames, from web_said_buf (web_said_len bytes; web_said_clear when read) */
static uint8_t said_buf[4096], sx_in[64];
static uint32_t said_n;
static void web_said(const uint8_t *p, uint32_t n)
{
    if (said_n + n <= sizeof said_buf) {
        memcpy(said_buf + said_n, p, n);
        said_n += n;
    }
}
__attribute__((used, visibility("default"))) uint8_t *web_said_buf(void) { return said_buf; }
__attribute__((used, visibility("default"))) uint32_t web_said_len(void) { return said_n; }
__attribute__((used, visibility("default"))) void web_said_clear(void) { said_n = 0; }
__attribute__((used, visibility("default"))) uint8_t *web_sysex_in(void) { return sx_in; }
__attribute__((used, visibility("default"))) void web_sysex(uint32_t n) { ann_frame(sx_in, n > sizeof sx_in ? sizeof sx_in : n, now_ms); }
__attribute__((used, visibility("default"))) void web_buttons(uint32_t m) { host_button_event(m); }
__attribute__((used, visibility("default"))) void web_buttons_tagged(uint32_t m,uint32_t ticket) {if(ticket){host_button_event(m);web_input_pending=ticket;}}
__attribute__((used, visibility("default"))) uint32_t web_input_ticket(void) {return web_input_applied;}
__attribute__((used, visibility("default"))) void web_keys(uint32_t m) {
#ifdef X0X_INPUT_SCAN_TIMING
 uint32_t changed=held_keys^m;for(unsigned i=0;i<NKEYS;i++)if(changed&(1u<<i))host_key_event(i,(m>>i)&1u);
#else
 held_keys=m;
#endif
}
__attribute__((used, visibility("default"))) void web_enc(int role, int32_t n)
{
    if (role >= 0 && role < NE)
        enc_acc[role] += n;
}
__attribute__((used, visibility("default"))) void web_master(uint32_t v) { (void)master_control_set(&master_control,v>4096u?4096u:v,MC_POINTER); }
__attribute__((used, visibility("default"))) uint32_t web_master_state(void) { return master_control_state(&master_control); }
__attribute__((used, visibility("default"))) void web_master_step(int32_t delta) {
    if(!delta || delta < -4096 || delta > 4096)return;
    int32_t v=(int32_t)plat_master()+delta;
    (void)master_control_set(&master_control,(uint32_t)(v<0?0:v>4096?4096:v),MC_POINTER);
}
__attribute__((used, visibility("default"))) uint32_t web_lit_buttons(void) { return lit_btn; }
__attribute__((used, visibility("default"))) uint32_t web_lit_keys(void) { return lit_keys; }
__attribute__((used, visibility("default"))) uint32_t web_dim_keys(void) { return dim_keys & ~lit_keys; }
__attribute__((used, visibility("default"))) uint16_t *web_fb(void) { return fb; }
__attribute__((used, visibility("default"))) uint32_t web_blits(void) { return blits; }
__attribute__((used, visibility("default"))) uint32_t web_now(void) { return now_ms; }
__attribute__((used, visibility("default"))) uint32_t web_cpu(void) { return cpu_pct; }

/* saved objects: the page keeps them (localStorage) and gives them back before boot */
__attribute__((used, visibility("default"))) uint8_t *web_store(uint32_t obj) { return obj < OBJ_NOBJ ? store[obj] : 0; }
__attribute__((used, visibility("default"))) int web_store_len(uint32_t obj) { return obj < OBJ_NOBJ ? store_len[obj] : -1; }
__attribute__((used, visibility("default"))) void web_store_set_len(uint32_t obj, int n)
{
    if (obj < OBJ_NOBJ)
        store_len[obj] = n < 0 ? -1 : n > (int)PLAT_STORE_MAX ? (int)PLAT_STORE_MAX : n;
}
__attribute__((used, visibility("default"))) uint32_t web_store_writes(void) { return store_writes; }
__attribute__((used, visibility("default"))) uint32_t web_nobj(void) { return OBJ_NOBJ; }
__attribute__((used, visibility("default"))) uint32_t web_store_max(void) { return PLAT_STORE_MAX; }

/* user break slots (the BREAK part's own loops, as tools/upload_breaks.py puts them on the FM-1):
 * the page decodes a file to mono 22050 Hz 16-bit into web_slot_pcm and hands it over one loop
 * (zone) at a time; it is IMA-encoded here exactly as the simulator's "slot" command does. A slot
 * holds what 80 KiB of flash holds on the device, all its loops together. */
#define WEB_SLOT_MAX (2u * (0x14000u - 512u))
static int16_t web_pcm[WEB_SLOT_MAX];
static char web_name[9];
__attribute__((used, visibility("default"))) int16_t *web_slot_pcm(void) { return web_pcm; }
__attribute__((used, visibility("default"))) uint32_t web_slot_max(void) { return WEB_SLOT_MAX; }
__attribute__((used, visibility("default"))) char *web_slot_namebuf(void) { return web_name; }
__attribute__((used, visibility("default"))) void web_slot_clear(int k)
{
    int z;
    if (k < 0 || k >= PLAT_NSLOTS)
        return;
    for (z = 0; z < PLAT_SLOT_ZONES; z++) {
        free(slot_data[k][z]);
        slot_data[k][z] = 0;
        slot_n[k][z] = 0;
    }
    slot_nz[k] = 0;
    slot_is_img[k] = 0;
    web_name[8] = 0;
    memcpy(slot_name[k], web_name, 9);                /* the name the page put in web_slot_namebuf */
}
/* loop z of slot k from the first n samples of web_slot_pcm: 0 = kept */
__attribute__((used, visibility("default"))) int web_slot_zone(int k, int z, uint32_t n, uint32_t rate)
{
    if (k < 0 || k >= PLAT_NSLOTS || z < 0 || z >= PLAT_SLOT_ZONES || !n)
        return -1;
    if (n > WEB_SLOT_MAX)
        n = WEB_SLOT_MAX;
    free(slot_data[k][z]);
    if (!(slot_data[k][z] = calloc(1, (n + 1) / 2 + 1)))
        return -1;
    ima_encode(web_pcm, n, slot_data[k][z]);
    slot_n[k][z] = n;
    slot_rate[k][z] = rate;
    if (z + 1 > slot_nz[k])
        slot_nz[k] = z + 1;
    return 0;
}
/* the slots changed: the break part reloads its loops (and the LOOPS page's names) */
__attribute__((used, visibility("default"))) void web_slots_changed(void) { engine_brk_loops(); }

/* Browser transport readback and composition callbacks. */
static uint64_t sync_ticks;
static int sync_tick_seen;
#ifdef X0X_BROWSER_COMPOSITION_TRANSACTIONS
static void live_transport(int, int);
#endif
void web_seq_transport(int playing, int from_top)
{
#ifdef X0X_BROWSER_COMPOSITION_TRANSACTIONS
    live_transport(playing, from_top);
#else
    (void)playing;
#endif
    if (from_top) {
        sync_ticks = 0;
        sync_tick_seen = 0;
    }
}
void web_seq_tick(uint32_t period_q8)
{
    (void)period_q8;
    if (sync_tick_seen)
        sync_ticks++;
    else
        sync_tick_seen = 1;
}
void web_slice_audio(uint32_t n) { (void)n; }
__attribute__((used, visibility("default"))) float web_seq_bpm(void) { return seq_tempo(&seq); }
__attribute__((used, visibility("default"))) int web_seq_playing(void) { return seq.playing; }
__attribute__((used, visibility("default"))) float web_seq_beat(void) { return (float)sync_ticks / 24.0f; }
__attribute__((used, visibility("default"))) void web_seq_set_bpm(float bpm) { if(isfinite(bpm)&&bpm>=20&&bpm<=275)seq.bpm=bpm; }
__attribute__((used, visibility("default"))) void web_seq_play(int on) { if(on)seq_start(&seq);else seq_stop(&seq); }

static uint32_t web_runtime_words[RUNTIME_DIAGNOSTIC_WORDS];
__attribute__((used,visibility("default"))) uint32_t *web_runtime_snapshot(int lane)
{return lane<0 || engine_runtime_snapshot((unsigned)lane,web_runtime_words)?0:web_runtime_words;}

#ifdef X0X_BROWSER_LEGACY_CONTROLS
#include "synth-browser.inc"
#include "modulation-browser.inc"
#include "constraints-browser.inc"
#include "performance-browser.inc"
#include "scoped-browser.inc"
#endif

#ifdef X0X_BROWSER_NATIVE_REVIEW
#include "native-review-browser.inc"
#endif

#ifdef X0X_BROWSER_MANUAL_PROTECTION
#include "manual-protection.inc"
#endif

#ifdef X0X_BROWSER_RHYTHM
/* Private stopped editor. Shared read scope is reserved for the future
 * synchronous composition dispatcher; it never grants mutation authority. */
static unsigned composition_read_scope;
static uint32_t composition_read_fingerprint;
static uint32_t composition_fingerprint(void){return composition_read_scope==2?composition_read_fingerprint:project_fingerprint();}
static uint32_t composition_read_state(void){uint32_t state=web_slice_control_state();return composition_read_scope?state&~1u:state;}
#include "rhythm-browser.inc"
#endif

#ifdef X0X_BROWSER_PROGRESSION
#include "progression-browser.inc"
#endif

#ifdef X0X_BROWSER_STRIP_REVIEW
#include "strip-preview.inc"
#endif

#ifdef X0X_BROWSER_DRUM_SEND_REVIEW
int engine_web_drum_value(unsigned lane,unsigned index){return lane<22?engine_sound_edit_read(lane,4,index):-1;}
#include "send-browser.inc"
#include "drum-preview.inc"
#endif

#ifdef X0X_BROWSER_COMPOSITION_VIEWS
#include "composition-views.inc"
#endif

#ifdef X0X_BROWSER_COMPOSITION_TRANSACTIONS
#include "composition-browser.inc"
#endif

#ifdef X0X_BROWSER_RECOVERY_INPUT
/* Read-only browser-host admission. UI dirty flags do not include encoders or
 * key/button transitions still waiting for the next native foreground scan. */
__attribute__((used,visibility("default"))) unsigned web_recovery_input_busy(void){
    unsigned state=(held_btn?1u:0u)|(held_keys?2u:0u);
    for(unsigned i=0;i<NE;i++)if(enc_acc[i])state|=4u;
    if(web_input_pending!=web_input_applied)state|=8u;
#ifdef X0X_INPUT_EVENT_DELIVERY
    if(host_input_events.w!=host_input_events.r)state|=16u;
#endif
    return state;
}
#endif
#ifdef X0X_BROWSER_USER_SLOTS
#include "user-slot-browser.inc"
#endif

#ifdef X0X_BROWSER_EUCLIDEAN_SESSION
#include "euclidean-session-browser.inc"
#endif

#ifdef X0X_BROWSER_EUCLIDEAN_GROUP_SESSION
#include "euclidean-group-browser.inc"
#ifdef X0X_BROWSER_NATIVE_GROUP_SESSION
#include "native-group-browser.inc"
#include "group-wire-browser.inc"
#endif
#endif

#ifdef X0X_BROWSER_LIVE_REMOTE
#include "live-remote-browser.inc"
#endif

