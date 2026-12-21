#ifdef X0X_RX_TIMESTAMP_INTEGRATION
#include "../seq/clock_stamp_bridge.h"
#endif
/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine; see engine.h. */
#include "engine.h"
#include "../dsp/control_size.h"
#include "../seq/rate_families.h"
#include "x0x.h" /* canonical project declaration for bounded MIDI intent commits */
#ifdef X0X_POOL_REBALANCE
#define LIVE_STATE_STORAGE __attribute__((aligned(4)))
#else
#define LIVE_STATE_STORAGE X0X_POOL
#endif
#ifdef X0X_ARP_PROTOTYPE
#define ARP_MAIN_COLD POLY_COLD
#else
#define ARP_MAIN_COLD
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#include <string.h>
/* Shared cold project codecs avoid duplicated validation at every caller. */
POLY_COLD int synth_fold_valid(unsigned c){return !c || ((c&0x8000u) && (c&127u)<=((c>>7)&127u));}
static POLY_COLD int synth_prefix_valid(const synth_project *p,unsigned version,unsigned bytes){return p && p->magic==0x314e5953u && p->version==version && p->bytes==bytes && !p->reserved && (!p->phase_a || (p->phase_a&0x8000u));}
#ifdef X0X_ARP_PROTOTYPE
static const arp_project arp_factory[2]={{0,{36,43,48,55},0},{0,{72,79,84,91},0}};
POLY_COLD void synth_arp_defaults(synth_project *p){memcpy(p->arp,arp_factory,sizeof p->arp);}
POLY_COLD int synth_arp_is_default(const synth_project *p){return !memcmp(p->arp,arp_factory,sizeof p->arp);}
POLY_COLD int synth_project_v2_valid(const synth_project *p){return synth_prefix_valid(p,2,16)&&synth_fold_valid(p->fold[0])&&synth_fold_valid(p->fold[1]);}
#ifdef X0X_MODULATION_PROJECT
POLY_COLD int synth_project_v3_valid(const synth_project *p){
 if(!synth_prefix_valid(p,3,28)||!synth_fold_valid(p->fold[0])||!synth_fold_valid(p->fold[1]))return 0;
 for(unsigned part=0;part<2;part++){if(p->arp[part].enabled>1||p->arp[part].reserved)return 0;for(unsigned i=0;i<4;i++)if(p->arp[part].note[i]>127)return 0;}return 1;
}
#endif
#endif
POLY_COLD void synth_project_defaults(synth_project *p){p->magic=0x314e5953u;p->version=
#ifdef X0X_SCOPED_LOCKS_PROJECT
6;
#else
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
5;
#else
#ifdef X0X_MODULATION_PROJECT
4;
#else
#ifdef X0X_ARP_PROTOTYPE
3;
#else
2;
#endif
#endif
#endif
#endif
p->bytes=sizeof *p;p->phase_a=p->reserved=p->fold[0]=p->fold[1]=0;
#ifdef X0X_ARP_PROTOTYPE
synth_arp_defaults(p);
#endif
#ifdef X0X_MODULATION_PROJECT
for(unsigned part=0;part<2;part++)mod_config_defaults(&p->modulation[part]);
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
nc_defaults(&p->constraints);
#ifdef X0X_SCOPED_LOCKS_PROJECT
sl_defaults(&p->locks);
#endif
#endif
#endif
}
POLY_COLD int synth_project_valid(const synth_project *p){
 if(!synth_prefix_valid(p,
#ifdef X0X_SCOPED_LOCKS_PROJECT
6,
#else
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
5,
#else
#ifdef X0X_MODULATION_PROJECT
4,
#else
#ifdef X0X_ARP_PROTOTYPE
3,
#else
2,
#endif
#endif
#endif
#endif
sizeof *p)||!synth_fold_valid(p->fold[0])||!synth_fold_valid(p->fold[1]))return 0;
#ifdef X0X_ARP_PROTOTYPE
 for(unsigned part=0;part<2;part++){if(p->arp[part].enabled>1||p->arp[part].reserved)return 0;for(unsigned i=0;i<4;i++)if(p->arp[part].note[i]>127)return 0;}
#endif
#ifdef X0X_MODULATION_PROJECT
 for(unsigned part=0;part<2;part++)if(!mod_config_valid(&p->modulation[part]))return 0;
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 if(!nc_valid(&p->constraints))return 0;
#ifdef X0X_SCOPED_LOCKS_PROJECT
 if(!sl_valid(&p->locks))return 0;
#endif
#endif
#endif
 return 1;
}
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#ifdef X0X_SCOPED_LOCKS_PROJECT
static POLY_COLD int synth_old_body_valid(const synth_project *p,unsigned bytes){
 if(!synth_fold_valid(p->fold[0])||!synth_fold_valid(p->fold[1]))return 0;
 for(unsigned part=0;part<2;part++){if(p->arp[part].enabled>1||p->arp[part].reserved)return 0;for(unsigned i=0;i<4;i++)if(p->arp[part].note[i]>127)return 0;if(!mod_config_valid(&p->modulation[part]))return 0;}
 return bytes<184u||nc_valid(&p->constraints);
}
POLY_COLD int synth_project_v4_valid(const synth_project *p){return synth_prefix_valid(p,4,172)&&synth_old_body_valid(p,172);}
POLY_COLD int synth_project_v5_valid(const synth_project *p){return synth_prefix_valid(p,5,184)&&synth_old_body_valid(p,184);}
#else
POLY_COLD int synth_project_v4_valid(const synth_project *p){
 if(!synth_prefix_valid(p,4,172))return 0;synth_project copy;memset(&copy,0,sizeof copy);memcpy(&copy,p,172);copy.version=5;copy.bytes=sizeof copy;nc_defaults(&copy.constraints);return synth_project_valid(&copy);
}
#endif
#endif
POLY_COLD int synth_fold_is_default(const synth_project *p){return !p->fold[0] && !p->fold[1];}
POLY_COLD int synth_project_is_default(const synth_project *p){return synth_project_valid(p) && !p->phase_a && synth_fold_is_default(p)
#ifdef X0X_ARP_PROTOTYPE
 && synth_arp_is_default(p)
#endif
#ifdef X0X_MODULATION_PROJECT
 && mod_config_is_default(&p->modulation[0]) && mod_config_is_default(&p->modulation[1])
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 && nc_is_default(&p->constraints)
#ifdef X0X_SCOPED_LOCKS_PROJECT
 && sl_is_default(&p->locks)
#endif
#endif
#endif
 ;}
POLY_COLD int synth_project_v1_valid(const synth_project *p){return synth_prefix_valid(p,1,12);}
POLY_COLD void performance_project_defaults(performance_project *p){for(unsigned i=0;i<sizeof *p;i++)((uint8_t *)p)[i]=0;p->magic=PERFORMANCE_PROJECT_MAGIC;p->version=1;p->bytes=sizeof *p;mc_config_defaults(&p->config);}
POLY_COLD int performance_project_valid(const performance_project *p){return p && p->magic==PERFORMANCE_PROJECT_MAGIC && p->version==1 && p->bytes==sizeof *p && p->enabled<=1 && !p->reserved && mc_config_valid(&p->config) && !p->config.group[24] && !p->config.lane_fade[24];}
POLY_COLD int performance_project_is_default(const performance_project *p){performance_project d;performance_project_defaults(&d);for(unsigned i=0;i<sizeof d;i++)if(((const uint8_t *)p)[i]!=((const uint8_t *)&d)[i])return 0;return 1;}
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
#include "performance_bridge.h"
#include "performance_readback.h"
#include "performance_settings.h"
#ifdef X0X_NAMED_GROUPS
typedef struct {mc_config config;uint8_t name[GN_GROUPS][GN_WIDTH];} performance_history_entry;
#else
typedef mc_config performance_history_entry;
#endif
static struct {performance_history_entry undo[PCS_HISTORY],redo[PCS_HISTORY];uint32_t nu,nr;} performance_history X0X_LIVE_CONTROL_STATE;
static performance_result performance_results[PR_SLOTS] LIVE_STATE_STORAGE;
static uint32_t performance_token X0X_LIVE_CONTROL_STATE;
static pb_state performance LIVE_STATE_STORAGE;
static volatile uint32_t performance_epoch X0X_POOL;
static uint32_t performance_applied_epoch X0X_POOL;
#endif
#include "plat.h"
#include "../dsp/drum909.h"
#include "../dsp/drum808.h"
#include "../dsp/bass303.h"
#include "../dsp/breaks.h"
#include "../dsp/fxbus.h"
#include "../dsp/master.h"
#include "../dsp/fastmath.h"
#include "../dsp/phase303b.h"

#define POOL X0X_POOL
static POOL uint16_t rate_units[25];

/* time per stage of the render, in plat_cycles() units (the CPU's cycles, or the 24 MHz timer):
 * running totals (wrapping; the PERF screen takes differences) and the frames rendered. */
volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
typedef char slow_stage_profiler_has_eight[(ENG_PROF_N==8)?1:-1];
#define PROF_T(v) uint32_t v = plat_cycles()
#define PROF_ADD(k, t0) (eng_prof[k] += plat_cycles() - (t0))

/* ---------------------------------------------------------------- state --- */
seq_t seq;
#include "slow_block_diag.inc"
void engine_slow_block_begin(uint32_t start)
{
    uint32_t patterns=0;
    for(unsigned p=0;p<5;p++)patterns|=((uint32_t)seq.ppat[p]&31u)<<(5*p);
    if(seq.playing)patterns|=SBD_PLAYING;
    if(seq.req_start||seq.req_cont)patterns|=SBD_START_PENDING;
    slow_block_begin(start,patterns,seq.transport_epoch);
}
volatile uint8_t eng_step[NTRACKS];
volatile uint16_t eng_peak[NPARTS];
volatile uint8_t eng_hit[NKIT][NDRUM];
#ifdef X0X_SCOPED_LOCKS_PROJECT
/* Same scope ring and ownership; place its512 bytes in the zeroed pool so
 * canonical saved locks and their Undo shadow fit both original RAM regions. */
int16_t eng_scope[SCOPE_N] X0X_POOL;
#else
int16_t eng_scope[SCOPE_N];
#endif
volatile uint32_t eng_scope_w X0X_POOL;
static pattern_freeze_t variation_capture X0X_POOL;

static drum909_t d909 POOL;
static drum808_t d808 POOL;
static uint8_t kick_next[HK_COUNT] POOL,kick_sample_valid POOL, kick_preset_hold POOL;

static bass303_t b303[NBASS] LIVE_STATE_STORAGE;
#ifdef X0X_MODULATION_PROTOTYPE
#include "modulation.h"
#ifdef X0X_MODULATION_PROJECT
POLY_COLD void mod_config_defaults(mod_config *c){mod_defaults(c);}
POLY_COLD int mod_config_valid(const mod_config *c){return mod_valid(c);}
POLY_COLD int mod_config_is_default(const mod_config *c){mod_config d;mod_defaults(&d);return c&&!memcmp(c,&d,sizeof d);}
#endif
static mod_config modulation_config[2][2] LIVE_STATE_STORAGE;
static mod_runtime modulation_state[2] X0X_LIVE_CONTROL_STATE;
static volatile uint32_t modulation_generation[2] POOL;
static uint32_t modulation_seen[2] POOL;
static volatile uint8_t modulation_bank[2] POOL;
static uint8_t modulation_note[2] POOL;
static uint32_t modulation_events[2] POOL;
static void modulation_note_on(bass303_t *,int,int,int);
static void modulation_step_event(unsigned);
#define slot_note_on(b,n,a,s) modulation_note_on(b,n,a,s)
#endif
#ifdef X0X_MAIN_SAMPLER_STATE_FREE
#ifndef X0X_MAIN_SAMPLER_SEPARATION
#error State-free sampler compatibility requires main sampler separation
#endif
#else
static breaks_t brk POOL;
#endif
static fxbus_t fx POOL;
static master_t mst;
#define DLY_LEN 88200
static int16_t dly_buf[DLY_LEN] POOL;
#ifndef X0X_MAIN_SAMPLER_STATE_FREE
static volatile uint8_t brk_hold;      /* main loop is rewriting the break loops: ISR leaves it alone */
#endif
static motion_t mot;
static const sound_t *mot_base_snd;    /* the knobs' own values (the project's mirror) */
static uint8_t mot_playing;
static volatile uint8_t mot_on = 1;
static uint8_t mot_was_on = 1;
void engine_motion_enable(int on) { mot_on = (uint8_t)(on != 0); }   /* the ISR releases the knobs */
static volatile uint8_t mot_release_req;
void engine_motion_reset(void) { mot_release_req = 1; }   /* lanes changed under it (undo): knobs back */

/* overload guard: past the CPU (a block over 92%, or 85% on average) the two 303s drop their
 * oversampling (~12% of the CPU: a little aliasing on bright notes) and the 808's voices end at
 * -50 dB instead of -90 (~2%); after 3 s back under 65% both return. The platform reports each
 * block's load after rendering it (engine_load, same context as engine_render); the change is
 * made at the start of the next block. Off during the PERF test, which measures the full cost. */
#define GUARD_ON_LAST 92u
#define GUARD_ON_AVG 85u
#define GUARD_OFF 65u
#define GUARD_CALM_FRAMES (3u * 44100u)
extern float drum808_quiet;
static uint8_t guard_on, guard_applied, guard_enabled = 1;
static uint32_t guard_avg_q8, guard_calm;
volatile uint32_t eng_guard_count;
void engine_guard_enable(int on) { guard_enabled = (uint8_t)(on != 0); }
int engine_guard_active(void) { return guard_on; }
void engine_load(uint32_t pct, uint32_t frames)
{
    guard_avg_q8 = (guard_avg_q8 * 15u + pct * 256u) / 16u;
    if (!guard_enabled) {
        guard_on = 0;
        guard_calm = 0;
    } else if (!guard_on) {
        if (pct > GUARD_ON_LAST || guard_avg_q8 > GUARD_ON_AVG * 256u) {
            guard_on = 1;
            guard_calm = 0;
            eng_guard_count++;
        }
    } else if (pct >= GUARD_OFF || guard_avg_q8 >= GUARD_OFF * 256u) {
        guard_calm = 0;
    } else if ((guard_calm += frames) >= GUARD_CALM_FRAMES) {
        guard_on = 0;
    }
}
/* Rare state change stays outside the render caller; unchanged fast-path check
 * remains inline. Report this callee separately from engine_render's static gate. */
__attribute__((noinline)) static void guard_update(void)
{
    int k;
    guard_applied = guard_on;
    for (k = 0; k < NBASS; k++)
        bass303_set_lite(&b303[k],guard_on);
    drum808_quiet = guard_on ? 3.2e-3f : 3.2e-5f;
}
static inline void guard_apply(void)
{
    if (guard_on != guard_applied) guard_update();
}

/* mixer: per part Level, Rev send, Dly send (a drum machine's add to its voices' own sends) */
static const 
#ifdef X0X_PARAM_DICTIONARY
x0x_param_t MIX_P[MX_NPARAMS] ={{1870,43},{4169,42},{4093,42},{4153,80}};
#else
x0x_param_t MIX_P[MX_NPARAMS] = {{"LEVEL", 127, 100, 0}, {"REV", 127, 0, 0}, {"DLY", 127, 0, 0},
                                               {"PAN", 127, 64, 0}};
#endif

static const char *const PART_NAMES[NPARTS] = {"PS-909", "PS-808", "303 A", "303 B", "BREAK"};
static float mix_level[NPARTS] POOL;
static float mix_rev[NPARTS] POOL, mix_dly[NPARTS] POOL;
/* pan: a balance law. Centre is full level on both sides (a centred mix is the mono one exactly);
 * turning toward a side fades the other out along a quarter cosine, the near side stays at 1 */
static float mix_pl[NPARTS] POOL, mix_pr[NPARTS] POOL;

/* ------------------------------------------------------- command queue --- */
/* uint32 commands, single producer (main loop) / single consumer (audio ISR):
 * type:4 | a:8 | b:8 | c:12 */
enum { C_PHASE = 7, C_PARAM_T0 = 0, C_DRUM = 8, C_BON, C_BOFF, C_BRK, C_LANE, C_STRIP, C_ARR, C_ARR_QUEUE };
#define CQ 1024u
static uint32_t cq[CQ];
/* Same zeroed RAM and aligned publication semantics; small cursor metadata
 * uses 8 bytes of existing pool reserve, preserving its >=8KiB spare gate. */
static volatile uint32_t cq_w POOL, cq_r POOL;
static sound_strip_config_t strip_cfg[25];
static sound_strip_t mono_strip[3] POOL; /* 303 A/B and BREAK; existing mono buffers */
static sound_strip_meter_t mono_strip_meter[3] POOL;
/* Once per outer block, after prior core2 job has joined, before its next dispatch. */
__attribute__((noinline)) static void strip_block_begin(uint32_t dirty)
{
    int i;
    for (i = 0; i < 11; i++) {
        if (dirty & (1u << i)) drum909_strip_set(&d909,i,&strip_cfg[i]);
        if (dirty & (1u << (i+11))) drum808_strip_set(&d808,i,&strip_cfg[i+11]);
    }
    for (i = 0; i < 3; i++) {
        if (dirty & (1u << (i+22))) sound_strip_set(&mono_strip[i],&strip_cfg[i+22]);
        sound_strip_meter_clear(&mono_strip_meter[i]);
    }
    drum909_strip_meter_clear(&d909); drum808_strip_meter_clear(&d808);
}
__attribute__((noinline)) static void mono_strip_process(int strip, float *buf, uint32_t n)
{
    sound_strip_meter_t m;
    if (sound_strip_bypassed(&mono_strip[strip])) return;
    sound_strip_process(&mono_strip[strip],buf,buf,n,&m);
    sound_strip_meter_merge(&mono_strip_meter[strip],&m);
}
typedef char arrangement_block_has_six_bytes[(NTRACKS == 5 && sizeof(song_bar_t) == 6) ? 1 : -1];

ARP_MAIN_COLD int engine_clock_request(uint32_t protocol,unsigned role,unsigned source,unsigned policy,uint32_t *generation){
    uint32_t saved,w,g;
    if(protocol!=CLOCK_PROTOCOL || role>CLOCK_FOLLOW || source>2 || policy || (role!=CLOCK_FOLLOW && source))return -1;
    saved=plat_control_enter();w=cq_w;g=seq.clock.generation;
    if(w!=cq_r || seq.clock.pending || (seq.clock.flags&CLOCK_RETIRED) || g==UINT32_MAX){plat_control_leave(saved);return -2;}
    g++;
    cq[w%CQ]=((uint32_t)C_ARR<<28)|(3u<<20)|((role|(source<<2))<<12)|(g&4095u);
    cq[(w+1)%CQ]=((uint32_t)C_ARR<<28)|(4u<<20)|(((g>>12)&255u)<<12)|(g>>20);
    __asm__ volatile("" ::: "memory");cq_w=w+2;
    if(generation)*generation=g;
    plat_control_leave(saved);return 0;
}
ARP_MAIN_COLD int engine_clock_source_retire(uint32_t protocol,unsigned source,uint32_t *generation){
    uint32_t saved,w,g;
    if(protocol!=CLOCK_PROTOCOL || source>2)return -1;
    saved=plat_control_enter();w=cq_w;g=seq.clock.generation;
    if(w!=cq_r || seq.clock.pending || (seq.clock.flags&CLOCK_RETIRED) || g==UINT32_MAX){plat_control_leave(saved);return -2;}
    g++;
    cq[w%CQ]=((uint32_t)C_ARR<<28)|(5u<<20)|(source<<12)|(g&4095u);
    cq[(w+1)%CQ]=((uint32_t)C_ARR<<28)|(4u<<20)|(((g>>12)&255u)<<12)|(g>>20);
    __asm__ volatile("" ::: "memory");cq_w=w+2;
    if(generation)*generation=g;
    plat_control_leave(saved);return 0;
}
ARP_MAIN_COLD int engine_clock_status(uint32_t protocol,uint32_t words[10]){
    uint32_t saved;
    if(protocol!=CLOCK_PROTOCOL || !words)return -1;
    saved=plat_control_enter();
    words[0]=CLOCK_PROTOCOL;words[1]=seq.clock.generation;words[2]=seq.clock.role_source&3u;words[3]=seq.clock.role_source>>2;
    words[4]=seq.clock.pending?CLOCK_TRANSITION:seq.clock.state==CLOCK_LOST?CLOCK_LOST:seq.playing?CLOCK_RUNNING:seq.clock.state;
    words[5]=seq.clock.tick_lo;words[6]=seq.clock.tick_hi;words[7]=seq.clock.age;words[8]=seq.clock.flags;words[9]=seq.clock.pending;
    plat_control_leave(saved);return 0;
}
#ifdef X0X_FOLLOW_CONTROL
static uint8_t clock_input_restore;

int engine_clock_input_blocks(unsigned status)
{
    return seq.clock_input_off && (status==0xf8u || (status>=0xfau && status<=0xfcu));
}

ARP_MAIN_COLD int engine_clock_input_set(int enabled)
{
    uint32_t saved=plat_control_enter();
    int result=0;
    if(seq.playing || seq.req_start || seq.req_cont || seq.req_stop ||
       seq.transport_hold || seq.transport_stage || seq.clock.pending || cq_w!=cq_r)
        result=-2;
    else if(!!enabled==!!seq.clock_input_off){
        unsigned current=seq.clock.role_source;
        unsigned restore=clock_input_restore;
        result=engine_clock_request(CLOCK_PROTOCOL,
            enabled?(restore&3u):CLOCK_STANDALONE,enabled?(restore>>2):0,0,0);
        if(!result && !enabled){
            clock_input_restore=(current&3u)==CLOCK_STANDALONE?CLOCK_LEGACY:(uint8_t)current;
            seq.clock_input_off=1;
        }
    }
    plat_control_leave(saved);
    return result;
}

ARP_MAIN_COLD int engine_follow_request(uint32_t generation,uint32_t epoch,unsigned old_role_source,unsigned role,uint32_t *accepted){
 uint32_t saved=plat_control_enter(),a[13];int rc;
 if(accepted)*accepted=0;
 if(!accepted||(role!=CLOCK_LEGACY&&role!=CLOCK_FOLLOW))rc=-1;
 else if(generation!=seq.clock.generation||epoch!=seq.transport_epoch||old_role_source!=seq.clock.role_source)rc=-3;
 else {
  engine_audio_status_snapshot(a);
  if(seq.clock_input_off||a[2]||!a[10]||a[11]||a[12]||cq_w!=cq_r||seq.clock.pending||(seq.clock.flags&CLOCK_RETIRED))rc=-2;
  else rc=engine_clock_request(CLOCK_PROTOCOL,role,0,0,accepted);
 }
 plat_control_leave(saved);return rc;
}
ARP_MAIN_COLD void engine_follow_snapshot(uint32_t w[16]){
 uint32_t saved=plat_control_enter(),a[13];engine_clock_status(CLOCK_PROTOCOL,w);engine_audio_status_snapshot(a);
 w[10]=X0X_FIRMWARE_ID;w[11]=seq.transport_epoch;w[12]=a[2];w[13]=a[11];w[14]=a[12];w[15]=cq_w-cq_r;
 plat_control_leave(saved);
}
#endif

static int cq_put(uint32_t type, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t w = cq_w;
    if (w - cq_r >= CQ)
        return 0;                      /* new control API checks capacity before mirror mutation */
    cq[w % CQ] = (type << 28) | ((a & 0xFFu) << 20) | ((b & 0xFFu) << 12) | (c & 0xFFFu);
    __asm__ volatile("" ::: "memory");
    cq_w = w + 1;
    return 1;
}

#ifdef X0X_SYNTH_FADE_PROTOTYPE
/* Private queue subcommand; not a MIDI CC or wire protocol assignment.
 * Single main producer only. No project mirrors or DSP state changed here.
 * Result:1 queued,0 full,-1 invalid,-2 unavailable. */
POLY_COLD int engine_performance_request(unsigned op,unsigned index,unsigned state){
 uint32_t saved,w;int result;
 if(op>2 || state>1 || (op<2?index>=24:index>=MC_GROUPS))return -1;
 saved=plat_control_enter();
 w=cq_w;
 if(performance_epoch==UINT32_MAX || performance_epoch!=performance_applied_epoch || seq.transport_hold || seq.transport_stage || pb_clock_blocked(&performance,&seq))result=-3;
 else if(!performance.enabled)result=-2;
 else if(CQ-(w-cq_r)<3)result=0;
 else{
  cq[w%CQ]=((uint32_t)C_ARR<<28)|(240u<<20)|(op<<12)|index|(state<<8);
  cq[(w+1)%CQ]=performance_epoch;
  cq[(w+2)%CQ]=seq.clock.generation;
  __asm__ volatile("" ::: "memory");cq_w=w+3;result=1;
 }
 plat_control_leave(saved);return result;
}
static POLY_COLD void performance_retire_results(void){
 for(unsigned i=0;i<PR_SLOTS;i++)if(performance_results[i].status==PR_QUEUED){performance_results[i].status=PR_STALE;performance_results[i].tick=performance.tick;}
}
POLY_COLD int engine_performance_submit(unsigned op,unsigned index,unsigned state,uint32_t *token){
 if(!token)return -1;
 uint32_t saved=plat_control_enter();*token=0;
 if(performance_token==UINT32_MAX){plat_control_leave(saved);return -4;}
 uint32_t id=++performance_token,w=cq_w;*token=id;
 performance_result *r=&performance_results[id%PR_SLOTS];
 r->token=id;r->op=op;r->index=index;r->state=state;r->epoch=performance_epoch;r->clock=seq.clock.generation;r->tick=performance.tick;
 int rc;
 if(op==3){r->status=PR_UNSUPPORTED;rc=-5;}
 else if(op>2 || state>1 || (op<2?index>=24:index>=MC_GROUPS)){r->status=PR_INVALID;rc=-1;}
 else if(performance_epoch==UINT32_MAX || performance_epoch!=performance_applied_epoch || seq.transport_hold || seq.transport_stage){r->status=PR_STALE;rc=-3;}
 else if(pb_clock_blocked(&performance,&seq)){r->status=PR_HELD;rc=-3;}
 else if(!performance.enabled){r->status=PR_UNAVAILABLE;rc=-2;}
 else if(CQ-(w-cq_r)<4){r->status=PR_FULL;rc=0;}
 else{
  cq[w%CQ]=((uint32_t)C_ARR<<28)|(241u<<20)|(op<<12)|index|(state<<8);
  cq[(w+1)%CQ]=performance_epoch;cq[(w+2)%CQ]=seq.clock.generation;cq[(w+3)%CQ]=id;
  r->status=PR_QUEUED;__asm__ volatile("" ::: "memory");cq_w=w+4;rc=1;
 }
 plat_control_leave(saved);return rc;
}
POLY_COLD int engine_performance_submit_guarded(unsigned op,unsigned index,unsigned state,uint32_t expected_epoch,uint32_t expected_clock,uint32_t *token){
 if(!token)return -1;uint32_t saved=plat_control_enter();int rc;
 if(expected_epoch!=performance_epoch || expected_clock!=seq.clock.generation){*token=0;rc=-6;}
 else rc=engine_performance_submit(op,index,state,token);
 plat_control_leave(saved);return rc;
}
POLY_COLD int engine_performance_submit_routed(unsigned op,unsigned index,unsigned state,uint32_t epoch,uint32_t clock,const performance_route_guard *guard,uint32_t *token){
 if(!token)return -1;*token=0;uint32_t saved=plat_control_enter();int rc;
 if(!guard || !guard->current || guard->current(guard->ctx,guard->source,guard->route)!=1)rc=-7;
 else if(epoch!=performance_epoch || clock!=seq.clock.generation)rc=-6;
 else rc=engine_performance_submit(op,index,state,token);
 plat_control_leave(saved);return rc;
}
POLY_COLD int engine_performance_result(uint32_t token,performance_result *out){
 if(!token || !out)return -1;
 uint32_t saved=plat_control_enter();int rc;
 if(performance_results[token%PR_SLOTS].token==token){*out=performance_results[token%PR_SLOTS];rc=0;}
 else{memset(out,0,sizeof *out);out->token=token;rc=token>performance_token?1:2;}
 plat_control_leave(saved);return rc;
}
POLY_COLD int engine_performance_readback(performance_readback *out){
 if(!out)return -1;uint32_t saved=plat_control_enter();
 out->version=PR_VERSION;out->enabled=performance.enabled;out->playing=seq.playing;
 out->current_causes=pb_hold_causes(&performance,&seq);out->latched_causes=performance.hold_reasons;
 out->held=performance.clock_held || out->current_causes!=0;out->tick=performance.tick;
 out->epoch=performance_epoch;out->clock=seq.clock.generation;out->run_epoch=seq.fade_run_epoch;
 out->manual_mask=performance.controls.manual_mask;out->solo_mask=performance.controls.solo_mask;
 out->desired_groups=performance.controls.desired_group_mask;out->pending_groups=performance.controls.pending_group_mask;
 out->queue_words=cq_w-cq_r;out->last_token=performance_token;plat_control_leave(saved);return 0;
}
static void performance_finish(uint32_t token,unsigned status){
 performance_result *r=&performance_results[token%PR_SLOTS];
 if(r->token==token && r->status==PR_QUEUED){r->status=status;r->tick=performance.tick;}
}
static void performance_reset_from_project(void){
 pb_init(&performance);
 if(performance_project_valid(&proj.performance)){performance.config=proj.performance.config;performance.enabled=proj.performance.enabled;}
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 if(auto_project_valid(&proj.automatic)){
  performance.automatic.config=proj.automatic.config;
  for(unsigned lane=0;lane<24;lane++)if(proj.automatic.config.lane[lane]&128u)performance.automatic.enabled_mask|=UINT32_C(1)<<lane;
 }
#endif
}
#ifdef X0X_AUTO_BREAK_PROTOTYPE
static struct {cab_config undo[PCS_HISTORY],redo[PCS_HISTORY];uint32_t nu,nr;} automatic_history X0X_LIVE_CONTROL_STATE;
#endif
static void performance_history_clear(void){
 memset(&performance_history,0,sizeof performance_history);
#ifdef X0X_AUTO_BREAK_PROTOTYPE
 memset(&automatic_history,0,sizeof automatic_history);
#endif
}
static POLY_COLD void performance_config_push(performance_history_entry *stack,uint32_t *count,const mc_config *c){
 if(*count==PCS_HISTORY){for(unsigned i=0;i<PCS_HISTORY-1u;i++)stack[i]=stack[i+1];(*count)--;}
 #ifdef X0X_NAMED_GROUPS
 stack[*count].config=*c;memcpy(stack[*count].name,proj.group_names.name,sizeof proj.group_names.name);(*count)++;
 #else
 stack[(*count)++]=*c;
 #endif
}
static int performance_envelope_busy(const mc_envelope *e){
 uint32_t elapsed=performance.tick-e->start;
 return e->from!=e->to && e->duration && (elapsed>0x7fffffffu || elapsed<e->duration);
}
#ifdef X0X_PERFORMANCE_MOTION_READBACK
POLY_COLD int engine_performance_motion_readback(performance_motion_readback *out){
 if(!out)return -1;
 uint32_t saved=plat_control_enter();
 if(performance_applied_epoch!=performance_epoch){plat_control_leave(saved);return -2;}
 engine_performance_readback(&out->state);
 out->version=PMR_VERSION;out->bytes=sizeof *out;
 out->applied_clock=performance.clock_seen?performance.clock_generation:0;
 out->applied_run_epoch=performance.run_epoch;out->fraction=performance.fraction;out->moving_mask=0;
 for(unsigned lane=0;lane<PMR_PARTS;lane++){
  const gr_state *gain=lane<22?&performance.drum[lane]:&performance.audio[lane-22];
  out->gain[lane]=gain->current;
  unsigned group=performance.config.group[lane];
  if(gain->remaining||performance_envelope_busy(&performance.controls.lane[lane])||
     (group&&performance_envelope_busy(&performance.controls.group[group-1])))out->moving_mask|=UINT32_C(1)<<lane;
 }
 for(unsigned group=0;group<MC_GROUPS;group++)out->launch_tick[group]=
  (performance.controls.pending_group_mask&(1u<<group))?performance.controls.pending_tick[group]:0;
 plat_control_leave(saved);return 0;
}
#endif
#ifdef X0X_PERFORMANCE_MOTION_WIRE
POLY_COLD int engine_performance_motion_context_locked(const performance_readback *state){
 return state&&performance_epoch==performance_applied_epoch&&state->epoch==performance_epoch&&state->clock==seq.clock.generation&&state->run_epoch==seq.fade_run_epoch;
}
#endif
static POLY_COLD int performance_config_guard(uint32_t epoch,uint32_t clock){
 if(epoch!=performance_epoch || performance_applied_epoch!=performance_epoch || clock!=seq.clock.generation)return PCS_STALE;
 if(performance_epoch==UINT32_MAX)return PCS_EXHAUSTED;
 if(seq.playing || seq.req_start || seq.req_cont || seq.req_stop || seq.transport_hold || seq.transport_stage || cq_w!=cq_r || pb_clock_blocked(&performance,&seq) || performance.controls.pending_group_mask)return PCS_BUSY;
 for(unsigned v=0;v<24;v++){
  const gr_state *g=v<22?&performance.drum[v]:&performance.audio[v-22];
  if(g->remaining || performance_envelope_busy(&performance.controls.lane[v]))return PCS_BUSY;
 }
 for(unsigned g=0;g<MC_GROUPS;g++)if(performance_envelope_busy(&performance.controls.group[g]))return PCS_BUSY;
 return PCS_OK;
}
#ifdef X0X_NAMED_GROUPS
static POLY_COLD int performance_config_finish(uint32_t saved,int changed,int rc){
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
}
#endif
#ifdef X0X_AUTO_BREAK_PROTOTYPE
static POLY_COLD void automatic_push(cab_config *stack,uint32_t *count,const cab_config *config){
 if(*count==PCS_HISTORY){for(unsigned i=0;i<PCS_HISTORY-1u;i++)stack[i]=stack[i+1];(*count)--;}
 stack[(*count)++]=*config;
}
static POLY_COLD void automatic_commit(const cab_config *config){
 performance.automatic.config=*config;proj.automatic.config=*config;uint32_t mask=0;
 for(unsigned lane=0;lane<24;lane++)if(config->lane[lane]&128u)mask|=UINT32_C(1)<<lane;
 performance.automatic.enabled_mask=mask;
 performance_epoch++;performance_applied_epoch=performance_epoch;performance_retire_results();
}
POLY_COLD int engine_auto_break_read(auto_break_readback *out){
 if(!out)return PCS_INVALID;uint32_t saved=plat_control_enter();
 if(performance_applied_epoch!=performance_epoch){plat_control_leave(saved);return PCS_STALE;}
 memset(out,0,sizeof *out);out->version=1;out->epoch=performance_epoch;out->clock=seq.clock.generation;
 out->undo_count=automatic_history.nu;out->redo_count=automatic_history.nr;
 out->enabled_mask=performance.automatic.enabled_mask;out->active_mask=performance.automatic.mask&0xffffffu;
 out->playing=seq.playing;out->held=pb_clock_blocked(&performance,&seq)!=0;
 out->position_lo=(uint32_t)performance.automatic.position;out->position_hi=(uint32_t)(performance.automatic.position>>32);
 out->config=performance.automatic.config;plat_control_leave(saved);return PCS_OK;
}
POLY_COLD int engine_auto_break_set(unsigned lane,unsigned enabled,unsigned section,unsigned duration,uint32_t epoch,uint32_t clock){
 if(lane>=24 || enabled>1 || section>2 || duration>=11)return PCS_INVALID;
 uint32_t saved=plat_control_enter();int changed=0,rc=performance_config_guard(epoch,clock);
 if(!rc){cab_config next=performance.automatic.config;cab_set(&next,lane,enabled,section,duration);
  if(memcmp(&next,&performance.automatic.config,sizeof next)){
   automatic_push(automatic_history.undo,&automatic_history.nu,&performance.automatic.config);automatic_history.nr=0;
   automatic_commit(&next);changed=1;
  }
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
static POLY_COLD int automatic_history_move(int redo,uint32_t epoch,uint32_t clock){
 uint32_t saved=plat_control_enter();int changed=0,rc=performance_config_guard(epoch,clock);
 if(!rc){
  uint32_t *from_count=redo?&automatic_history.nr:&automatic_history.nu,*to_count=redo?&automatic_history.nu:&automatic_history.nr;
  cab_config *from=redo?automatic_history.redo:automatic_history.undo,*to=redo?automatic_history.undo:automatic_history.redo;
  if(!*from_count)rc=PCS_EMPTY;
  else{automatic_push(to,to_count,&performance.automatic.config);automatic_commit(&from[--(*from_count)]);changed=1;}
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
int engine_auto_break_undo(uint32_t epoch,uint32_t clock){return automatic_history_move(0,epoch,clock);}
int engine_auto_break_redo(uint32_t epoch,uint32_t clock){return automatic_history_move(1,epoch,clock);}
#endif

static POLY_COLD void performance_config_commit(const mc_config *config){
 performance.config=*config;performance.config_rebase=1;
 proj.performance.config=*config;proj.performance.enabled=performance.enabled;
 performance_epoch++;performance_applied_epoch=performance_epoch;performance_retire_results();
}
POLY_COLD int engine_performance_config_read(mc_config *out,performance_config_info *info){
 if(!out || !info)return PCS_INVALID;uint32_t saved=plat_control_enter();mc_config defaults;mc_config_defaults(&defaults);
 *out=performance.config;info->version=1;info->epoch=performance_epoch;info->undo_count=performance_history.nu;info->redo_count=performance_history.nr;
 info->changed_since_reset=memcmp(&defaults,&performance.config,sizeof defaults)!=0
#ifdef X0X_NAMED_GROUPS
 ||!gn_is_default(&proj.group_names)
#endif
 ;plat_control_leave(saved);return PCS_OK;
}
POLY_COLD int engine_performance_config_apply(const mc_config *config,uint32_t epoch,uint32_t clock){
 if(!mc_config_valid(config) || config->group[24] || config->lane_fade[24])return PCS_INVALID;
 uint32_t saved=plat_control_enter();int changed=0;int rc=performance_config_guard(epoch,clock);
 if(!rc && memcmp(config,&performance.config,sizeof *config)){
  performance_config_push(performance_history.undo,&performance_history.nu,&performance.config);performance_history.nr=0;performance_config_commit(config);changed=1;
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
static POLY_COLD int performance_config_history(int redo,uint32_t epoch,uint32_t clock){
 uint32_t saved=plat_control_enter();int changed=0;int rc=performance_config_guard(epoch,clock);
 if(!rc){
  uint32_t *from_count=redo?&performance_history.nr:&performance_history.nu,*to_count=redo?&performance_history.nu:&performance_history.nr;
  performance_history_entry *from=redo?performance_history.redo:performance_history.undo,*to=redo?performance_history.undo:performance_history.redo;
  if(!*from_count)rc=PCS_EMPTY;
  else{performance_config_push(to,to_count,&performance.config);
#ifdef X0X_NAMED_GROUPS
    --(*from_count);performance_config_commit(&from[*from_count].config);memcpy(proj.group_names.name,from[*from_count].name,sizeof proj.group_names.name);
#else
    performance_config_commit(&from[--(*from_count)]);
#endif
    changed=1;}
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
#ifdef X0X_NAMED_GROUPS
POLY_COLD int engine_performance_group_names_read(group_names_readback *out){
 if(!out)return PCS_INVALID;
 uint32_t saved=plat_control_enter();int rc=performance_applied_epoch==performance_epoch?PCS_OK:PCS_STALE;
 if(!rc){out->names=proj.group_names;out->epoch=performance_epoch;out->clock=seq.clock.generation;}
 plat_control_leave(saved);return rc;
}
POLY_COLD int engine_performance_group_name_set(unsigned group,const uint8_t value[GN_WIDTH],uint32_t epoch,uint32_t clock){
 if(group>=GN_GROUPS||!value)return PCS_INVALID;
 if(ui_group_name_editing())return PCS_BUSY;
 uint8_t next[GN_WIDTH];memcpy(next,value,GN_WIDTH);
 uint32_t saved=plat_control_enter();int changed=0,rc=performance_config_guard(epoch,clock);
 if(!rc){int edit=gn_change(&proj.group_names,group,next);
  if(edit<0)rc=PCS_INVALID;
  else if(edit){performance_config_push(performance_history.undo,&performance_history.nu,&performance.config);performance_history.nr=0;memcpy(proj.group_names.name[group],next,GN_WIDTH);performance_config_commit(&performance.config);changed=1;}
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
#endif
POLY_COLD int engine_performance_enable(unsigned enabled,uint32_t epoch,uint32_t clock){
 if(enabled>1)return PCS_INVALID;
 uint32_t saved=plat_control_enter();int changed=0,rc=performance_config_guard(epoch,clock);
 if(!rc && enabled!=performance.enabled){
  if(performance.controls.manual_mask || performance.controls.solo_mask || performance.controls.desired_group_mask)rc=PCS_BUSY;
  for(unsigned v=0;!rc && v<24;v++)if((v<22?performance.drum[v].current:performance.audio[v-22].current)!=1.0f)rc=PCS_BUSY;
  if(!rc){performance.enabled=(uint8_t)enabled;proj.performance.enabled=(uint8_t)enabled;performance.clock_seen=0;performance.was_playing=0;performance_epoch++;performance_applied_epoch=performance_epoch;changed=1;}
 }
 
#ifdef X0X_NAMED_GROUPS
 return performance_config_finish(saved,changed,rc);
#else
 plat_control_leave(saved);if(changed)ui_external_changed();return rc;
#endif

}
int engine_performance_config_undo(uint32_t epoch,uint32_t clock){return performance_config_history(0,epoch,clock);}
int engine_performance_config_redo(uint32_t epoch,uint32_t clock){return performance_config_history(1,epoch,clock);}
/* Main-only inside an existing stopped transport reservation. The audio
 * owner resets runtime at its next drain; no DSP mutation occurs here. */
POLY_COLD int engine_performance_invalidate(void){
 uint32_t saved=plat_control_enter();
 if(!seq.transport_hold || seq.playing){plat_control_leave(saved);return 0;}
 if(performance_epoch!=UINT32_MAX)performance_epoch++;
 performance_retire_results();performance_history_clear();
 plat_control_leave(saved);return 1;
}
/* Same-core audio-owner snapshot. No pointer to mutable controller storage
 * escapes this critical section. Does not prove physical cross-core timing. */
POLY_COLD int engine_performance_status(uint32_t words[8]){
 uint32_t saved;if(!words)return -1;saved=plat_control_enter();
 words[0]=performance.enabled;words[1]=performance.tick;
 words[2]=performance.controls.manual_mask;words[3]=performance.controls.solo_mask;
 words[4]=performance.controls.desired_group_mask;words[5]=performance.controls.pending_group_mask;
 words[6]=cq_w;words[7]=cq_r;plat_control_leave(saved);return 0;
}
static int performance_command(unsigned op,unsigned packed){
 unsigned index=packed&255u,state=packed>>8;
 if(!performance.enabled || state>1)return MC_INVALID;
 if(op==0 && index<24)return mc_manual(&performance.controls,&performance.config,index,state,performance.tick);
 else if(op==1 && index<24)return mc_solo(&performance.controls,&performance.config,index,state,performance.tick);
 else if(op==2 && index<MC_GROUPS)return mc_group(&performance.controls,&performance.config,index,state,performance.tick,0);
 return MC_INVALID;
}
#endif
uint32_t engine_queue_space(void) { return CQ - (cq_w - cq_r); }
uint32_t engine_queue_written(void) { return cq_w; }
uint32_t engine_queue_read(void) { return cq_r; }
/* Per-unit timing calibration; never copied into project or Undo data. */
void engine_timing_init(void) {
 uint32_t w[4]={0,0,0,3};plat_timing_load(w);
 timing_rate_state.stored_hz=w[0];timing_rate_state.generation=w[1];timing_rate_state.unit=w[2];timing_rate_state.record_status=w[3];
 timing_rate_activate(w[3]==0&&w[0]?w[0]:X0X_TIMING_RATE_HZ);
}
static int timing_busy(void) {
 return seq.playing||seq.req_stop||seq.req_start||seq.req_cont||seq.transport_hold||seq.transport_stage||seq.clock.pending||cq_w!=cq_r||!plat_midi_tx_idle();
}
void engine_timing_status(uint32_t w[10]) {
 uint32_t saved=plat_control_enter();
 w[0]=timing_rate_get();w[1]=timing_rate_state.stored_hz;w[2]=timing_rate_state.generation;w[3]=timing_rate_state.unit;w[4]=timing_rate_state.record_status;
 w[5]=43900;w[6]=44300;w[7]=X0X_TIMING_RATE_HZ;w[8]=(uint32_t)timing_busy();w[9]=1;
 plat_control_leave(saved);
}
static uint32_t timing_rescale(uint32_t v,uint32_t old,uint32_t next) {
 if(!v||v==UINT32_MAX)return v;
 uint64_t n=((uint64_t)v*next+old/2u)/old;return n>=UINT32_MAX?UINT32_MAX-1u:(uint32_t)n;
}
ARP_MAIN_COLD int engine_timing_update(uint32_t rate,uint32_t expected_rate,uint32_t generation,uint32_t old_unit,uint32_t new_unit) {
 uint32_t saved,old;int rc;
 if((rate&&(rate<43900||rate>44300))||!new_unit||(old_unit&&old_unit!=new_unit))return 1;
 saved=plat_control_enter();old=timing_rate_get();
 if(timing_busy()){plat_control_leave(saved);return 2;}
 if(old!=expected_rate||timing_rate_state.generation!=generation||timing_rate_state.unit!=old_unit){plat_control_leave(saved);return 3;}
 if(timing_rate_state.record_status>2||generation==UINT32_MAX){plat_control_leave(saved);return 6;}
 if(rate==timing_rate_state.stored_hz){plat_control_leave(saved);return 0;}
 seq.transport_hold=1;plat_control_leave(saved);
 rc=plat_timing_save(rate,generation,old_unit,new_unit);
 saved=plat_control_enter();
 if(!rc){
  uint32_t hz=rate?rate:X0X_TIMING_RATE_HZ;
  if(!seq.ext){
   seq.clk_to_next=timing_rescale(seq.clk_to_next,old,hz);
   for(unsigned i=0;i<NTRACKS;i++){seq.t[i].to_next=timing_rescale(seq.t[i].to_next,old,hz);seq.t[i].to_off=timing_rescale(seq.t[i].to_off,old,hz);}
   for(unsigned i=0;i<20;i++)seq.lane[i].to_next=timing_rescale(seq.lane[i].to_next,old,hz);
  }
  if(seq.ext&&seq.ext_period)seq.ext_bpm=(float)hz*60.0f*256.0f/(24.0f*(float)seq.ext_period);
#ifdef X0X_CLOCK_EFFECTS_STABILITY
  seq_effects_tempo_reset(&seq); /* never combine windows from different physical frame rates */
#endif
  timing_rate_activate(hz);timing_rate_state.stored_hz=rate;timing_rate_state.generation=generation+1;timing_rate_state.unit=new_unit;timing_rate_state.record_status=0;
 }else if(rc!=-2&&rc!=-3)timing_rate_state.record_status=3;
 seq.transport_hold=0;plat_control_leave(saved);
 return !rc?0:rc==-3?3:rc==-2?6:4;
}
ARP_MAIN_COLD int engine_transport_reserve(void)
{
    uint32_t saved = plat_control_enter();
    if ((!seq.transport_hold && (seq.playing || seq.req_stop || seq.req_start || seq.req_cont)) ||
        seq.transport_hold == UINT8_MAX) {
        plat_control_leave(saved); return 0;
    }
    seq.transport_hold++;
    plat_control_leave(saved); return 1;
}
ARP_MAIN_COLD void engine_transport_release(void)
{
    uint32_t saved = plat_control_enter();
    if (seq.transport_hold) seq.transport_hold--;
    plat_control_leave(saved);
}
ARP_MAIN_COLD int engine_arrangement_block(song_bar_t *dst, uint8_t *degree, const song_bar_t *src, uint8_t chord)
{
    uint32_t saved;
    int i;
    if (!engine_queue_space()) return 0;
    saved = plat_control_enter();
    /* Publish row, packed degree/duration and extension marker atomically. */
    if(chord&24u)proj.variant.arrangement.flags|=ARR_EXTENDED;
    for (i = 0; i < NTRACKS; i++) dst->pat[i] = src->pat[i];
    dst->mute = src->mute; *degree = chord;
    cq_put(C_ARR, 0, 0, 0);
    plat_control_leave(saved);
    return 1;
}
ARP_MAIN_COLD int engine_arrangement_global(uint8_t *dst, uint8_t value, int stopped_only)
{
    uint32_t saved;
    if (!engine_queue_space()) return 0;
    saved = plat_control_enter();
    if (stopped_only && (seq.playing || seq.req_stop || seq.req_start || seq.req_cont)) {
        plat_control_leave(saved); return 0;
    }
    *dst = value; cq_put(C_ARR, 0, 0, 0); plat_control_leave(saved);
    return 1;
}
ARP_MAIN_COLD int engine_arrangement_length(uint16_t *dst, uint16_t value)
{
    uint32_t saved;
    if (!engine_queue_space()) return 0;
    saved = plat_control_enter();
    if (seq.playing || seq.req_stop || seq.req_start || seq.req_cont) {
        plat_control_leave(saved); return 0;
    }
    *dst = value; cq_put(C_ARR, 0, 0, 0); plat_control_leave(saved);
    return 1;
}
ARP_MAIN_COLD int engine_arrangement_refresh(const arrangement_settings_t *intent)
{
    uint32_t saved;
    if (!engine_queue_space()) return 0;
    saved = plat_control_enter(); seq.arrangement.intent = intent;
    cq_put(C_ARR, 0, 0, 0); plat_control_leave(saved);
    return 1;
}
#include "song_template.h"
ARP_MAIN_COLD int engine_intro_128_load(void)
{
    if (project_write_protected() || !engine_queue_space())
        return 0;
    uint32_t saved = plat_control_enter();
    if (proj.arr.song.len || seq.playing || seq.req_stop || seq.req_start ||
        seq.req_cont || seq.transport_hold || seq.transport_stage) {
        plat_control_leave(saved);
        return 0;
    }
    /* Publish length after the rows, so transport sees the complete template. */
    proj.arr.song.len = (uint16_t)intro_128_write(&proj.arr.song, proj.variant.arrangement.degree);
    seq.song_pos = 0;
    seq.arrangement.editing = 0;
    cq_put(C_ARR, 0, 0, 0);
    plat_control_leave(saved);
    return 1;
}

#if defined(X0X_WEB) && defined(X0X_SONG_TEMPLATE_TEST)
__attribute__((export_name("web_intro_128_load")))
int web_intro_128_load(void) { return engine_intro_128_load(); }

__attribute__((export_name("web_intro_playback")))
int web_intro_playback(unsigned field)
{
    if (!seq.playing || !seq.song_on) return -1;
    return field == 0 ? (seq.song_pos << 8) | seq.song_rep : seq.ppat[PART_909] + 1;
}

__attribute__((export_name("web_intro_song_row")))
int web_intro_song_row(unsigned row, unsigned field)
{
    const song_t *song = &proj.arr.song;
    if (field == 0) return song->len;
    if (row >= song->len) return -1;
    if (field == 1) return SONG_REP(&song->bar[row]);
    if (field == 2) return song->bar[row].mute & 31u;
    if (field == 3) return proj.variant.arrangement.degree[row];
    return field - 4 < NTRACKS ? song->bar[row].pat[field - 4] + 1 : -1;
}
#endif

int engine_arrangement_queue(uint8_t block) { return cq_put(C_ARR_QUEUE, block, 0, 0); }
POLY_COLD int engine_lane_set(int pattern,int lane,int index,int value)
{
    uint32_t saved;int len,rate;
    if(pattern<0 || pattern>=NPAT || lane<0 || lane>=POLY_LANES || index<0 || index>1 || value<(index?0:1) || value>(index?7:64) || !engine_queue_space())return 0;
    saved=plat_control_enter();
    if(!(proj.variant.arrangement.flags&POLY_FLAG)){plat_control_leave(saved);return 0;}
    len=poly_length(proj.pat,(const uint8_t *)&proj.sound,pattern,lane);
    rate=poly_rate(proj.pat,(const uint8_t *)&proj.sound,pattern,lane);
    poly_set(proj.pat,(uint8_t *)&proj.sound,pattern,lane,index?len:value,index?value:rate);
    cq_put(C_LANE,(uint32_t)pattern,(uint32_t)lane,(uint32_t)index);plat_control_leave(saved);return 1;
}
/* Structural conversion is stopped/reserved. Live policy/rate publication uses
 * the same exact ICFG guard and audio-owner CQ marker as legacy lane timing. */
/* Policy edits are stopped transactions. They never rewrite stored rates. */
POLY_COLD int engine_sync_mode(int lane,int value)
{
 if(lane < -1 || lane>=25 || value<0 || value>(lane<0?1:3) || engine_queue_space()<2 || !engine_transport_reserve())return 0;
 if(!(proj.variant.arrangement.flags&POLY_FLAG) && !engine_lane_mode(1)){engine_transport_release();return 0;}
 if(!poly_sync_upgrade(proj.pat,(uint8_t *)&proj.sound)){engine_transport_release();return 0;}
 poly_sync_set(proj.pat,(uint8_t *)&proj.sound,lane,value);
 cq_put(C_LANE,255,255,0);engine_transport_release();return 1;
}
POLY_COLD int engine_rate_set(int pattern,int lane,int field,int value)
{
 uint32_t saved;int i,rate,len;
 if(pattern<0||pattern>=NPAT||lane<0||lane>=25||field<0||field>4||value<0||value>(field==0?1:field==1?(poly_sync_enabled((const uint8_t *)&proj.sound)?RF_COUNT-1:20):field==2?3:field==3?1:2)||!engine_queue_space())return 0;
 if(!(proj.variant.arrangement.flags&POLY_FLAG))return 0;
 if(!field){
  if(!value||!engine_transport_reserve())return 0;
  i=poly_expand(proj.pat,(uint8_t *)&proj.sound);
  if(i)cq_put(C_LANE,0,255,0);
  engine_transport_release();return i;
 }
 if(!poly_expanded((const uint8_t *)&proj.sound))return 0;
 saved=plat_control_enter();
 if(field==1){len=poly_length(proj.pat,(const uint8_t *)&proj.sound,pattern,lane);poly_set(proj.pat,(uint8_t *)&proj.sound,pattern,lane,len,value);}
 else {
  poly_rate_config_set(proj.pat,(uint8_t *)&proj.sound,lane,field-2,value);
  if(field==2 && poly_sync_enabled((const uint8_t *)&proj.sound))poly_sync_set(proj.pat,(uint8_t *)&proj.sound,lane,value==0?1:value==2?2:3);
  if(field==2 && !poly_sync_enabled((const uint8_t *)&proj.sound))for(i=0;i<NPAT;i++){
   rate=poly_rate(proj.pat,(const uint8_t *)&proj.sound,i,lane);
   if(!rf_allowed((unsigned)value,(unsigned)rate))poly_set(proj.pat,(uint8_t *)&proj.sound,i,lane,poly_length(proj.pat,(const uint8_t *)&proj.sound,i,lane),(int)rf_nearest((unsigned)value,(unsigned)rate));
  }
 }
 cq_put(C_LANE,field==1?(uint32_t)pattern:255u,(uint32_t)lane,1);plat_control_leave(saved);return 1;
}

POLY_COLD int engine_lane_mode(int enabled)
{
    uint32_t saved;int reserved=0;
    if(enabled<0 || enabled>1 || !engine_queue_space())return 0;
    if(!(proj.variant.arrangement.flags&POLY_FLAG) && enabled){
        if(!engine_transport_reserve())return 0;
        reserved=1;
        poly_enable(proj.pat,(uint8_t *)&proj.sound);
    }
    saved=plat_control_enter();
    if(enabled || (proj.variant.arrangement.flags&POLY_FLAG)){
        proj.variant.arrangement.flags|=POLY_FLAG;poly_mode_set((uint8_t *)&proj.sound,enabled);
    }
    cq_put(C_LANE,0,255,0);plat_control_leave(saved);
    if(reserved)engine_transport_release();
    return 1;
}
POLY_COLD int engine_lane_break_step(int pattern,int step,int gate,int slice)
{
    uint32_t saved;
    if(pattern<0 || pattern>=NPAT || step<0 || step>63 || gate<0 || gate>1 || slice<0 || slice>8 || !engine_queue_space())return 0;
    saved=plat_control_enter();
    if(!(proj.variant.arrangement.flags&POLY_FLAG)){plat_control_leave(saved);return 0;}
    poly_break_set(proj.pat,(uint8_t *)&proj.sound,pattern,step,gate,slice);
    cq_put(C_LANE,(uint32_t)pattern,24,2);plat_control_leave(saved);return 1;
}
int engine_cc_refresh(int reconcile){return cq_put(C_ARR,(uint32_t)reconcile,0,0);}
int engine_strip_set(int strip, int index, int value)
{
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(strip==24)return 0;
#endif

    if (strip < 0 || strip >= 25 || index < 0 || index >= 6) return 0;
    if (index < 2 ? value < 20 || value > 20000 :
        index == 2 ? value < 0 || value > 24 :
        index == 3 ? value < 0 || value > 48 :
        index == 4 ? value < 10 || value > 250 : value < 0 || value > SOUND_STRIP_FLAGS) return 0;
    return cq_put(C_STRIP, (uint32_t)strip, (uint32_t)((index << 4) | (value >> 12)), (uint32_t)value);
}
const sound_strip_config_t *engine_strip_config(int strip) { return strip >= 0 && strip < 25 ? &strip_cfg[strip] : 0; }
#ifdef X0X_STRIP_PROFILES
POLY_COLD int engine_strip_profile_read(unsigned lane,sound_strip_config_t *out){
 if(lane>=24||!out)return 0;
 uint32_t saved=plat_control_enter();sound_strip_config_t value=strip_cfg[lane];plat_control_leave(saved);
 if(!sound_strip_config_valid(&value))return 0;*out=value;return 1;
}
#endif

#ifdef X0X_SOUND_RANDOMISATION
/* Stopped edit readback: never infer audio state from the saved image. */
POLY_COLD int engine_sound_edit_read(unsigned lane,unsigned field,unsigned index){
 if(lane>=24||field>5)return -1;
 uint32_t saved=plat_control_enter();int value=-1;
 if(field<2)value=variant_field_get(&strip_cfg[lane],(int)field);
 else if(lane<11)value=index<(unsigned)drum909_nparams((int)lane)?drum909_get(&d909,(int)lane,(int)index):-1;
 else if(lane<22)value=index<(unsigned)drum808_nparams((int)lane-11)?drum808_get(&d808,(int)lane-11,(int)index):-1;
 else if(field==2||field==3)value=(int)((field==2?mix_rev[lane-20]:mix_dly[lane-20])*127.0f+0.5f);
 plat_control_leave(saved);return value;
}
#endif
#ifdef X0X_ENGINE_PROFILES
/* Audio-owned desired pot state, not a read of the saved mirror. Mixer pots
 * have only derived float state; copy briefly, then invert outside the guard. */
POLY_COLD int engine_profile_read(unsigned target,unsigned voice,unsigned index){
 if(target>=NTARGETS||voice>=(unsigned)engine_nvoices((int)target)||index>=(unsigned)engine_nparams((int)target,(int)voice)||target==T_BRK)return -1;
 if((target==T_FX||target==T_MST)&&voice)return -1;
 uint32_t saved=plat_control_enter();int value=-1;float a=0,b=0;
 if(target==T_909)value=drum909_get(&d909,(int)voice,(int)index);
 else if(target==T_808)value=voice==0&&(proj.kick.cfg[HK_ENABLE]||d808.hybrid.active)?-2:drum808_get(&d808,(int)voice,(int)index);
 else if(target==T_303){
  int specialised=phase_active(&b303[voice])||(engine_synth_config(voice)&128u)!=0;
#ifdef X0X_MODULATION_PROJECT
  specialised|=proj.synth.modulation[voice].enabled||modulation_config[voice][modulation_bank[voice]&1u].enabled;
#endif
  value=specialised?-2:bass303_get(&b303[voice],(int)index);
 }
 else if(target==T_FX)value=fxbus_get(&fx,(int)index);
 else if(target==T_MST)value=master_get(&mst,(int)index);
 else if(target==T_MIX){if(index==MX_LEVEL)a=mix_level[voice];else if(index==MX_REV)value=(int)(mix_rev[voice]*127.0f+0.5f);else if(index==MX_DLY)value=(int)(mix_dly[voice]*127.0f+0.5f);else{a=mix_pl[voice];b=mix_pr[voice];}}
 plat_control_leave(saved);
 if(target==T_MIX&&(index==MX_LEVEL||index==MX_PAN))for(unsigned pot=0;pot<128;pot++){
  float left,right;if(index==MX_LEVEL){left=(float)pot*(float)pot/10000.0f;right=b;}else x0x_pan_gains((int)pot,&left,&right);
  float dl=left-a,dr=right-b;if(dl<0)dl=-dl;if(dr<0)dr=-dr;if(dl<0.000001f&&dr<0.000001f)return (int)pot;
 }
 return value;
}
#endif
uint32_t engine_strip_processing_mask(void) {
#ifdef X0X_MEASURE_NO_BREAK_DSP
    return AC8_PROFILE_STRIPS;
#else
    return 0x01ffffffu;
#endif
} /* all 25 production paths */
const sound_strip_meter_t *engine_strip_meter(int strip)
{
    if (strip >= 0 && strip < 11) return drum909_strip_meter(&d909,strip);
    if (strip >= 11 && strip < 22) return drum808_strip_meter(&d808,strip-11);
    return strip >= 22 && strip < 25 ? &mono_strip_meter[strip-22] : 0;
}

/* ------------------------------------------------------------ params --- */
int engine_nvoices(int t)
{
    switch (t) {
    case T_909: return DR_NUM + 1;
    case T_808: return D8_NUM + 1;
    case T_303: return NBASS;
    case T_MIX: return NPARTS;
    default: return 1;
    }
}

int engine_nparams(int t, int v)
{
    switch (t) {
    case T_909: return drum909_nparams(v);
    case T_808: return drum808_nparams(v);
    case T_303: return bass303_nparams();
    case T_BRK: return 2;                                /* Level, Pitch (sends: the mixer's; the rest: the pattern's) */
    case T_FX: return fxbus_nparams();
    case T_MIX: return MX_NPARAMS;                       /* every part: Level, Rev send, Dly send */
    case T_MST: return master_nparams();
    default: return 0;
    }
}

const x0x_param_t *engine_param(int t, int v, int i)
{
    switch (t) {
    case T_909: return drum909_param(v, i);
    case T_808: return drum808_param(v, i);
    case T_303: return bass303_param(i);
    case T_BRK: return 0;
    case T_FX: return fxbus_param(i);
    case T_MIX: return (i >= 0 && i < MX_NPARAMS) ? &MIX_P[i] : 0;
    case T_MST: return master_param(i);
    default: return 0;
    }
}

static const char *const N909[DR_NUM + 1] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CH", "OH", "CR", "RD", "KIT"};
static const char *const N808[D8_NUM + 1] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CB", "CY", "OH", "CH", "KIT"};

const char *engine_voice_name(int t, int v)
{
    switch (t) {
    case T_909: return (v >= 0 && v <= DR_NUM) ? N909[v] : "";
    case T_808: return (v >= 0 && v <= D8_NUM) ? N808[v] : "";
    case T_303: return v ? "303 B" : "303 A";
    case T_MIX: return (v >= 0 && v < NPARTS) ? PART_NAMES[v] : "";
    case T_BRK: return "BREAK";
    case T_FX: return "FX";
    case T_MST: return "MASTER";
    default: return "";
    }
}

static void apply_param(int t, int v, int i, int val)    /* ISR */
{
    switch (t) {
    case T_909: drum909_set(&d909, v, i, val); break;
    case T_808: drum808_set(&d808, v, i, val); break;
    case T_303: if (v >= 0 && v < NBASS) slot_set(&b303[v], i, val); break;
    case T_BRK:
#ifndef X0X_MAIN_SAMPLER_STATE_FREE
        breaks_set(&brk, BRK_NSET + i, val);
#endif
        break;
    case T_FX: fxbus_set(&fx, i, val); break;
    case T_MIX:
        if (v < 0 || v >= NPARTS)
            break;
        if (i == MX_LEVEL)
            mix_level[v] = (float)val * (float)val / (100.0f * 100.0f);     /* 100 = unity, square law */
        else if (i == MX_REV)
            mix_rev[v] = (float)val / 127.0f;
        else if (i == MX_DLY)
            mix_dly[v] = (float)val / 127.0f;
        else if (i == MX_PAN)
            x0x_pan_gains(val, &mix_pl[v], &mix_pr[v]);
        break;
    case T_MST: master_set(&mst, i, val); break;
    default: break;
    }
}

#if defined(X0X_WEB) && defined(X0X_BROWSER_COMPOSITION_TRANSACTIONS)
/* Called only by the browser sequencer owner at an admitted event boundary. */
void engine_web_boundary_param(int t,int v,int i,int value){apply_param(t,v,i,value);}
void engine_web_boundary_strip(unsigned lane,const sound_strip_config_t *config){
    strip_cfg[lane]=*config;
    if(lane<11)drum909_strip_set(&d909,lane,config);
    else if(lane<22)drum808_strip_set(&d808,lane-11,config);
    else sound_strip_set(&mono_strip[lane-22],config);
}
int engine_web_boundary_pot(int t,int v,int i){return engine_profile_read((unsigned)t,(unsigned)v,(unsigned)i);}
#endif
/* The two formerly reserved song-header bytes belong to schema6 only.
 * They are CRC-protected and undoable, without touching LAN3 cells or sizes.
 * byte0: engine:1,env:4,wave:3. byte1: active-marker:1,shape:7. */
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
static uint8_t bass_held[NBASS];
#ifdef X0X_ARP_PROTOTYPE
#ifndef X0X_OCTAVE_FOLD_PROTOTYPE
#error Native arpeggiator requires the qualified fold owner
#endif
#define arpeggio (proj.synth.arp)
enum {VOICE_NONE,VOICE_SEQ,VOICE_MIDI,VOICE_AUDITION};
static uint8_t voice_owner[2],voice_channel[2],synth_edit_mask;
static POLY_COLD void source_claim(unsigned part,unsigned source){if(arpeggio[part].enabled){voice_owner[part]=(uint8_t)source;voice_channel[part]=255;bass_held[part]=255;}}
static POLY_COLD void source_off(unsigned part,unsigned source){if(!arpeggio[part].enabled || voice_owner[part]==source){slot_note_off(&b303[part]);voice_owner[part]=VOICE_NONE;voice_channel[part]=255;}}
static POLY_COLD void s_arp_clear(void *ctx){(void)ctx;for(unsigned part=0;part<2;part++)if(arpeggio[part].enabled){slot_note_off(&b303[part]);voice_owner[part]=VOICE_NONE;voice_channel[part]=255;bass_held[part]=255;seq.t[PART_303A+part].sounding=0;seq.t[PART_303A+part].to_off=0;seq.generated_mask&=(uint8_t)~(1u<<part);}}
static POLY_COLD void source_routes(void){for(unsigned part=0;part<2;part++)if(arpeggio[part].enabled && voice_owner[part]==VOICE_MIDI && voice_channel[part]!=seq.ch[PART_303A+part]){source_off(part,VOICE_MIDI);bass_held[part]=255;}}
static int s_arp_projected(void *ctx,int part,uint8_t *note);
static POLY_COLD int s_arp_generated(void *ctx,int part,int step,uint8_t *source){(void)ctx;if(!arpeggio[part].enabled)return 0;*source=arpeggio[part].note[step&3];return 1;}
#endif
POLY_COLD unsigned engine_synth_config(unsigned synth){if(synth==0)return synth_project_valid(&proj.synth)?proj.synth.phase_a:0;if(synth==1)return proj.variant.schema==6u?((unsigned)proj.arr.song.rsv[1]<<8)|proj.arr.song.rsv[0]:0;return 0;}
POLY_COLD int engine_synth_get(unsigned synth,int field){unsigned c=engine_synth_config(synth);if(field==0)return(c&128u)!=0;if(field==1)return c&7u;if(field==2)return c?((c>>8)&127u):64;if(field==3)return c?((c>>3)&15u):8;return 0;}
static POLY_COLD int synth_busy_locked(unsigned synth){return
#ifdef X0X_ARP_PROTOTYPE
 (synth_edit_mask&(1u<<synth)) ||
#endif
 cq_w!=cq_r||b303[synth].gate||(!b303[synth].idle&&b303[synth].amp_y>0.00001f)||seq.bass_notes_out[synth]!=255||bass_held[synth]!=255;}
POLY_COLD int engine_synth_busy(unsigned synth){if(synth>=2)return 1;uint32_t saved=plat_control_enter();int busy=synth_busy_locked(synth);plat_control_leave(saved);return busy;}
#ifdef X0X_ARP_PROTOTYPE
#ifdef X0X_STAGED_LEGACY_LOAD
/* Mode2 reserves ingress without retiring the old voice before validation. */
POLY_COLD int engine_synth_edit_begin(unsigned mask,int retire){uint32_t saved=plat_control_enter();int ok=mask&&mask<4&&retire>=0&&retire<=2&&(!retire||mask==3)&&!synth_edit_mask&&seq.transport_hold&&!seq.playing&&!seq.req_start&&!seq.req_cont&&(retire||((!(mask&1)||!synth_busy_locked(0))&&(!(mask&2)||!synth_busy_locked(1))));if(ok){synth_edit_mask=(uint8_t)mask;if(retire==1)engine_notes_clear();}plat_control_leave(saved);return ok;}
#else
POLY_COLD int engine_synth_edit_begin(unsigned mask,int retire){uint32_t saved=plat_control_enter();int ok=mask&&mask<4&&retire>=0&&retire<=1&&(!retire||mask==3)&&!synth_edit_mask&&seq.transport_hold&&!seq.playing&&!seq.req_start&&!seq.req_cont&&(retire||((!(mask&1)||!synth_busy_locked(0))&&(!(mask&2)||!synth_busy_locked(1))));if(ok){synth_edit_mask=(uint8_t)mask;if(retire)engine_notes_clear();}plat_control_leave(saved);return ok;}
#endif
void engine_synth_edit_end(unsigned mask){uint32_t saved=plat_control_enter();if(mask==synth_edit_mask)synth_edit_mask=0;plat_control_leave(saved);}
#endif
POLY_COLD void engine_synth_refresh(unsigned synth){if(synth<2){unsigned c=engine_synth_config(synth);cq_put(C_PHASE,c&255u,c>>8,synth?0:1);}}
POLY_COLD int engine_synth_set(unsigned synth,int field,int value){
 static const uint8_t limits[4]={1,7,127,15};
 if(synth>=2 || field<0 || field>3 || value<0 || value>limits[field] || project_write_protected() || !synth_project_valid(&proj.synth))return 0;
 if(value==engine_synth_get(synth,field))return 1;
 if(!engine_transport_reserve())return 0;uint32_t saved=plat_control_enter();
 if(synth_busy_locked(synth)){plat_control_leave(saved);engine_transport_release();return 0;}
 unsigned c=engine_synth_config(synth);if(!c)c=0xC040u;
 if(field==0)c=(c&~128u)|((unsigned)value<<7);if(field==1)c=(c&~7u)|(unsigned)value;
 if(field==2)c=(c&~0x7F00u)|((unsigned)value<<8);if(field==3)c=(c&~120u)|((unsigned)value<<3);
 if(synth==0)proj.synth.phase_a=(uint16_t)(c==0xC040u?0:c);
 else{proj.variant.schema=6;proj.arr.song.rsv[0]=(uint8_t)c;proj.arr.song.rsv[1]=(uint8_t)(c>>8);}
 engine_synth_refresh(synth);plat_control_leave(saved);engine_transport_release();return 1;
}
unsigned engine_phase_config(void){return engine_synth_config(1);}
int engine_phase_get(int field){return engine_synth_get(1,field);}
int engine_phase_busy(void){return engine_synth_busy(1);}
int engine_phase_set(int field,int value){return engine_synth_set(1,field,value);}
#else
unsigned engine_phase_config(void)
{return proj.variant.schema==6u?((unsigned)proj.arr.song.rsv[1]<<8)|proj.arr.song.rsv[0]:0u;}
int engine_phase_get(int field)
{unsigned c=engine_phase_config();if(field==0)return(c&128u)!=0;if(field==1)return c&7u;if(field==2)return c?((c>>8)&127u):64;if(field==3)return c?((c>>3)&15u):8;return 0;}
int engine_phase_busy(void)
{
 uint32_t saved=plat_control_enter();
 int busy=cq_w!=cq_r||b303[1].gate||(!b303[1].idle&&b303[1].amp_y>0.00001f);
 plat_control_leave(saved);return busy;
}
POLY_COLD int engine_phase_set(int field,int value)
{
 uint32_t saved;unsigned c;static const uint8_t limits[4]={1,7,127,15};
 if(field<0||field>3||value<0||value>limits[field]||project_write_protected())return 0;
 if(value==engine_phase_get(field))return 1;
 if(!engine_transport_reserve())return 0;
 saved=plat_control_enter();
 if(cq_w!=cq_r||b303[1].gate||(!b303[1].idle&&b303[1].amp_y>0.00001f)){
  plat_control_leave(saved);engine_transport_release();return 0;}
 c=engine_phase_config();if(!c)c=0xC040u; /*shape64,env8,original engine*/
 if(field==0)c=(c&~128u)|((unsigned)value<<7);
 if(field==1)c=(c&~7u)|(unsigned)value;
 if(field==2)c=(c&~0x7F00u)|((unsigned)value<<8);
 if(field==3)c=(c&~120u)|((unsigned)value<<3);
 proj.variant.schema=6;proj.arr.song.rsv[0]=(uint8_t)c;proj.arr.song.rsv[1]=(uint8_t)(c>>8);
 cq_put(C_PHASE,c&255u,c>>8,0);plat_control_leave(saved);engine_transport_release();return 1;
}

#endif

int engine_kick_preset_reserve(void){uint32_t saved=plat_control_enter();int ok=seq.transport_hold&&cq_w==cq_r&&!kick_preset_hold&&!d808.bd.active&&!d808.hybrid.active;if(ok)kick_preset_hold=1;plat_control_leave(saved);return ok;}
void engine_kick_preset_release(void){uint32_t saved=plat_control_enter();kick_preset_hold=0;plat_control_leave(saved);}
int engine_kick_idle(void){return !d808.bd.active&&!d808.hybrid.active;}
int engine_kick_applied(int field){return (unsigned)field<HK_COUNT?kick_next[field]:0;}
int engine_kick_current(int field){return (unsigned)field<HK_COUNT?d808.hybrid.cfg[field]:0;}
static void kick_latch(void){for(int f=0;f<HK_COUNT;f++)d808.hybrid.cfg[f]=kick_next[f];if(d808.hybrid.cfg[HK_SOURCE]==4&&!kick_sample_valid)d808.hybrid.cfg[HK_ENABLE]=0;if(!d808.hybrid.cfg[HK_ENABLE])d808.hybrid.active=0;}
uint32_t engine_kick_sample_fingerprint(void){uint32_t n=0,rate=0,h=2166136261u;char name[9];const uint8_t *data=plat_slot(0,0,&n,&rate,name);if(!data||!n||!rate)return 0;for(uint32_t i=0;i<(n+1u)/2u;i++)h=(h^data[i])*16777619u;h=(h^n)*16777619u;h=(h^rate)*16777619u;return h?h:1;}
int engine_kick_recall_commit(void){return cq_put(C_PHASE,0,126,1);}
int engine_kick_restore(void){int valid=proj.kick.cfg[HK_SOURCE]!=4 || (proj.kick.sample_fingerprint && proj.kick.sample_fingerprint==engine_kick_sample_fingerprint());if(!valid)ui_say("KICK USER1 CHANGED","LOAD MATCHING SAMPLE");return cq_put(C_PHASE,0,127,(unsigned)valid);}
int engine_kick_step_get(int pattern,int step){if((unsigned)pattern>=NPAT||(unsigned)step>=NSTEPS)return -1;int k=motion_find(proj.arr.lane,pattern,1,MOT_KICK_VELOCITY,0,0);if(k<0||proj.arr.lane[k].val[step]==MOT_NONE)return 0;return proj.arr.lane[k].val[step];}
int engine_kick_step_set(int pattern,int step,int tier){
 if((unsigned)pattern>=NPAT||(unsigned)step>=NSTEPS||(unsigned)tier>3||project_write_protected())return 0;
 uint32_t saved=plat_control_enter();int ok=0;
 if(!seq.transport_hold&&!seq.transport_stage){int k=motion_find(proj.arr.lane,pattern,1,MOT_KICK_VELOCITY,0,0);if(k<0&&tier)k=motion_alloc(proj.arr.lane,pattern,1,MOT_KICK_VELOCITY,0,0);if(k>=0){proj.arr.lane[k].val[step]=tier?(uint8_t)tier:MOT_NONE;proj.kick.active=1;ok=1;}else ok=!tier;}
 plat_control_leave(saved);return ok;
}
const x0x_param_t *engine_kick_param(int field){return hybrid_kick_param(field);}
int engine_kick_get(int field){return (unsigned)field<HK_COUNT?proj.kick.cfg[field]:0;}
int engine_kick_set(int field,int value){
 const x0x_param_t *p=hybrid_kick_param(field);uint32_t saved,sample_fingerprint=0;int ok=0;
 if(!p||value<0||value>xp_max(p)||project_write_protected())return 0;
 if(field==HK_SOURCE&&value==4){sample_fingerprint=engine_kick_sample_fingerprint();if(!sample_fingerprint)return 0;}
 if(field==HK_ENABLE&&value&&proj.kick.cfg[HK_SOURCE]==4&&!kick_sample_valid)return 0;
 saved=plat_control_enter();
 if(!seq.transport_hold&&!seq.transport_stage && (field!=HK_SOURCE||value!=4||d808.hybrid.sample)){
  unsigned encoded=(unsigned)value|((field==HK_SOURCE&&value==4)?256u:0);
  ok=cq_put(C_PHASE,0,(unsigned)field+1,encoded);if(ok){proj.kick.cfg[field]=(uint8_t)value;proj.kick.active=1;if(field==HK_SOURCE)proj.kick.sample_fingerprint=value==4?sample_fingerprint:0;}
 }
 plat_control_leave(saved);return ok;
}
static void kick_sample_refresh(void){
 uint32_t n=0,rate=0,saved;char name[9];const uint8_t *data=plat_slot(0,0,&n,&rate,name);
 int valid=proj.kick.cfg[HK_SOURCE]!=4 || (proj.kick.sample_fingerprint&&proj.kick.sample_fingerprint==engine_kick_sample_fingerprint());
 saved=plat_control_enter();
 if(data!=d808.hybrid.sample||n!=d808.hybrid.sample_n||(data&&rate&&d808.hybrid.sample_step!=(float)rate/44100.0f)||(!valid&&d808.hybrid.cfg[HK_SOURCE]==4))d808.hybrid.active=0;
 drum808_hybrid_sample(&d808,data,n,rate);kick_sample_valid=(uint8_t)valid;plat_control_leave(saved);
}

void engine_set(int t, int v, int i, int val) {
#ifdef X0X_MEASURE_NO_BREAK_DSP
    if(AC8_PROFILE_BLOCK_SOUND(t,v))return;
#endif
 cq_put((uint32_t)t, (uint32_t)v, (uint32_t)i, (uint32_t)val); }

/* the output's scale: Felucca's -6 dBFS ceiling of the 24-bit codec (2^22), or its full scale (LOUD); the
 * clamp keeps an over from wrapping (normal: the codec's own full scale, as before) */
static volatile float out_scale = 4194303.0f, out_lim = 2.0f;
void engine_out_loud(int on)
{
    out_scale = on ? 8388607.0f : 4194303.0f;
    out_lim = on ? 1.0f : 2.0f;
}

/* USB AUDIO FULL (#12): the render at full level, for the USB tap, and the MASTER knob after it, for
 * the speaker, headphones and line out (with the master's ~10 ms glide). The limiter then works at
 * full level too: turned down, the FM-1 plays what it sends, quieter. */
static volatile int usb_full;
static float vol_after = -1.0f;
void engine_usb_full(int on) { usb_full = on; }
#ifdef X0X_AUDIO_STATUS_QUERY
/* Target/route observation only. Zero targets do not prove settled DSP gain,
 * absence of FX tails, USB-host monitoring state or physical output silence. */
POLY_COLD int engine_audio_status_snapshot(uint32_t words[13])
{
    if(!words)return -1;
    uint32_t saved=plat_control_enter(),master[4];plat_master_observe(master);
    words[0]=1;words[1]=0x31535541u; /* AUS1 */
    words[2]=master[0];words[3]=master[1];words[4]=master[2]&1u;
    words[5]=(master[2]>>1)&1u;words[6]=master[3];
    words[7]=proj.set.usb_full;words[8]=usb_full!=0;
    words[9]=master[0]==0;words[10]=master[0]==0 && !usb_full;
    words[11]=seq.playing!=0;
    words[12]=(seq.req_start?1u:0u)|(seq.req_stop?2u:0u)|(seq.req_cont?4u:0u)|
              (seq.transport_hold?8u:0u)|(seq.transport_stage?16u:0u);
    plat_control_leave(saved);return 13;
}
#endif

void engine_volume(int32_t *out_lr, uint32_t n)
{
    float vol = (float)plat_master() / 4096.0f, v = vol_after < 0.0f ? vol : vol_after;
    uint32_t i;
    if (!usb_full) {
        vol_after = -1.0f;
        return;
    }
    for (i = 0; i < n; i++) {
        if (v != vol) {
            v += (vol - v) * 0.0022651f;
            if (fm_fabsf(vol - v) < 1e-5f)
                v = vol;
        }
        out_lr[2u * i] = (int32_t)((float)out_lr[2u * i] * v);
        out_lr[2u * i + 1u] = (int32_t)((float)out_lr[2u * i + 1u] * v);
    }
    vol_after = v;
}

POLY_COLD void engine_sound_defaults(sound_t *s)
{
    int t, v, i;
    uint8_t *z = (uint8_t *)s;
    for (i = 0; i < (int)sizeof *s; i++)
        z[i] = 0;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++) {
                const x0x_param_t *p = engine_param(t, v, i);
                s->v[t][v][i] = p ? xp_default(p) : 0;
            }
    /* the factory mix: big beat (Chemical Brothers, Fatboy Slim), balanced by tools/mix_report.py
     * against a funk break, a 909 kick under it and a 303 line. The break leads, the kick sits
     * under it, the 303 screams through its RAT; the master squeezes and pumps. Each engine's
     * own voicing (its pot defaults) is left as its original; only these are X0X's. */
    s->v[T_MIX][PART_909][MX_LEVEL] = 75;            /* 9W9's kit is hot (it drives its own glue): -5 dB */
    s->v[T_909][DR_BD][3] = 61;                      /* its kick under the break, its clap and hats over */
    s->v[T_909][DR_BD][2] = 80;                      /* the kick: a little shorter, and driven. Its Attack */
    s->v[T_909][DR_BD][6] = 30;                      /* stays 9W9's 13: at 50 its tick was 12 dB louder, a click on every kick */
    s->v[T_909][DR_OH][1] = 60;
    s->v[T_MIX][PART_808][MX_LEVEL] = 112;
    s->v[T_808][D8_KIT][0] = 127;                    /* kit level */
    s->v[T_BRK][0][0] = 127;                         /* the break: full level, part a little over unity */
    s->v[T_MIX][PART_BRK][MX_LEVEL] = 120;
    s->v[T_MIX][PART_BRK][MX_REV] = 25;
    for (v = 0; v < NBASS; v++) {                    /* acid: low cutoff, high resonance, a long sweep, RAT */
        s->v[T_303][v][BASS303_CUTOFF] = 48;
        s->v[T_303][v][BASS303_RESO] = 100;
        s->v[T_303][v][BASS303_ENVMOD] = 85;
        s->v[T_303][v][BASS303_ACCENT] = 100;
        s->v[T_303][v][BASS303_VOLUME] = 127;
        s->v[T_303][v][BASS303_DRIVE] = 45;
        s->v[T_303][v][BASS303_DRVTYPE] = 2;
        s->v[T_MIX][PART_303A + v][MX_LEVEL] = 74;   /* the RAT makes it dense: -5 dB (square law) */
        s->v[T_MIX][PART_303A + v][MX_DLY] = v ? 60 : 80;
        s->v[T_MIX][PART_303A + v][MX_REV] = 12;
    }
    s->v[T_909][DR_CP][5] = 50;                      /* the clap in the room (90 drowned it) */
    s->v[T_909][DR_LT][1] = 92;                      /* the toms: shorter than 9W9's (its low tom rang */
    s->v[T_909][DR_MT][1] = 88;                      /* on for 1.7 s, which reads as reverb) */
    s->v[T_909][DR_HT][1] = 90;
    s->v[T_FX][0][FX_DL_TYPE] = 1;                   /* tape delay, dotted eighths */
    s->v[T_MST][0][MST_RATIO] = 4;                   /* 4:1 */
    s->v[T_MST][0][MST_THRESH] = 64;                 /* -24 dB */
    s->v[T_MST][0][MST_MAKEUP] = 85;                 /* +16 dB: into the limiter */
    s->v[T_MST][0][MST_ATTACK] = 85;                 /* 10 ms: faster grabbed each kick hard enough to click */
    s->v[T_MST][0][MST_RELEASE] = 58;                /* 100 ms: it breathes with the beat */
    s->v[T_MST][0][MST_PUMP] = 21;                   /* 4 dB of 909-keyed pump */
    s->v[T_MST][0][MST_COMP1] = 95;                  /* the one-knob COMP's nearest to the squash above */
    s->v[T_FX][1][0] = (uint8_t)(16 + s->v[T_FX][0][FX_DL_WEAR] * 111 / 127);   /* TAPE (ui.c R_TAPE): on, its wear */
}

POLY_COLD void engine_sound_centre_drum_pans(sound_t *s)
{
    int t, v;
    for (t = T_909; t <= T_808; t++)
        for (v = 0; v < NDRUM && v < NVOICES_MAX; v++) {
            int i = engine_nparams(t, v) - 1;           /* PAN is every voice's last pot */
            const x0x_param_t *p = engine_param(t, v, i);
            if (p && xp_default(p) == 64 && xp_max(p) == 127)
                s->v[t][v][i] = 64;
        }
}

POLY_COLD void engine_apply_sound(const sound_t *s)
{
#ifdef X0X_MODULATION_PROJECT
    (void)engine_modulation_restore(3,0);
#endif
    int t, v, i;
    engine_set(T_MST, 0, MST_COMP1, s->v[T_MST][0][MST_COMP1]);   /* the macros first: the pots they set */
    engine_set(T_MST, 0, MST_DJF, s->v[T_MST][0][MST_DJF]);       /* follow as saved (a project's own sound) */
#ifdef X0X_808_RESTORE_OWNER
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++) {
            /* Select the saved instrument before its sound-owned pots. Each
             * parameter is still queued exactly once; assigned IDs stay fixed. */
            int selector=t==T_808?drum808_sound_selector(v):-1;
            if(selector>=0)engine_set(t,v,selector,s->v[t][v][selector]);
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if (i!=selector && (t != T_MST || i < MST_COMP1))
                    engine_set(t, v, i, s->v[t][v][i]);
        }
#else
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if (t != T_MST || i < MST_COMP1)
                    engine_set(t, v, i, s->v[t][v][i]);
#endif
    {unsigned c=engine_phase_config();cq_put(C_PHASE,c&255u,c>>8,0);}
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
    engine_synth_refresh(0);
#endif
    (void)engine_kick_restore();
}

void engine_drum(int kit, int voice, float vel)
{
    cq_put(C_DRUM, (uint32_t)kit, (uint32_t)voice, (uint32_t)(vel * 4095.0f));
}
void engine_bass_on(int part, int note, int accent, int slide)
{
    note=note<0?0:note>127?127:note;
    cq_put(C_BON, (uint32_t)part, (uint32_t)note, (uint32_t)((accent ? 1 : 0) | (slide ? 2 : 0)));
}
void engine_bass_off(int part) { cq_put(C_BOFF, (uint32_t)part, 0, 0); }
void engine_brk_live(int key, int down) {
#ifdef X0X_MEASURE_NO_BREAK_DSP
    (void)key;(void)down;
#else
    cq_put(C_BRK, (uint32_t)key, (uint32_t)(down != 0), 0);
#endif
}

/* ------------------------------------------------------- sequencer sink --- */
/* probability: each part's (and drum track's) chance on the step playing now, set by its T_PROB lane
 * before the step fires (motion_step runs first); 100 = always */
static uint8_t prob[NPARTS][NDRUM];
/* Stopped transaction only: an erased probability lane must not leave its
 * previously applied value in the audio cache. Each later step applies motion. */
void engine_probability_clear(int lane)
{if((unsigned)lane<24u)prob[lane<22?lane/11:lane-20][lane<22?lane%11:0]=100;}
static uint32_t prob_rng = 0x2545F491u;
static int prob_skip(int part, int v)                 /* ISR: 1 = this hit does not play */
{
    if(part<PART_BRK && seq_freeze_held(&seq,part<NKIT?part*NDRUM+v:part+20))return 0;
    uint32_t p = prob[part][v];
    if (p > 100u && p < PROB_COND + PROB_NCOND) {      /* A:B: the A-th of every B passes (seq_track_t.bars) */
        int a, b;
        prob_cond((int)p - PROB_COND, &a, &b);
        return (int)((seq.lane_sound ? seq_lane_cycles(&seq,part<NKIT?part*11+v:part+20) : seq.t[part].bars) % (uint32_t)b) != a - 1;
    }
    if (p >= 100u)
        return 0;
    prob_rng ^= prob_rng << 13;
    prob_rng ^= prob_rng >> 17;
    prob_rng ^= prob_rng << 5;
    return prob_rng % 100u >= p;
}
#include "runtime_diagnostics.inc"

static void s_drum(void *x, int kit, int v, float vel);
static int s_drum_seq(void *x, int kit, int v, float vel)
{
    if(kit==1&&v==0&&kick_preset_hold)return 0;
    if (prob_skip(kit, v))
        return 0;
    if(kit==1&&v==0)kick_latch();
    if(kit==1&&v==0&&d808.hybrid.cfg[HK_ENABLE]){
        int step=seq.lane_enabled?seq_lane_position(&seq,11):seq.t[1].pos;
        int tier=engine_kick_step_get(seq.ppat[1],step),velocity=drum808_resolve_velocity(&d808,vel,tier<0?0:tier);
        float resolved=(float)velocity/127.0f;master_key(&mst,kit,resolved);eng_hit[kit][v]=(uint8_t)(resolved>=1?255:(int)(resolved*255));
        drum808_trigger_resolved(&d808,v,resolved);return velocity+1;
    }
    s_drum(x, kit, v, vel);
    return 1;
}
static void s_drum(void *x, int kit, int v, float vel)
{
    (void)x;
    if(kit==1&&v==0&&kick_preset_hold)return;
    if(kit==1&&v==0)kick_latch();
    if (v == 0)                          /* BD (both kits' track 1): the master's PUMP key */
        master_key(&mst, kit, vel);
    if ((unsigned)kit < NKIT && (unsigned)v < NDRUM)   /* MIX's drum pages: the track's meter jumps */
        eng_hit[kit][v] = (uint8_t)(vel >= 1.0f ? 255 : (int)(vel * 255.0f));
    if (kit == 0)
        drum909_trigger(&d909, v, vel);
    else                                 /* the 808's unaccented hit sits at D8_VEL_NORMAL, not at our 909 level */
        drum808_trigger(&d808,v,(v==0&&d808.hybrid.cfg[HK_ENABLE])?vel:vel>=0.999f?1.0f:vel*(D8_VEL_NORMAL/(88.0f/127.0f)));
}
/* Shared checked trigger: the void compatibility callback must not duplicate it. */
static __attribute__((noinline)) int s_bon_checked(void *x,int p,int note,int acc,int sl)
{
    (void)x;
    if(prob_skip(PART_303A+p,0)) {
#ifdef X0X_ARP_PROTOTYPE
        source_off((unsigned)p,VOICE_SEQ);
#else
        slot_note_off(&b303[p]);
#endif
        return 0;}
#ifdef X0X_ARP_PROTOTYPE
    source_claim((unsigned)p,VOICE_SEQ);
#endif
    slot_note_on(&b303[p],note,acc,sl);return 1;
}
static void s_bon(void *x,int p,int note,int acc,int sl) { (void)s_bon_checked(x,p,note,acc,sl); }
static void s_bretune(void *x,int p,int note,int acc) { (void)x;
#ifdef X0X_ARP_PROTOTYPE
 if(arpeggio[p].enabled && voice_owner[p]!=VOICE_SEQ)return;
#endif
 slot_note_on(&b303[p],note,acc,1); }
static void s_boff(void *x, int p) { (void)x;
#ifdef X0X_ARP_PROTOTYPE
 source_off((unsigned)p,VOICE_SEQ);
#else
 slot_note_off(&b303[p]);
#endif
}
#ifdef X0X_MAIN_SAMPLER_STATE_FREE
/* Legacy saved/motion probability can consume the shared PRNG. Preserve the
 * exact draw event while removing the unavailable renderer's runtime state. */
static void s_brk(void *x,int step,int bar,float samples,int enabled)
{
    (void)x;(void)step;(void)bar;(void)samples;
    if(enabled)(void)prob_skip(PART_BRK,0);
}
static void s_brkstop(void *x){(void)x;}
#else
static uint8_t brk_applied[BRK_NSET];  /* the pattern settings the break was last given */
static void s_brk(void *x, int s16, int bar, float spb, int en)
{
    const brkpart_t *bp = &seq.pat[seq.ppat[TRK_BRK]].brk;
    int i;
    if (en && prob_skip(PART_BRK, 0))
        en = 0;
    (void)x;
    if (brk_hold)
        return;
    breaks_set_quiet(&brk, (!seq.lane_sound && bp->steps == 0) || (seq.mute & (1u << MUTE_BRK)));   /* unheard: stop decoding */
    for (i = 0; i < BRK_NSET; i++)       /* follow the playing pattern's settings (12 compares) */
        if (bp->set[i] != brk_applied[i]) {
            brk_applied[i] = bp->set[i];
            breaks_set(&brk, i, bp->set[i]);
        }
    breaks_pin(&brk, (seq.lane_sound?poly_break_slice(seq.pat,seq.lane_sound,seq.ppat[TRK_BRK],s16):(int)bp->slice[s16 & 15]) - 1);   /* the step's own slice, if it has one */
    breaks_step(&brk, s16 & 15, bar, spb, en);
}
static void s_brkstop(void *x) { (void)x; breaks_stop(&brk); }
#endif
static uint32_t midi_packet(uint8_t st,uint8_t d1,uint8_t d2)
{
    uint32_t cin=st>=0xF0?0x0Fu:(uint32_t)(st>>4);
    return cin|((uint32_t)st<<8)|((uint32_t)d1<<16)|((uint32_t)d2<<24);
}
static int s_midi_try(void *x,uint8_t st,uint8_t d1,uint8_t d2)
{ (void)x;return plat_midi_out(midi_packet(st,d1,d2)); }
static void s_midi(void *x,uint8_t st,uint8_t d1,uint8_t d2)
{ (void)s_midi_try(x,st,d1,d2); }
static int s_midi_pair(void *x,uint8_t st1,uint8_t n1,uint8_t v1,uint8_t st2,uint8_t n2,uint8_t v2)
{ (void)x;return plat_midi_pair(midi_packet(st1,n1,v1),midi_packet(st2,n2,v2)); }

static int s_midi_batch(void *x,const uint32_t *packets,uint32_t count)
{ (void)x;return plat_midi_batch(packets,count); }
static void s_midi_cancel(void *x) { (void)x;plat_midi_cancel(); }
static void s_clock_retire(void *x,uint8_t mask){(void)x;plat_midi_retire_clock(mask);}
static void s_midi_transport_cancel(void *x) { (void)x;plat_midi_transport_cancel(); }
#define MIDI_CANCEL_SINK s_midi_cancel
#define MIDI_TRANSPORT_CANCEL_SINK s_midi_transport_cancel

static void s_step(void *x, int t, int p)
{
#ifdef X0X_MODULATION_PROTOTYPE
    if(t>=PART_303A&&t<=PART_303B)modulation_step_event((unsigned)(t-PART_303A));
#endif
    (void)x;
    eng_step[t] = (uint8_t)p;
    if (mot_on && !seq.song_audition)
        motion_step(&mot, t, seq.ppat[t], p, seq_next_step(&seq, t, p), seq_part_len(&seq, t));
}

/* --------------------------------------------------------------- motion --- */
static int mot_base(void *x, int t, int v, int i)
{
    (void)x;
    if (t >= NTARGETS)
        return 100;                                   /* T_PROB: always */
    return mot_base_snd ? mot_base_snd->v[t][v][i] : 0;
}
static void mot_apply(void *x, int t, int v, int i, int val)
{
    (void)x;
    if (t == T_PROB) {
        if ((v >> 4) < NPARTS && (v & 15) < NDRUM)
            prob[v >> 4][v & 15] = (uint8_t)val;
    } else if (t < NTARGETS)
        apply_param(t, v, i, val);
}

int engine_motion_part(int t, int v)
{
    switch (t) {
    case T_909: return PART_909;
    case T_808: return PART_808;
    case T_303: return PART_303A + (v & 1);
    case T_BRK: return PART_BRK;
    case T_MIX: return v < NPARTS ? v : PART_909;
    case T_PROB: return (v >> 4) < NPARTS ? v >> 4 : PART_909;
    default: return PART_909;                     /* FX, master: the bar */
    }
}
int engine_motion_value(int k) { return motion_value(&mot, k); }
void engine_motion_rec(int k) { motion_req_rec(&mot, k); }
void engine_motion_hold(int k) { motion_req_hold(&mot, k); }
#ifdef X0X_SCOPED_LOCKS_PROJECT
#include "generation_guard.inc"
#endif
#ifdef X0X_AUTO_BREAK_MIDI
/* Pure look-ahead: the sequencer fires notes before incrementing its clock.
 * Do not advance the audio owner or consume its anti-click change witness. */
static void s_auto_stop(void *ctx){(void)ctx;pb_automatic_stop(&performance,&seq);}
static uint32_t s_auto_midi_mask(void *ctx,unsigned next_pulse){
 (void)ctx;cao_state *a=&performance.automatic;
 if(!performance.enabled)return 0;
#ifndef X0X_PERFORMANCE_MIDI_MUTE
 if(!a->enabled_mask)return 0;
#else
 uint32_t gate_tick=performance.tick;
#endif
 uint32_t mask=a->mask;
 int fresh=seq.playing && seq.fade_run_epoch!=performance.run_epoch;
 if(!seq.ext && !seq.clock.pending && !(seq.clock.flags&CLOCK_RETIRED) && seq.clock.state!=CLOCK_LOST && seq.clock.state!=CLOCK_TRANSITION && (!pb_clock_blocked(&performance,&seq) || fresh)){
  uint64_t pulse=((uint64_t)seq.clock.tick_hi<<32)|seq.clock.tick_lo;
  if(next_pulse && pulse!=UINT64_MAX)pulse++;
#ifdef X0X_PERFORMANCE_MIDI_MUTE
  if(!fresh && performance.clock_seen && pulse>=performance.origin){
   uint32_t projected=performance.resume_tick+(uint32_t)(pulse-performance.origin)*4u;
   if((int32_t)(projected-gate_tick)>0)gate_tick=projected;
  }
#endif
  mask=cab_mask(&a->config,cao_project_position(a,pulse,seq.fade_run_epoch,seq.playing,seq.fade_from_top),0,seq.playing)&UINT32_C(0xffffff);
 }
#ifdef X0X_PERFORMANCE_MIDI_MUTE
 mask|=mc_silent_mask(&performance.controls,&performance.config,gate_tick)&UINT32_C(0xffffff);
 if(!a->enabled_mask && !mask)return 0;
#endif
 return mask|UINT32_C(0x80000000);
}
#endif
static const seq_sink_t SINK = {s_drum_seq, s_bon, s_boff, s_brk, s_brkstop, s_midi, s_step, 0, s_bretune, s_bon_checked, s_midi_try, s_midi_pair, s_midi_batch, MIDI_CANCEL_SINK, MIDI_TRANSPORT_CANCEL_SINK,s_clock_retire
#ifdef X0X_ARP_PROTOTYPE
 ,s_arp_generated,s_arp_projected,s_arp_clear
#endif
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,s_locked_mutate,s_variation_domain
#endif
#ifdef X0X_HIERARCHY_VARIATION
 ,s_variation_gate_allowed
#endif
#ifdef X0X_AUTO_BREAK_MIDI
 ,s_auto_midi_mask,s_auto_stop
#endif
};

#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
#ifndef X0X_DUAL_SYNTH_PROTOTYPE
#error Octave fold requires the indexed dual synth prototype
#endif
#include "octave_fold.h"
/* Versioned per-part project controls. No CC or live-wire binding. */
#define fold_config (proj.synth.fold)
static uint8_t fold_result[2]; /* 0 no event/reset, 1 played, 2 no equivalent */
POLY_COLD int engine_fold_get(unsigned part,int field){
 if(part>=2 || field<0 || field>3)return -1;
 unsigned c=fold_config[part];if(field==3)return fold_result[part];
 if(field==0)return(c>>14)&1u;if(field==1)return c?c&127u:48;
 return c?(c>>7)&127u:71;
}
POLY_COLD int engine_fold_set(unsigned part,int enabled,int low,int high){
 if(part>=2 || enabled<0 || enabled>1 || low<0 || high>127 || low>high || project_write_protected() || !synth_project_valid(&proj.synth))return 0;
 if(!engine_transport_reserve())return 0;
 uint32_t saved=plat_control_enter();
 if(seq.playing || seq.req_start || seq.req_cont || synth_busy_locked(part)){plat_control_leave(saved);engine_transport_release();return 0;}
 fold_config[part]=(uint16_t)((!enabled && low==48 && high==71)?0:0x8000u|((unsigned)enabled<<14)|((unsigned)high<<7)|(unsigned)low);
 fold_result[part]=0;plat_control_leave(saved);engine_transport_release();return 1;
}
void engine_fold_reset(void){
 uint32_t saved=plat_control_enter();
 if(!seq.transport_hold || seq.playing){plat_control_leave(saved);return;}
 if(fold_config[0] || fold_config[1])engine_notes_clear();
 fold_result[0]=fold_result[1]=0;
 plat_control_leave(saved);
}
static POLY_COLD int fold_incoming(unsigned part,uint8_t *note){
 unsigned c=fold_config[part];int result=1;
 if(c&0x4000u)result=octave_fold_note(*note,c&127u,(c>>7)&127u,1,note);
 fold_result[part]=(uint8_t)(result==1?1:2);return result==1;
}
#endif

#ifdef X0X_ARP_PROTOTYPE
static int s_arp_projected(void *ctx,int part,uint8_t *note){(void)ctx;return fold_incoming((unsigned)part,note);}
POLY_COLD int engine_arp_get(unsigned part,int field){return part>=2 || field<0 || field>5?-1:field==5?voice_owner[part]:field?arpeggio[part].note[field-1]:arpeggio[part].enabled;}
POLY_COLD int engine_arp_set(unsigned part,int enabled,const uint8_t notes[4]){
 if(part>=2 || enabled<0 || enabled>1 || !notes || project_write_protected() || !synth_project_valid(&proj.synth))return 0;for(unsigned i=0;i<4;i++)if(notes[i]>127)return 0;
 if(!engine_transport_reserve())return 0;uint32_t saved=plat_control_enter();
 if(seq.playing || seq.req_start || seq.req_cont || synth_busy_locked(part)){plat_control_leave(saved);engine_transport_release();return 0;}
 arpeggio[part].enabled=(uint8_t)enabled;for(unsigned i=0;i<4;i++)arpeggio[part].note[i]=notes[i];voice_owner[part]=VOICE_NONE;voice_channel[part]=255;
 plat_control_leave(saved);engine_transport_release();return 1;
}
void engine_arp_reset(void){
 uint32_t saved=plat_control_enter();if(!seq.transport_hold || seq.playing){plat_control_leave(saved);return;}
 s_arp_clear(0);for(unsigned part=0;part<2;part++){voice_owner[part]=VOICE_NONE;voice_channel[part]=255;}
 seq.generated_mask=0;plat_control_leave(saved);
}
#endif

#ifdef X0X_VOICE_PROFILES
/* Caller owns stopped transport and selected synth admission reservations. */
POLY_COLD int engine_voice_profile_match(unsigned mask){
 if(!mask||mask>3)return 0;uint32_t saved=plat_control_enter();int match=1;
 for(unsigned part=0;part<2;part++)if(mask&(1u<<part)){
  unsigned config=engine_synth_config(part);int active=phase_active(&b303[part]);
  if((synth_edit_mask&&synth_edit_mask!=mask)||cq_w!=cq_r||b303[part].gate||(!b303[part].idle&&b303[part].amp_y>0.00001f)||seq.bass_notes_out[part]!=255||bass_held[part]!=255||voice_owner[part]!=VOICE_NONE||active!=!!(config&128u)||(active&&b303[part].r_b[0]!=(float)config))match=0;
  for(unsigned i=0;i<BASS303_NPARAMS;i++)if(b303[part].pot[i]!=proj.sound.v[T_303][part][i])match=0;
 }
 plat_control_leave(saved);return match;
}
POLY_COLD void engine_voice_profile_reset(unsigned fold_mask,unsigned arp_mask){
 uint32_t saved=plat_control_enter();
 for(unsigned part=0;part<2;part++){
  if(fold_mask&(1u<<part))fold_result[part]=0;
  if(arp_mask&(1u<<part)){voice_owner[part]=VOICE_NONE;voice_channel[part]=255;bass_held[part]=255;}
 }
 plat_control_leave(saved);
}
POLY_COLD void engine_voice_profile_commit(const void *data,unsigned phase_mask,unsigned fold_mask,unsigned arp_mask){
 const project_t *candidate=(const project_t *)data;uint32_t saved=plat_control_enter();
 for(unsigned part=0;part<2;part++){
  if(phase_mask&(1u<<part)){
   if(!part)proj.synth.phase_a=candidate->synth.phase_a;
   else{proj.variant.schema=candidate->variant.schema;proj.arr.song.rsv[0]=candidate->arr.song.rsv[0];proj.arr.song.rsv[1]=candidate->arr.song.rsv[1];}
   engine_synth_refresh(part);
  }
  if(fold_mask&(1u<<part))proj.synth.fold[part]=candidate->synth.fold[part];
  if(arp_mask&(1u<<part))proj.synth.arp[part]=candidate->synth.arp[part];
 }
 plat_control_leave(saved);engine_voice_profile_reset(fold_mask,arp_mask);
}
#endif

/* ---------------------------------------------------------------- MIDI in --- */
static uint8_t bass_held[NBASS];       /* note held from MIDI, for legato = slide */
int engine_midi_channel_allowed(int channel)
{ return channel==255 || proj.variant.arrangement.pad_channel==255 || channel!=proj.variant.arrangement.pad_channel; }
void engine_notes_clear(void)
{
    uint32_t saved=plat_control_enter();
    if(seq.pat)seq_notes_clear(&seq,&SINK);
    bass_held[0]=bass_held[1]=255;
    plat_control_leave(saved);
}

static void midi_in(uint32_t pkt)
{
    if (seq.song_audition) return; /* internal audition ignores external clocks, transport and notes */
    uint8_t st = (uint8_t)(pkt >> 8), d1 = (uint8_t)(pkt >> 16) & 0x7F, d2 = (uint8_t)(pkt >> 24) & 0x7F;
    uint8_t ch = st & 0x0F, ty = st & 0xF0;
    int k, v;
    if((st==248u||st==250u||st==251u||st==252u) && !seq_clock_admit(&seq,(pkt>>4)&15u,st))return;
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    seq_stamp_packet(&seq,pkt);
#endif
    switch (st) {
    case 0xF8: seq_ext_clock(&seq); return;
    case 0xFA: seq_start(&seq); return;
    case 0xFB: seq_continue(&seq); return;
    case 0xFC: seq_stop(&seq); return;
    default: break;
    }
    if (ty == 0x90 && d2 == 0)
        ty = 0x80;
    for (k = 0; k < NKIT; k++)                          /* each part on its own channel (GLO): the drum */
        if (seq.ch[k] == ch && ty == 0x90) {             /* machines on GM drum notes */
            static const uint8_t GM[NDRUM] = {36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51};
            static const uint8_t GM8[NDRUM] = {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42};
            for (v = 0; v < NDRUM; v++)
                if ((k ? GM8 : GM)[v] == d1)
                    s_drum(0, k, v, (float)d2 / 127.0f);
        }
    for (k = 0; k < NBASS; k++)                         /* the 303s: overlapping notes slide */
        if (seq.ch[TRK_BASS0 + k] == ch) {
#ifdef X0X_ARP_PROTOTYPE
            if(ty==0x90 && (synth_edit_mask&(1u<<k)))continue;
#endif
            if (ty == 0x90) {
                uint8_t note=d1;
                if(arrangement_bass_mode(seq.arrangement.flags,k)==BASS_FOLLOW_SCALE && !seq_bass_resolve(&seq,k,d1,0,&note)){
#ifdef X0X_ARP_PROTOTYPE
                    source_off((unsigned)k,VOICE_MIDI);
#else
                    slot_note_off(&b303[k]);
#endif
                    bass_held[k]=255;continue;
                }
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
                if(!fold_incoming((unsigned)k,&note)){
#ifdef X0X_ARP_PROTOTYPE
                    source_off((unsigned)k,VOICE_MIDI);
#else
                    slot_note_off(&b303[k]);
#endif
                    bass_held[k]=255;continue;}
#endif
#ifdef X0X_ARP_PROTOTYPE
                if(arpeggio[k].enabled){voice_owner[k]=VOICE_MIDI;voice_channel[k]=ch;}
#endif
                slot_note_on(&b303[k], note, d2 >= 100, bass_held[k] != 255);
                bass_held[k] = d1;
            } else if (ty == 0x80 && bass_held[k] == d1
#ifdef X0X_ARP_PROTOTYPE
                       && (!arpeggio[k].enabled || voice_owner[k]==VOICE_MIDI)
#endif
            ) {
                slot_note_off(&b303[k]);
#ifdef X0X_ARP_PROTOTYPE
                voice_owner[k]=VOICE_NONE;voice_channel[k]=255;
#endif
                bass_held[k] = 255;
            }
        }
#ifndef X0X_MAIN_SAMPLER_STATE_FREE
    if (seq.ch[TRK_BRK] == ch && (ty == 0x90 || ty == 0x80) && d1 >= 36 && d1 <= 43)   /* the break's slices */
        breaks_live(&brk, d1 - 36, ty == 0x90);
#endif
}

/* ---------------------------------------------------------------- render --- */
/* One outer-block transaction drain: keep queue/MIDI work in an explicit
 * measured callee, before render dispatch; no event-loop or ownership change. */
static __attribute__((noinline,minsize)) void drain(void)
{
    uint32_t r = cq_r, pkt;
    int guard = 64;
    uint32_t strip_dirty = 0;
#ifdef X0X_ARP_PROTOTYPE
    source_routes();
#endif
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(performance_applied_epoch!=performance_epoch){performance_reset_from_project();performance_applied_epoch=performance_epoch;}
#endif
    while (r != cq_w) {
        uint32_t c = cq[r % CQ], type = c >> 28, a = (c >> 20) & 0xFFu, b = (c >> 12) & 0xFFu, v = c & 0xFFFu;
        r++;
        if(type==C_PHASE){
            if(b==126u||b==127u){for(int f=0;f<HK_COUNT;f++)kick_next[f]=proj.kick.cfg[f];kick_sample_valid=(uint8_t)v;
                if(b==126u){for(int f=0;f<engine_nparams(T_808,0);f++)apply_param(T_808,0,f,proj.sound.v[T_808][0][f]);strip_cfg[11]=proj.variant.strip[11];drum808_strip_set(&d808,0,&strip_cfg[11]);d808.hybrid.rng=808;}
                if(engine_kick_idle())kick_latch();
            }else if(b>0u&&b<128u){unsigned field=b-1u;if(field<HK_COUNT){kick_next[field]=(uint8_t)v;if(field==HK_SOURCE)kick_sample_valid=(uint8_t)((v&255u)!=4u||(v&256u)!=0);if(engine_kick_idle())kick_latch();}}
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
            else phase_select(&b303[v==1u?0:1],a|(b<<8));
#else
            else phase_select(&b303[1],a|(b<<8));
#endif
        }
        else if (type < 8u)
            apply_param((int)type, (int)a, (int)b, (int)v);
        else if (type == C_DRUM)
            s_drum(0, (int)a, (int)b, (float)v / 4095.0f);
        else if (type == C_BON && a < NBASS) {
#ifdef X0X_ARP_PROTOTYPE
            if(synth_edit_mask&(1u<<a))continue;
#endif
            uint8_t note=(uint8_t)(b>127?127:b);
            if(arrangement_bass_mode(seq.arrangement.flags,a)!=BASS_FOLLOW_SCALE || seq_bass_resolve(&seq,(int)a,note,0,&note))
            {
#ifdef X0X_ARP_PROTOTYPE
                source_claim(a,VOICE_AUDITION);
#endif
                slot_note_on(&b303[a],note,(int)(v&1u),(int)((v>>1)&1u));
            }
            else {
#ifdef X0X_ARP_PROTOTYPE
                source_off(a,VOICE_AUDITION);
#else
                slot_note_off(&b303[a]);
#endif
            }
        }
        else if (type == C_BOFF && a < NBASS){
#ifdef X0X_ARP_PROTOTYPE
            source_off(a,VOICE_AUDITION);
#else
            slot_note_off(&b303[a]);
#endif
        }
#ifdef X0X_MAIN_SAMPLER_STATE_FREE
        else if(type==C_BRK) { /* consume the unavailable legacy command */ }
#else
        else if (type == C_BRK && !brk_hold)
            breaks_live(&brk, (int)a, (int)b);
#endif
        else if (type == C_LANE) {if(b<25 && v<2 && seq.playing && (a==255u || seq.ppat[poly_part((int)b)]==a))seq_lane_mark_pending(&seq,(int)b,(int)v);seq.lane_sound=(proj.variant.arrangement.flags&POLY_FLAG)?(uint8_t *)&proj.sound:0;if(!seq.playing)seq.lane_enabled=(uint8_t)(seq.lane_sound && poly_mode(seq.lane_sound));}
        else if(type==C_ARR && (a==3 || a==5)){
            uint32_t next=cq[r%CQ],g=v|(((next>>12)&255u)<<12)|((next&4095u)<<20);
            if(r!=cq_w && (next>>28)==C_ARR && ((next>>20)&255u)==4u){
                r++;
                if(!(seq.clock.flags&CLOCK_RETIRED) && seq.clock.generation!=UINT32_MAX && g==seq.clock.generation+1u){
                    if(a==3)seq_clock_request(&seq,(uint8_t)b,&SINK);
                    else{
                        plat_midi_retire_clock((uint8_t)(1u<<b));
                        if((seq.clock.role_source&3u)==CLOCK_LEGACY || ((seq.clock.role_source&3u)==CLOCK_FOLLOW && (seq.clock.role_source>>2)==b)){
                            seq_transport_retire_cause(&seq,5);seq.ext_pending=0;plat_midi_transport_cancel();
                        }else{seq.clock.generation=g;seq.clock.flags=(uint8_t)((seq.clock.flags&~CLOCK_CONFIG_APPLIED)|CLOCK_INVALIDATED);}
                    }
                }
            }
        }
#ifdef X0X_SYNTH_FADE_PROTOTYPE
        else if(type==C_ARR && a==241u){
            if(cq_w-r>=3){
                uint32_t epoch=cq[r%CQ],clock=cq[(r+1)%CQ],token=cq[(r+2)%CQ];r+=3;
                unsigned status;
                if(epoch!=performance_applied_epoch || clock!=seq.clock.generation)status=PR_STALE;
                else if(pb_clock_blocked(&performance,&seq))status=PR_HELD;
                else if(!performance.enabled)status=PR_UNAVAILABLE;
                else{int result=performance_command(b,v);status=result==MC_CHANGED?PR_CHANGED:result==MC_NO_CHANGE?PR_NO_CHANGE:PR_INVALID;}
                performance_finish(token,status);
            }
        }
        else if(type==C_ARR && a==240u){
            /* Producer publishes all three words with one cursor update. */
            if(cq_w-r>=2){
                uint32_t epoch=cq[r%CQ],clock=cq[(r+1)%CQ];r+=2;
                if(epoch==performance_applied_epoch && clock==seq.clock.generation && !pb_clock_blocked(&performance,&seq))performance_command(b,v);
            }
        }
#endif
        else if (type == C_ARR) {
            if(a==1){seq_notes_clear(&seq,&SINK);bass_held[0]=bass_held[1]=255;
#ifndef X0X_MAIN_SAMPLER_STATE_FREE
                for(int key=0;key<8;key++)breaks_live(&brk,key,0);
#endif
            }
            seq.lane_sound=(proj.variant.arrangement.flags&POLY_FLAG)?(uint8_t *)&proj.sound:0;
            if(!seq.playing)seq.lane_enabled=(uint8_t)(seq.lane_sound && poly_mode(seq.lane_sound));
            phase_select(&b303[1],engine_phase_config());
#ifdef X0X_DUAL_SYNTH_PROTOTYPE
            phase_select(&b303[0],engine_synth_config(0));
#endif
            seq_arrangement_apply_flags(&seq);seq.send_notes=(uint8_t)((proj.variant.arrangement.flags&ARR_NOTES_OUT)!=0);proj.set.notes_out=seq.send_notes;
            if(a==2)seq_cc_reconcile(&seq,&SINK);
        }
        else if (type == C_ARR_QUEUE) seq_arrangement_queue(&seq, (uint8_t)a);
        else if (type == C_STRIP && a < 25u) {
            uint32_t val = v | ((b & 15u) << 12);
            switch (b >> 4) {
            case 0: strip_cfg[a].highpass_hz = (uint16_t)val; break;
            case 1: strip_cfg[a].lowpass_hz = (uint16_t)val; break;
            case 2: strip_cfg[a].boost_db = (uint8_t)val; break;
            case 3: strip_cfg[a].ceiling_db = (uint8_t)val; break;
            case 4: strip_cfg[a].release_ms = (uint8_t)val; break;
            case 5: strip_cfg[a].flags = (uint8_t)val; break;
            }
            strip_dirty |= 1u << a;
        }
    }
    cq_r = r;
    strip_block_begin(strip_dirty);
    seq_midi_prepare(&seq,plat_midi_connected(),&SINK);
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    seq_stamp_begin(&seq);
#endif
    while (guard-- && plat_midi_in(&pkt))
        midi_in(pkt);
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    seq_stamp_finish(&seq);
#endif

}

static float part_peak[NPARTS] POOL;
/* part_peak starts/reset to0 and only increases. For positive fixed gain,
 * rounded multiplication is monotone: max(abs(x)*g) == max(abs(x))*g.
 * Keep the existing accumulated peak; nonpositive/NaN gain cannot raise it. */
__attribute__((noinline)) static void meter(int p,const float *x,float g,uint32_t n)
{
    if(!(g>0.0f))return;
    float raw=0.0f;
    for(uint32_t i=0;i<n;i++){
        float a=fm_fabsf(x[i]);
        if(a>raw)raw=a;
    }
    float pk=raw*g;
    if(pk>part_peak[p])part_peak[p]=pk;
}

/* dry into L and R by the part's pan; the sends stay mono (the reverb and delay make the width) */
/* a mix gain that glides to its target (one pole, ~10 ms) instead of stepping each block, which
 * zippered on quick turns of LEVEL, PAN or a send. cur < 0: never used, takes the target at once
 * (no fade-in at boot); settled, cur IS the target, so the product is the unsmoothed one exactly */
typedef struct { float cur, tgt; } glide_t;
#define GLIDE_A 0.0022651f                                /* 1 - exp(-1 / (10 ms * 44.1 kHz)) */
static void glide_set(glide_t *g, float t)
{
    g->tgt = t;
    if (g->cur < 0.0f)
        g->cur = t;
}
__attribute__((noinline)) static void add_glide(float *dst, const float *src, glide_t *g, uint32_t n)
{
    uint32_t i;
    float c = g->cur, t = g->tgt;
    if (c == t) {
        if (c != 0.0f)
            for (i = 0; i < n; i++)
                dst[i] += src[i] * c;
        return;
    }
    for (i = 0; i < n; i++) {
        c += (t - c) * GLIDE_A;
        dst[i] += src[i] * c;
    }
    if (fm_fabsf(t - c) < 1e-5f)
        c = t;
    g->cur = c;
}
/* each part's gains: dry left and right, its reverb and delay sends, and (drums) the voices' own sends */
enum { GL_L, GL_R, GL_REV, GL_DLY, GL_VREV, GL_VDLY, GL_N };
static glide_t mix_glide[NPARTS][GL_N] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}};
static void mix_targets(int p, float g)                     /* g: the part level */
{
    glide_set(&mix_glide[p][GL_L], g * mix_pl[p]);
    glide_set(&mix_glide[p][GL_R], g * mix_pr[p]);
    glide_set(&mix_glide[p][GL_REV], g * mix_rev[p]);
    glide_set(&mix_glide[p][GL_DLY], g * mix_dly[p]);
    glide_set(&mix_glide[p][GL_VREV], g);
    glide_set(&mix_glide[p][GL_VDLY], g);
}

#if X0X_DEBUG
/* development: what one block cost, for the worst-block record (main_fm1.c render_block) */
volatile uint32_t eng_dbg_wait, eng_dbg_nsub;  /* 24 MHz ticks waiting for core 1, stretches */
#endif

/* the mix of one stretch between two events: dry left and right, the reverb and delay sends;
 * t0..tr the 808's scratch, kbuf the break's, mono the 909's kit send */
#ifndef X0X_MEASURE_NO_BREAK_DSP
static float dry_l[256], dry_r[256], rev[256], dly[256], t0[256], t1[256], t2[256], tr[256], kbuf[256], mono[256];
#elif defined(X0X_ENGINE_SCRATCH_RAMTEXT)
#define ENGINE_RENDER_SCRATCH __attribute__((section(".render_scratch"),aligned(4)))
static float dry_l[256] ENGINE_RENDER_SCRATCH;
static float dry_r[256] ENGINE_RENDER_SCRATCH;
static float rev[256] ENGINE_RENDER_SCRATCH;
static float dly[256] ENGINE_RENDER_SCRATCH;
static float t0[256] ENGINE_RENDER_SCRATCH;
static float t1[256] ENGINE_RENDER_SCRATCH;
static float t2[256] ENGINE_RENDER_SCRATCH;
static float tr[256] ENGINE_RENDER_SCRATCH;
static float mono[256] ENGINE_RENDER_SCRATCH;
#undef ENGINE_RENDER_SCRATCH
#else
static float dry_l[256], dry_r[256], rev[256], dly[256], t0[256], t1[256], t2[256], tr[256], mono[256];
#endif
#ifdef X0X_ENGINE_SCRATCH_RAMTEXT
#ifndef X0X_MEASURE_NO_BREAK_DSP
#error Render scratch placement requires the main synth/drum profile
#endif
/* Called before engine initialization and before either audio owner starts. */
POLY_COLD void engine_render_scratch_clear(void)
{
    for (unsigned i=0;i<256;i++)
        dry_l[i]=dry_r[i]=rev[i]=dly[i]=t0[i]=t1[i]=t2[i]=tr[i]=mono[i]=0.0f;
}
#endif

/* a glide applied in place to a buffer that started at zero: buf * c is 0 + buf * c exactly, so this
 * is add_glide(zeros, buf) to the bit (the same steps of c) */
/* Paired disjoint buffers retain each channel's original operations and state.
 * Interleave only independent channels; no reassociation or shared glide. */
__attribute__((noinline)) static void scale_glide_pair(float *left,float *right,glide_t *a,glide_t *b,uint32_t n)
{
    uint32_t i;
    float ca=a->cur,ta=a->tgt,cb=b->cur,tb=b->tgt;
    const int ma=ca!=ta,mb=cb!=tb;
    if (!ma && !mb) {
        for(i=0;i<n;i++){left[i]*=ca;right[i]*=cb;}
        return;
    }
    for(i=0;i<n;i++){
        if(ma)ca+=(ta-ca)*GLIDE_A;
        if(mb)cb+=(tb-cb)*GLIDE_A;
        left[i]*=ca;right[i]*=cb;
    }
    if(ma){if(fm_fabsf(ta-ca)<1e-5f)ca=ta;a->cur=ca;}
    if(mb){if(fm_fabsf(tb-cb)<1e-5f)cb=tb;b->cur=cb;}
}

static int brk_silent_now = 1;
/* New strip work stays in explicit measured callees, replacing the existing raw
 * renderer call at each legacy site. No new loop callsites in engine_render. */
#ifdef X0X_MODULATION_PROTOTYPE
#include "modulation_engine.inc"
#ifdef X0X_HYBRID_MOD_PROFILES
#include "hybrid_mod_engine.inc"
#endif
#endif
__attribute__((noinline)) static int bass_strip_render(int b, float *buf, uint32_t n)
{
    int idle = b303[b].idle;
#ifdef X0X_MODULATION_PROTOTYPE
    if(modulation_tail_active((unsigned)b))idle=0;
    modulation_render(b,buf,n);
#else
    slot_render(&b303[b],buf,(int)n);
#endif
    if (!idle || sound_strip_active(&mono_strip[b])) {
        mono_strip_process(b,buf,n);
        idle = 0;
    }
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    pb_apply(&performance,b,buf,n);
#endif
    return idle;
}
#ifndef X0X_MEASURE_NO_BREAK_DSP
__attribute__((noinline)) static void break_strip_render(uint32_t n)
{
    brk_silent_now = breaks_silent(&brk);
    breaks_render(&brk,kbuf,(int)n);
    if (!brk_silent_now || sound_strip_active(&mono_strip[2])) {
        mono_strip_process(2,kbuf,n);
        brk_silent_now = 0;
    }
}

#endif

/* the second core's job (or the first's, after its own part, with one core): the 808 into t0..tr
 * and the break into kbuf; arg bit 8: not timed (the cycle counter is the first core's). Nothing
 * here is mixed: the first core does that afterwards, in one core's order */

static uint8_t d808_was_active;
static void core2_job(uint32_t arg)
{
    uint32_t n = arg & 0xFFu ? arg & 0xFFu : 256u, i, timed = !(arg & 0x100u), pt = timed ? plat_cycles() : 0;
    d808_was_active = (uint8_t)drum808_active(&d808);
    if (d808_was_active) {                                /* silent, it does nothing (and is not mixed) */
        for (i = 0; i < n; i++)
            t0[i] = t1[i] = t2[i] = tr[i] = 0.0f;
        drum808_render_st(&d808, t0, tr, t1, t2, (int)n);
    } else
        drum808_pan_settle(&d808);
    if (timed) {
        PROF_ADD(PR_808, pt);
        pt = plat_cycles();
    }
#ifndef X0X_MEASURE_NO_BREAK_DSP
    if (!brk_hold) {
        break_strip_render(n);
    }
#endif

    if (timed)
        PROF_ADD(PR_BRK, pt);
}

/* a drum machine's mix, from its render (L, R, voice sends; mono, its kit send) */
__attribute__((noinline)) static void kit_sends(int b, const float *m, uint32_t n)
{
    add_glide(rev, m, &mix_glide[b][GL_REV], n);
    add_glide(dly, m, &mix_glide[b][GL_DLY], n);
    meter(b, m, mix_level[b], n);
}

/* one stretch: the 909 (into the mix, in place) and the 303s here while the second core renders the
 * 808 and the break; then those are mixed in, in the order one core always used (909, 808, 303 A,
 * 303 B, break): the same sums either way */
#ifdef X0X_SYNTH_FADE_PROTOTYPE
/* Audio owner publishes immutable track snapshots before dispatching core2.
 * Both workers have joined before another prepare can overwrite these. */
__attribute__((noinline)) static void performance_block_begin(uint32_t n){
    pb_prepare(&performance,&seq,n);
    drum909_voice_gains(performance.enabled?performance.drum_block:0);
    drum808_track_gains(performance.enabled?performance.drum_block+11:0);
}
#endif
static void render_sub(float *out_l, float *out_r, uint32_t n)
{
    float *bb[NBASS] = {out_l, out_r};
    int idle[NBASS], b;
    uint32_t arg = n & 0xFFu, i, pt;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    performance_block_begin(n);
#endif
    int on2 = plat_cpu2_run(core2_job, arg | 0x100u);
    for (i = 0; i < n; i++)
        dry_l[i] = dry_r[i] = rev[i] = dly[i] = 0.0f;
    {   /* the 909, straight into the mix: L, R and its voices' sends, then scaled in place */
        PROF_T(p9);
        if (!drum909_active(&d909)) {
            drum909_render(&d909, mono, mono, mono, (int)n);   /* writes nothing; advances the noise */
            drum909_pan_settle(&d909);                    /* silent: pans move at once, no glide */
        } else {
            /* mono is first-core scratch here; core2 owns t0/t1/t2/tr/kbuf.
             * It is filled with the completed kit mix immediately afterward. */
            drum909_render_st_scratch(&d909, dry_l, dry_r, rev, dly, (int)n, mono);
            mix_targets(PART_909, mix_level[PART_909]);
            for (i = 0; i < n; i++)                       /* the kit send: the whole machine, both sides */
                mono[i] = (dry_l[i] + dry_r[i]) * 0.5f;   /* (centred: L exactly) */
            scale_glide_pair(dry_l,dry_r,&mix_glide[PART_909][GL_L],&mix_glide[PART_909][GL_R],n);
            scale_glide_pair(rev,dly,&mix_glide[PART_909][GL_VREV],&mix_glide[PART_909][GL_VDLY],n);
            kit_sends(PART_909, mono, n);
        }
        PROF_ADD(PR_909, p9);
    }
    for (b = 0; b < NBASS; b++) {
        PROF_T(pb);
        idle[b] = bass_strip_render(b,bb[b],n);
        PROF_ADD(2 + b, pb);
    }
    pt = plat_cycles();
#if X0X_DEBUG
    eng_dbg_nsub++;
    {
        uint32_t w0 = plat_ticks24();
        int failed = on2 && plat_cpu2_wait();
        eng_dbg_wait += plat_ticks24() - w0;
        if (failed)
            on2 = 0;
    }
    if (!on2)
#else
    if (slow_block_wait(on2))
#endif
        core2_job(arg);                                   /* one core (or the second failed): here */
    else
        PROF_ADD(PR_808, pt);                             /* what the first core waited for the second */
    if (d808_was_active) {
        mix_targets(PART_808, mix_level[PART_808]);
        add_glide(dry_l, t0, &mix_glide[PART_808][GL_L], n);
        add_glide(dry_r, tr, &mix_glide[PART_808][GL_R], n);
        add_glide(rev, t1, &mix_glide[PART_808][GL_VREV], n);
        add_glide(dly, t2, &mix_glide[PART_808][GL_VDLY], n);
        for (i = 0; i < n; i++)
            t0[i] = (t0[i] + tr[i]) * 0.5f;
        kit_sends(PART_808, t0, n);
    }
    for (b = 0; b < NBASS; b++) {
        int p = PART_303A + b;
        if (idle[b])
            continue;
        mix_targets(p, mix_level[p]);
        add_glide(dry_l, bb[b], &mix_glide[p][GL_L], n);
        add_glide(dry_r, bb[b], &mix_glide[p][GL_R], n);
        add_glide(rev, bb[b], &mix_glide[p][GL_REV], n);
        add_glide(dly, bb[b], &mix_glide[p][GL_DLY], n);
        meter(p, bb[b], mix_level[p], n);
    }
#ifndef X0X_MEASURE_NO_BREAK_DSP
    if (!brk_hold && !brk_silent_now) {
        float g = mix_level[PART_BRK];
        mix_targets(PART_BRK, g);
        add_glide(dry_l, kbuf, &mix_glide[PART_BRK][GL_L], n);
        add_glide(dry_r, kbuf, &mix_glide[PART_BRK][GL_R], n);
        add_glide(rev, kbuf, &mix_glide[PART_BRK][GL_REV], n);
        add_glide(dly, kbuf, &mix_glide[PART_BRK][GL_DLY], n);
        meter(PART_BRK, kbuf, g, n);
    }
#endif

    {
        PROF_T(pf);
        fxbus_process_st(&fx, dry_l, dry_r, rev, dly, out_l, out_r, (int)n);
        PROF_ADD(5, pf);
    }
}

#ifdef X0X_WEB
extern void web_slice_audio(uint32_t n);
#endif

void engine_render(int32_t *out_lr, uint32_t n)
{
    static float out_l[256], out_r[256];
    uint32_t done = 0, i;
    float vol = usb_full ? 1.0f : (float)plat_master() / 4096.0f;   /* (FULL: engine_volume) */
    int p;
    uint32_t (*until_event)(seq_t *,uint32_t);
    void (*advance)(seq_t *,uint32_t,const seq_sink_t *);
    if (n > 256u)
        n = 256u;
    plat_midi_audio_position(0);
    eng_prof_frames += n;
    if ((mot_was_on && !mot_on) || mot_release_req) {   /* motion off, or its lanes replaced: knobs back */
        mot_release_req = 0;
        motion_release(&mot);
    }
    mot_was_on = mot_on;
    guard_apply();
    {
        PROF_T(pt);
        drain();
        /* Only the applied audio-owned flag chooses the mode; one indirect call
         * at each existing callsite, never a desired-project read in this loop. */
        if(seq.lane_sound){until_event=seq_until_event_poly;advance=seq_advance_poly;}
        else if (seq.song_audition || (seq.arrangement.flags & ARR_ENABLED)) {
            until_event = seq_until_event_arrangement; advance = seq_advance_arrangement;
        } else {
            until_event = seq_until_event; advance = seq_advance;
        }
        if (mot_on)
            motion_tick(&mot, n);
#ifdef X0X_CLOCK_EFFECTS_STABILITY
        fxbus_set_bpm(&fx, seq_effects_tempo(&seq));
#else
        fxbus_set_bpm(&fx, seq_tempo(&seq));
#endif
        advance(&seq, 0, &SINK);
        PROF_ADD(7, pt);
    }
    while (done < n) {
        uint32_t k = until_event(&seq, n - done);
        render_sub(out_l + done, out_r + done, k);
#ifdef X0X_WEB
        web_slice_audio(k);
#endif
        {
            PROF_T(pt);
            plat_midi_audio_position(done+k);
            advance(&seq, k, &SINK);
            PROF_ADD(7, pt);
        }
        done += k;
    }
    if (mot_playing && !seq.playing)                     /* stopped: every knob back to its own value */
        motion_release(&mot);
    mot_playing = seq.playing;
    {
        PROF_T(pt);
        master_process_st(&mst, out_l, out_r, (int)n, vol);
        PROF_ADD(6, pt);
    }
    for (i = 0; i < n; i++) {
        float l = out_l[i], r = out_r[i];            /* (out_scale: NORMAL 2^22, Felucca's; LOUD 2^23) */
        l = l > out_lim ? out_lim : l < -out_lim ? -out_lim : l;
        r = r > out_lim ? out_lim : r < -out_lim ? -out_lim : r;
        out_lr[2u * i] = (int32_t)(l * out_scale);
        out_lr[2u * i + 1u] = (int32_t)(r * out_scale);
        if (i & 1u)
            eng_scope[eng_scope_w++ & (SCOPE_N - 1u)] = (int16_t)((out_l[i] + out_r[i]) * 16383.5f);
    }
    for (p = 0; p < NPARTS; p++) {                      /* meters: peak hold, ~300 ms decay at the UI */
        uint32_t q = (uint32_t)(fm_minf(part_peak[p], 1.0f) * 32767.0f);
        if (q > eng_peak[p])
            eng_peak[p] = (uint16_t)q;
        part_peak[p] = 0.0f;
    }
}

/* Main product has no loop catalogue/decoder UI. Keep the shared refresh
 * entry used by boot, project reopen and sample upload: USER1 depends on it.
 * Retain bounded unavailable descriptors for legacy read-only callers. */
#ifdef X0X_MAIN_SAMPLER_SEPARATION
#if !defined(X0X_SYNTH_DRUM_FIRMWARE) || !defined(X0X_MEASURE_NO_BREAK_DSP)
#error Main sampler separation requires the sampler-disabled product
#endif
static const char *const main_loop_unavailable[] = {"BREAK unavailable"};
int engine_brk_nslots(void) { return 1; }
const char *const *engine_brk_slot_names(void) { return main_loop_unavailable; }
int engine_brk_slice(void) { return -1; }
void engine_brk_state(int *slice,int *bank,int *div,int *running)
{ *slice=-1; *bank=-1; *div=0; *running=0; }
int engine_brk_outline(int which,uint8_t *peaks,int n)
{ (void)which; (void)peaks; (void)n; return 0; }
void engine_brk_loops(void) { kick_sample_refresh(); }
float engine_gr_db(void) { return mst.gr_view; }
void engine_master_format(int i, char *buf) { master_format(&mst, i, buf); }
#else
/* -------------------------------------------------------------- loops --- */
/* a user loop's length in bars: 1, 2, 4 or 8, whichever puts its tempo nearest 120 BPM
 * inside 80..180 (breaks are recorded at their own tempo; the player stretches to ours) */
static uint8_t loop_bars(uint32_t ns, uint32_t rate)
{
    float sec = (float)ns / (float)(rate ? rate : 22050u), best = 1e9f;
    uint8_t bars = 1, b;
    for (b = 1; b <= 8; b = (uint8_t)(b * 2)) {
        float bpm = (float)b * 240.0f / sec, d = bpm > 120.0f ? bpm - 120.0f : 120.0f - bpm;
        if (bpm >= 80.0f && bpm <= 180.0f && d < best) {
            best = d;
            bars = b;
        }
    }
    return bars;
}

#ifdef X0X_MEASURE_NO_BREAK_DSP
/* The unavailable renderer never consumes bank bytes. Keep the original
 * names/rates/counts/IDs without linking unreachable audio payloads. */
#include "x0x_break_metadata.h"
#elif defined(X0X_PAGED_BREAK_BANK)
#include "x0x_break_bank_paged.h"
#else
#include "x0x_break_bank.h"              /* tools/gen_break_bank.py: the built-in loops */
#endif

static const brk_loop_t *brk_builtin(int k)
{
    static brk_loop_t L[2];
    static int which;
    brk_loop_t *l = &L[which ^= 1];      /* two: A and B are set one after the other */
    if (k < 0 || k >= X0X_NBREAKS)
        return 0;
    l->adpcm = X0X_BREAKS[k].adpcm;
    l->nsamples = X0X_BREAKS[k].n;
    l->rate = X0X_BREAK_RATE;
    l->bars = X0X_BREAKS[k].bars;
    return l;
}

/* the LOOP choices: the built-in bank, then every loop (zone) of the user slots, in order.
 * The list follows uploads: engine_brk_loops() rescans it. */
#define NLOOPS_MAX (X0X_NBREAKS + PLAT_NSLOTS * PLAT_SLOT_ZONES)
static const char *loop_names[NLOOPS_MAX];
#ifdef X0X_COMPACT_LOOP_CATALOG
typedef char user_loop_labels_fit[(PLAT_NSLOTS*PLAT_SLOT_ZONES<=99)?1:-1];
static char user_names[PLAT_NSLOTS * PLAT_SLOT_ZONES][5];
static uint8_t loop_id[NLOOPS_MAX];
#define LOOP_USER_SLOT(index) (loop_id[index]/PLAT_SLOT_ZONES)
#define LOOP_USER_ZONE(index) (loop_id[index]%PLAT_SLOT_ZONES)
#else
static char user_names[PLAT_NSLOTS * PLAT_SLOT_ZONES][8];
static uint8_t loop_slot[NLOOPS_MAX], loop_zone[NLOOPS_MAX];
#define LOOP_USER_SLOT(index) loop_slot[index]
#define LOOP_USER_ZONE(index) loop_zone[index]
#endif
static int nloops;

#ifdef X0X_COMPACT_LOOP_CATALOG
#define LOOP_CATALOG_COLD POLY_COLD
#else
#define LOOP_CATALOG_COLD
#endif
static LOOP_CATALOG_COLD void scan_loops(void)
{
    int i, k, z, u = 0;
    nloops = 0;
    for (i = 0; i < X0X_NBREAKS; i++)
        loop_names[nloops++] = X0X_BREAKS[i].name;
    for (k = 0; k < PLAT_NSLOTS; k++) {                 /* yours: BR1, BR2 ... in order, whatever slot */
        int nz = plat_slot_zones(k);                    /* holds them (the break page packs the list) */
        for (z = 0; z < nz && z < PLAT_SLOT_ZONES; z++) {
            char *n = user_names[k * PLAT_SLOT_ZONES + z];
            int j = 2;
            u++;
            n[0] = 'B';
            n[1] = 'R';
            if (u >= 10)
                n[j++] = (char)('0' + u / 10);
            n[j++] = (char)('0' + u % 10);
            n[j] = 0;
#ifdef X0X_COMPACT_LOOP_CATALOG
            loop_id[nloops]=(uint8_t)(k*PLAT_SLOT_ZONES+z);
#else
            loop_slot[nloops] = (uint8_t)k;
            loop_zone[nloops] = (uint8_t)z;
#endif
            loop_names[nloops++] = n;
        }
    }
}

int engine_brk_nslots(void)
{
    if (!nloops)
        scan_loops();
    return nloops;
}
const char *const *engine_brk_slot_names(void)
{
    if (!nloops)
        scan_loops();
    return loop_names;
}
#ifdef X0X_LOOP_CATALOG_TEST
int engine_loop_catalog_probe(int index){
    if(index<X0X_NBREAKS || index>=nloops)return -1;
    return LOOP_USER_SLOT(index)*PLAT_SLOT_ZONES+LOOP_USER_ZONE(index);
}
#endif

int engine_brk_slice(void) { return brk.running ? brk.st_slice : -1; }

void engine_brk_state(int *slice, int *bank, int *div, int *running)
{
    *slice = brk.st_slice;
    *bank = brk.st_bank;
    *div = brk.st_div;
    *running = brk.running;
}

/* the loop's outline for the screen: n columns of peak level 0..255 (main loop: decodes the
 * whole loop once, ~20k IMA steps; called when the loop changes, never per frame) */
static const int16_t ISTEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767};
static const int8_t IIDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
int engine_brk_outline(int which, uint8_t *peaks, int n)
{
    const brk_bank_t *bk = &brk.bank[which & 1];
    uint32_t i, ns = bk->n;
    int32_t pred = 0, idx = 0, col = 0, pk = 0;
    uint32_t per;
    if (!bk->adpcm || !ns || n <= 0)
        return 0;
    per = (ns + (uint32_t)n - 1u) / (uint32_t)n;       /* samples per column (32-bit: no __udivdi3) */
    for (i = 0; i < ns; i++) {
#ifdef X0X_PAGED_BREAK_BANK
        uint32_t byte = i >> 1;
        if(bk->page_map)byte=((uint32_t)bk->page_map[byte>>8]<<8)|(byte&255u);
        uint32_t code = (bk->adpcm[byte] >> ((i & 1u) * 4u)) & 15u;
#else
        uint32_t code = (bk->adpcm[i >> 1] >> ((i & 1u) * 4u)) & 15u;
#endif
        int32_t st = ISTEP[idx], vd = st >> 3, c;
        if (code & 4u) vd += st;
        if (code & 2u) vd += st >> 1;
        if (code & 1u) vd += st >> 2;
        pred += (code & 8u) ? -vd : vd;
        pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
        idx += IIDX[code & 7u];
        idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
        c = (int32_t)(i / per);
        if (c != col) {
            peaks[col] = (uint8_t)(pk >> 7);
            col = c;
            pk = 0;
        }
        if ((pred < 0 ? -pred : pred) > pk)
            pk = pred < 0 ? -pred : pred;
    }
    peaks[col] = (uint8_t)(pk >> 7);
    for (col++; col < n; col++)
        peaks[col] = 0;
    return 1;
}
float engine_gr_db(void) { return mst.gr_view; }
void engine_master_format(int i, char *buf) { master_format(&mst, i, buf); }

void engine_brk_loops(void)
{
    const brkpart_t *bp = &seq.pat[seq.ppat[TRK_BRK]].brk;
    brk_loop_t L[2];
    int w;
    scan_loops();                                       /* an upload may have changed the user loops */
    kick_sample_refresh();
    brk_hold = 1;                                       /* the ISR skips the break while we rewrite it */
    for (w = 0; w < 2; w++) {
        int slot = w ? bp->slot_b : bp->slot_a;
        uint32_t ns = 0, rate = 0;
        char name[9];
        const uint8_t *d = (slot >= X0X_NBREAKS && slot < nloops)
                               ? plat_slot(LOOP_USER_SLOT(slot), LOOP_USER_ZONE(slot), &ns, &rate, name) : 0;
        if (d) {
            L[w].adpcm = d;
            L[w].nsamples = ns;
            L[w].rate = rate;
            L[w].bars = loop_bars(ns, rate);
            breaks_set_loop(&brk, w, &L[w]);
        } else {
            int builtin=slot<X0X_NBREAKS?slot:0;
#ifdef X0X_PAGED_BREAK_BANK
            breaks_set_loop_paged(&brk,w,brk_builtin(builtin),X0X_BREAK_PAGE_MAPS[builtin]);
#else
            breaks_set_loop(&brk, w, brk_builtin(builtin));   /* built-in (or an empty user slot: the first) */
#endif
        }
    }
    brk_hold = 0;
}

#endif /* X0X_MAIN_SAMPLER_SEPARATION */

#ifdef X0X_NOTE_CONSTRAINTS
static note_constraint_config pad_constraints;
POLY_COLD int engine_pad_constraints_get(note_constraint_config *out){if(!out)return 0;*out=pad_constraints;return 1;}
POLY_COLD int engine_pad_constraints_set(const note_constraint_config *config){
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 if(!synth_project_valid(&proj.synth))return 0;
#endif
 if(!nc_valid(config)||project_write_protected()||seq.transport_stage||!engine_transport_reserve())return 0;
 int ready=engine_queue_read()==engine_queue_written()&&!seq_pad_pending(&seq)&&seq.pad_channel_out==255;
 if(ready){uint32_t saved=plat_control_enter();pad_constraints=*config;
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
 proj.synth.constraints=*config;
#endif
 plat_control_leave(saved);}
 engine_transport_release();return ready;
}
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
POLY_COLD void engine_pad_constraints_reset(void){
 note_constraint_config defaults;nc_defaults(&defaults);uint32_t saved=plat_control_enter();pad_constraints=defaults;plat_control_leave(saved);
}
POLY_COLD int engine_pad_constraints_restore(void){
 if(!seq.transport_hold||seq.playing||!synth_project_valid(&proj.synth))return 0;
 uint32_t saved=plat_control_enter();pad_constraints=proj.synth.constraints;plat_control_leave(saved);return 1;
}
#endif
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
#include "constraint_fields.h"
POLY_COLD int engine_pad_constraint_field(unsigned field,uint32_t *value){return nc_field_get(&pad_constraints,field,value);}
POLY_COLD int engine_pad_constraint_field_set(unsigned field,uint32_t value){
 note_constraint_config next=pad_constraints;if(!nc_field_put(&next,field,value))return 0;
 return engine_pad_constraints_set(&next);
}
POLY_COLD int engine_pad_constraint_snapshot(uint32_t words[14]){
 if(!words||!nc_valid(&pad_constraints))return 0;uint32_t saved=plat_control_enter();
 if((seq.pad_channel_out>=16&&seq.pad_channel_out!=255)||(seq.pad_status&63u)>PAD_CONSTRAINT||seq.playing>1){plat_control_leave(saved);return 0;}
 for(unsigned n=0;n<3;n++)if((seq.pad_notes_out[n]>=128&&seq.pad_notes_out[n]!=255)||(seq.pad_channel_out==255&&seq.pad_notes_out[n]!=255)){plat_control_leave(saved);return 0;}
 for(unsigned f=0;f<7;f++)nc_field_get(&pad_constraints,f,&words[f]);
 unsigned count=0;for(unsigned n=0;n<3;n++){words[7+n]=seq.pad_notes_out[n];if(seq.pad_channel_out<16&&seq.pad_notes_out[n]<128)count++;}
 words[10]=seq.pad_channel_out;words[11]=seq.pad_status;words[12]=seq.playing;words[13]=count;
 plat_control_leave(saved);return 1;
}
#endif
POLY_COLD int engine_pad_constraints_generate(const note_constraint_config *proposal){
 note_constraint_config merged;if(nc_merge(&pad_constraints,proposal,&merged)!=NC_OK)return 0;
 return engine_pad_constraints_set(&merged);
}
#endif
POLY_COLD void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base)
{
#ifdef X0X_SCOPED_LOCKS_PROJECT
    generation_last_auto[0]=generation_last_auto[1]=0;
    generation_last_auto[2]=generation_last_auto[3]=255;
#endif
#ifdef X0X_OCTAVE_FOLD_PROTOTYPE
    fold_result[0]=fold_result[1]=0;
#endif
#ifdef X0X_ARP_PROTOTYPE
    synth_edit_mask=0;for(unsigned part=0;part<2;part++){voice_owner[part]=VOICE_NONE;voice_channel[part]=255;}
#endif
    clock_runtime_t previous_clock=seq.clock;
    int p;uint8_t owned_note[NBASS],owned_channel[NBASS],pad_note[3],pad_channel;
    if(seq.pat)engine_notes_clear();
    for(p=0;p<NBASS;p++) {owned_note[p]=seq.pat?seq.bass_notes_out[p]:255;owned_channel[p]=seq.pat?seq.bass_channels_out[p]:255;}
    pad_channel=seq.pat?seq.pad_channel_out:255;
    for(p=0;p<3;p++)pad_note[p]=seq.pat?seq.pad_notes_out[p]:255;
    cq_w = cq_r = 0;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    if(performance_epoch!=UINT32_MAX)performance_epoch++;
    performance_retire_results();performance_history_clear();performance_reset_from_project();performance_applied_epoch=performance_epoch;
#endif
    for (p = 0; p < 25; p++) sound_strip_config_default(&strip_cfg[p]);
    for (p = 0; p < 3; p++) { sound_strip_init(&mono_strip[p]); sound_strip_meter_clear(&mono_strip_meter[p]); }
    for (p = 0; p < NPARTS * NDRUM; p++)
        prob[p / NDRUM][p % NDRUM] = 100;             /* every step plays, until a lane says */
    drum909_init(&d909);
    drum808_init(&d808);for(int f=0;f<HK_COUNT;f++)kick_next[f]=proj.kick.cfg[f];
    
    kick_sample_refresh();
    bass303_init(&b303[0]);
    bass303_init(&b303[1]);
#ifdef X0X_MODULATION_PROTOTYPE
    for(unsigned p=0;p<2;p++){mod_defaults(&modulation_config[p][0]);modulation_config[p][1]=modulation_config[p][0];mod_reset(&modulation_state[p],&modulation_config[p][0]);modulation_bank[p]=0;modulation_generation[p]=modulation_seen[p]=1;modulation_note[p]=255;modulation_events[p]=0;}
#endif
#ifndef X0X_MAIN_SAMPLER_STATE_FREE
    breaks_init(&brk);
#endif
    fxbus_init(&fx, dly_buf, DLY_LEN);
    master_init(&mst);
    seq_init(&seq, patterns);
#ifdef X0X_NOTE_CONSTRAINTS
#ifdef X0X_NOTE_CONSTRAINTS_PROJECT
    pad_constraints=proj.synth.constraints;
#else
    nc_defaults(&pad_constraints);
#endif
    seq.pad_constraints=&pad_constraints;
#endif
    for(unsigned i=0;i<sizeof variation_capture;i++)((uint8_t *)&variation_capture)[i]=0;
    variation_capture.destination=6;
    seq.freeze=&variation_capture;
    seq.rate_units=rate_units;for(unsigned i=0;i<25;i++)rate_units[i]=0;
    seq.clock.tick_lo=previous_clock.tick_lo;seq.clock.tick_hi=previous_clock.tick_hi;
    seq.clock.generation=previous_clock.generation==UINT32_MAX?UINT32_MAX:previous_clock.generation+1u;
    seq.clock.flags=CLOCK_INVALIDATED;plat_midi_retire_clock(7);
    seq.midi_ready=(uint8_t)plat_midi_connected();
    for(p=0;p<NBASS;p++){seq.bass_notes_out[p]=owned_note[p];seq.bass_channels_out[p]=owned_channel[p];}
    seq.pad_channel_out=pad_channel;for(p=0;p<3;p++)seq.pad_notes_out[p]=pad_note[p];
    if(pad_channel<16)seq.pad_status=64;
    bass_held[0]=bass_held[1]=255;
    seq.song = song;
    motion_init(&mot, lanes);
    mot.base = mot_base;
    mot.apply = mot_apply;
    mot_base_snd = base;
    for (p = 0; p < NPARTS; p++) {
        mix_level[p] = 1.0f;mix_pl[p]=mix_pr[p]=1.0f;
        mix_rev[p] = mix_dly[p] = 0.0f;
    }
}

/* Check all refusal conditions before a caller changes its undo journal. The
 * existing transport hold excludes Run; only this main thread produces CQ
 * writes, while the audio consumer can only make more room. */
POLY_COLD int engine_strip_restore_prepare(unsigned strip,const sound_strip_config_t *config)
{
    uint32_t saved;int ready;
    if(strip>=VARIANT_STRIPS||!config||!sound_strip_config_valid(config))return 0;
    saved=plat_control_enter();
    ready=!seq.playing&&!seq.req_stop&&seq.transport_hold&&CQ-(cq_w-cq_r)>=VP_COUNT;
    plat_control_leave(saved);return ready;
}
/* Main-only after successful prepare, with the same reservation and config.
 * A later Stop is ordered after acceptance and remains pending. It must not
 * turn an already journaled operation into a refusal. No I/O or journal scan
 * runs with interrupts masked. */
POLY_COLD void engine_strip_restore_commit(unsigned strip,const sound_strip_config_t *config)
{
    uint32_t saved=plat_control_enter(),w=cq_w;unsigned i;
    for(i=0;i<VP_COUNT;i++){
        unsigned value=(unsigned)variant_field_get(config,(int)i);
        cq[(w+i)%CQ]=((uint32_t)C_STRIP<<28)|(strip<<20)|(((i<<4)|(value>>12))<<12)|(value&4095u);
    }
    proj.variant.strip[strip]=*config;
    __asm__ volatile("" ::: "memory");cq_w=w+VP_COUNT;
    plat_control_leave(saved);
}
POLY_COLD int engine_strip_restore(unsigned strip,const sound_strip_config_t *config)
{
    if(!engine_strip_restore_prepare(strip,config))return 0;
    engine_strip_restore_commit(strip,config);return 1;
}

#ifdef X0X_NOTE_DOMAIN_PROFILES
#include "note_domain_engine.inc"
#endif

#ifdef X0X_TIMING_PROFILES
#include "timing_profile_engine.inc"
#endif

#ifdef X0X_TEMPO_PROFILES
#include "tempo_profile_engine.inc"
#endif

#ifdef X0X_COMPOSITION_CAPTURE
#include "composition_capture_engine.inc"
#endif

#ifdef X0X_COMPOSITION_APPLY
#include "composition_apply_engine.inc"
#endif
