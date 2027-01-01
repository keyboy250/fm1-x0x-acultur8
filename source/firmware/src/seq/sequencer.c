#ifdef X0X_RX_TIMESTAMP_INTEGRATION
#include "clock_stamp_bridge.h"
#ifdef X0X_FIRST_REJECT_DETAIL
#include "first_reject_detail.h"
#endif
#endif
/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X sequencer; see sequencer.h for the model. */
#include "sequencer.h"
#include "long_pattern.h"
#include "step_timing.h"
#ifdef X0X_USB_RX_TRACE_V1
#include "../usb_rx_trace.h"
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
#include "live_euclidean_runtime.h"
#endif
#ifdef X0X_EUCLIDEAN_LIVE
extern void euclidean_live_transport(int,int);
extern void euclidean_live_pulse(uint32_t,uint32_t,int);
#endif
#include "tb3po.h"
#ifdef X0X_STAGGERED_MUTATION
#include "staggered_mutation.h"
#endif
#include "rate_families.h"
#include "../app/plat.h"

#ifndef X0X_DEVICE_TIMING
volatile timing_rate_state_t timing_rate_state={X0X_TIMING_RATE_HZ,0,0,0,1,24000000.0f/X0X_TIMING_RATE_HZ};
#else
volatile timing_rate_state_t timing_rate_state __attribute__((section(".noinit")));
#endif

#ifdef X0X_WEB
extern void web_seq_transport(int playing, int from_top);
extern void web_seq_tick(uint32_t period_q8);
#ifdef X0X_BROWSER_COMPOSITION_TRANSACTIONS
extern void web_composition_pulse(void);
#endif
#define WEB_CLOCK 1
#else
#define WEB_CLOCK 0
#endif

#define NEVER UINT32_MAX
#ifdef X0X_INPUT_EVENT_DELIVERY
#define INPUT_PATTERN_RETIRE(s) do{if((s)->input_pattern_epoch!=UINT32_MAX)(s)->input_pattern_epoch++;}while(0)
#else
#define INPUT_PATTERN_RETIRE(s) ((void)0)
#endif
#ifdef X0X_CLOCK_ADMISSION_WINDOW
#define ADMISSION_RESET(s) ((s)->admission_frames=0,(s)->admission_ticks=0)
#else
#define ADMISSION_RESET(s) ((void)0)
#endif
#ifdef CLOCK_RUN_REQUEST_TEST_HOOK
extern void clock_run_request_boundary(seq_t *s);
#define RUN_REQUEST_BOUNDARY(s) clock_run_request_boundary(s)
#else
#define RUN_REQUEST_BOUNDARY(s) ((void)0)
#endif

/* Shared step/clock helpers are outlined to prevent playback paths from
 * cloning their bodies. This trades local
 * instruction duplication for explicit calls; target/physical cost is measured
 * separately and no legacy limit is weakened. */
static const uint8_t TICKS_PER_STEP[NRATES] = {6, 4, 3, 8, 24, 12, 16, 2};     /* 24 ppqn: 1/16, 1/16T, 1/32, 1/8T */
static const uint8_t GM_DRUM[NKIT][NDRUM] = {
    {36, 38, 41, 45, 50, 37, 39, 42, 46, 49, 51},   /* 909: BD SD LT MT HT RS CP CH OH CR RD */
    {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42},   /* 808: BD SD LT MT HT RS CP CB CY OH CH */
};

void seq_init(seq_t *s, pattern_t *patterns)
{
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    seq_stamp_reset(s);
#endif
    uint32_t i;
    uint8_t *p = (uint8_t *)s;
    for (i = 0; i < sizeof *s; i++)
        p[i] = 0;
    s->pat = patterns;
#ifdef X0X_STAGGERED_MUTATION
    for(unsigned b=0;b<NBASS;b++)s->stagger_owner[b]=255;
#endif
    s->variation.lane=255;s->variation.every=1;s->variation.amount=2;s->variation.anchor=3;
    s->clock.age=UINT32_MAX;
    for (i = 0; i < NTRACKS; i++)
        s->pcue[i] = 0xFF;
    s->bpm = 125.0f;
    s->ext_bpm = 125.0f;
    s->accent_q7 = 88;                /* a 909 non-accented hit sits ~3 dB under an accent */
    s->send_clock = 1;
    {
        static const uint8_t CH[NTRACKS] = {9, 10, 1, 2, 3};   /* 909 10, 808 11, 303s 2 / 3, break 4 */
        for (i = 0; i < NTRACKS; i++)
            s->ch[i] = CH[i];
    }
    for (i = 0; i < NTRACKS; i++) {
        s->t[i].to_next = NEVER;
        s->t[i].pp_dir = 1;
        s->t[i].rng = 0x1234567u * (i + 1);
    }
    s->clk_to_next = UINT32_MAX;
    s->arrangement.queued = 255;
    s->midi_ready=1;
    s->pad_channel_out=255;for(i=0;i<3;i++)s->pad_notes_out[i]=255;
    for(i=0;i<NBASS;i++)s->bass_notes_out[i]=s->bass_channels_out[i]=255;
}

static int arrangement_active(const seq_t *s)
{
    return s->song_audition || (!s->pattern_preview && (s->arrangement.flags & ARR_ENABLED));
}
float seq_tempo(const seq_t *s) { return s->ext ? s->ext_bpm : s->bpm; }
#ifdef X0X_CLOCK_EFFECTS_STABILITY
/* Adapted from Charles Vestal's X0X v1.2.2 beat-window effects tempo (#51).
 * Musical scheduling/readback retains ext_bpm. Only effects receive this value. */
float seq_effects_tempo(const seq_t *s){return s->ext && s->effects_bpm>0.0f?s->effects_bpm:seq_tempo(s);}
void seq_effects_tempo_reset(seq_t *s){ADMISSION_RESET(s);s->effects_bpm=0.0f;s->effects_frames=0;s->effects_ticks=s->effects_index=s->effects_count=s->effects_reference=0;}
/* Effects average roughly1.25 seconds of beat intervals, independent of sample
 * rate. The fixed eight-slot bound covers20..300 BPM. A beat consistent with
 * the tick estimate or its preceding beat can accept a change over2 percent
 * without waiting for the old window.
 * Small changes use the full window; musical scheduling never waits for it. */
static __attribute__((noinline)) void effects_clock_tick(seq_t *s){
 /* Idle time before acquisition is not a clock interval. A fresh edge after
  * reset, an unmeasurable zero-age edge or a long gap establishes a reference. */
 if(!s->effects_reference || !s->ext_since || s->ext_since>=timing_rate_get()){
  seq_effects_tempo_reset(s);s->effects_reference=1;return;
 }
 s->effects_frames+=s->ext_since;
 if(++s->effects_ticks>=24){
  uint32_t frames=s->effects_frames,prior=s->effects_count?s->effects_window[(s->effects_index+7u)&7u]:0;
  float hz=(float)timing_rate_get()*60.0f,bpm=frames?hz/(float)frames:0.0f;
  s->effects_frames=0;s->effects_ticks=0;
  if(!(bpm>=20.0f))return;
  if(s->effects_bpm>0.0f){
   float change=bpm-s->effects_bpm,spread=bpm-s->ext_bpm;
   float adjacent=prior?bpm-hz/(float)prior:bpm;
   int consistent=(spread<bpm*0.004f && -spread<bpm*0.004f)||(prior && adjacent<bpm*0.004f && -adjacent<bpm*0.004f);
   if((change>s->effects_bpm*0.02f || -change>s->effects_bpm*0.02f) && consistent){
    s->effects_window[0]=frames;s->effects_index=s->effects_count=1;
    s->effects_bpm=bpm;return;
   }
  }
  s->effects_window[s->effects_index]=frames;s->effects_index=(uint8_t)((s->effects_index+1u)&7u);if(s->effects_count<8)s->effects_count++;
  if(s->effects_bpm<=0.0f){s->effects_bpm=bpm;return;}
  /* Bootstrap for at least two beats and roughly a second. At fast tempos two
   * beats alone can retain enough boundary error to cross the later deadband. */
  unsigned bootstrap=1u+(unsigned)(s->effects_bpm/64.0f);if(bootstrap<2)bootstrap=2;if(bootstrap>8)bootstrap=8;
  if(s->effects_count<=bootstrap){
   uint32_t sum=0;for(unsigned i=0;i<s->effects_count;i++)sum+=s->effects_window[i];
   s->effects_bpm=hz*(float)s->effects_count/(float)sum;return;
  }
  unsigned count=1u+(unsigned)(s->effects_bpm/48.0f);if(count>8)count=8;
  if(s->effects_count>=count){
   uint32_t sum=0;for(unsigned i=0;i<count;i++)sum+=s->effects_window[(s->effects_index+7u-i)&7u];
   bpm=hz*(float)count/(float)sum;float difference=bpm-s->effects_bpm;
   /* Large jumps need the confirmed fast path above. In particular, a slow
    * clock's one-beat window must not accept a fast jump then average old slow
    * beats back into the newly enlarged window on its next measurement. */
   if((difference>s->effects_bpm*0.004f || -difference>s->effects_bpm*0.004f)
      && difference<=s->effects_bpm*0.02f && -difference<=s->effects_bpm*0.02f)s->effects_bpm=bpm;
  }
 }
}
#define EFFECTS_CLOCK_TICK(s) effects_clock_tick(s)
#define EFFECTS_CLOCK_RESET(s) seq_effects_tempo_reset(s)
#else
#define EFFECTS_CLOCK_TICK(s) ((void)0)
#define EFFECTS_CLOCK_RESET(s) ((void)0)
#endif

/* LAN2 countdowns retain exact rational units in the existing uint32 timers.
 * Internal: numerator timing_rate_get()*150*pulses4, denominator BPM-tenths*24.
 * External: quarter-Q8 sample units, preserving fractional MIDI-pulse steps.
 * Legacy LAN1 timers and IDs keep their existing Q8 path unchanged. */
static __attribute__((noinline)) int expanded(const seq_t *s){return s->lane_sound && poly_expanded(s->lane_sound);}
static uint8_t *rate_clock(seq_t *s,int lane){return lane<22 && lane%11?&s->lane[(lane/11)*10+lane%11-1].ext_ticks:&s->t[poly_part(lane)].ext_ticks;}
/* The denominator belongs to each interval. Tempo/source changes never
 * reinterpret or rescale the remaining countdown. Only a local step may adopt
 * current timing, so legal slow-to-fast changes cannot overflow uint32. */
/* A lane's uint16 unit cell has 12 BPM bits and four spare high bits.
 * LAN3 uses three bits for countdown carry and one for the idle sentinel, retaining every original
 * uint32 timer and the exact pool/general-RAM allocation. Internal numerator
 * and denominator share a factor of six: fs*25*pulses4 / (BPM-tenths*4).
 * The longest supported 32-bar interval needs <3 carry bits at 43900..44300Hz. */
static inline uint32_t rate_unit(const seq_t *s,int lane){unsigned bpm=s->rate_units[lane]&4095u;return bpm?bpm*4u:1024u;}
static uint64_t rate_remaining(const seq_t *s,int lane,uint32_t low){return s->rate_units[lane]&32768u?UINT64_MAX:((uint64_t)((s->rate_units[lane]>>12)&7u)<<32)|low;}
#ifdef X0X_CLOCK_CUE_PHASE
#define CUE_IDLE(s,lane) ((s)->cue_valid&=~(1u<<(lane)))
#define CUE_CLEAR(s) ((s)->cue_valid=0)
#define CUE_CLOCK(s) cue_clock(s)
#define CUE_SET(s,lane,rate,p,np) cue_set(s,lane,rate,p,np)
#define CUE_WAIT(s,lane) cue_wait(s,lane)
static int cue_wait(const seq_t *s,int lane){return s->ext&&(s->cue_valid&(1u<<lane))&&s->cue_phase[lane]>=800;}
static void cue_clock(seq_t *s);
static void cue_set(seq_t *s,int lane,int rate,int p,int np);
#else
#define CUE_IDLE(s,lane) ((void)0)
#define CUE_CLEAR(s) ((void)0)
#define CUE_CLOCK(s) ((void)0)
#define CUE_SET(s,lane,rate,p,np) ((void)0)
#define CUE_WAIT(s,lane) 0
#endif

static uint32_t rate_idle(seq_t *s,int lane){CUE_IDLE(s,lane);if(expanded(s))s->rate_units[lane]=(uint16_t)((s->rate_units[lane]&4095u)|32768u);return NEVER;}
static uint32_t rate_store(seq_t *s,int lane,uint64_t value){s->rate_units[lane]=(uint16_t)((s->rate_units[lane]&4095u)|((value>>32)<<12));return (uint32_t)value;}
static uint32_t adopt_rate_unit(seq_t *s,int lane,uint32_t carry){unsigned bpm=(unsigned)(s->bpm*10.0f+0.5f);uint32_t old=rate_unit(s,lane),next=s->ext?0u:bpm<200?200u:bpm>3000?3000u:bpm;
 s->rate_units[lane]=(uint16_t)next;
 return old==rate_unit(s,lane)?carry:(uint32_t)((float)carry*(float)rate_unit(s,lane)/(float)old);
}
#ifdef X0X_CLOCK_ADMISSION_WINDOW
/* Bound timer arithmetic without changing the measured/public tick period. */
static __attribute__((noinline)) uint32_t timer_period(const seq_t *s){
 uint32_t p=s->ext_period;if(!p)return 0;
 uint32_t low=timing_rate_get()*60u*256u/(300u*24u),high=timing_rate_get()*60u*256u/(20u*24u);
 return p<low?low:p>high?high:p;
}
#else
#define timer_period(s) ((s)->ext_period)
#endif
static __attribute__((noinline)) uint64_t rate_interval(const seq_t *s,int rate){if(!expanded(s))return seq_step_q8(s,rate);return s->ext?(uint64_t)(timer_period(s)?timer_period(s):seq_step_q8(s,RATE_16)/6u)*rf_divisions[rate].pulses4:(uint64_t)timing_rate_get()*25u*rf_divisions[rate].pulses4;}
void seq_lane_mark_pending(seq_t *s,int lane,int rate){s->lane_pending|=1u<<lane;if(rate && expanded(s))*rate_clock(s,lane)=(uint8_t)((*rate_clock(s,lane)&31u)|32u);}
static void rate_bar(seq_t *s){int lane;if(expanded(s))for(lane=0;lane<25;lane++)if(*rate_clock(s,lane)&32u)*rate_clock(s,lane)|=64u;}
static __attribute__((noinline)) int rate_boundary(seq_t *s,int lane){int rate=seq_lane_rate(s,lane);
 if(expanded(s) && (*rate_clock(s,lane)&32u) && poly_rate_config(s->pat,s->lane_sound,lane,1) && !(*rate_clock(s,lane)&64u) && rate!=(int)(*rate_clock(s,lane)&31u))return *rate_clock(s,lane)&31u;
 s->lane_pending&=~(1u<<lane);if(expanded(s))*rate_clock(s,lane)&=31u;return rate;
}

static uint64_t step_wide_q8(const seq_t *s,int rate)
{
 float bpm=seq_tempo(s);if(bpm<20.0f)bpm=20.0f;if(bpm>300.0f)bpm=300.0f;
 float q=(float)timing_rate_get()*60.0f/bpm;
 if(expanded(s) && rate>=21){unsigned b=(unsigned)(bpm*10.0f+0.5f);return (uint64_t)timing_rate_get()*600u*256u*rf_divisions[rate<RF_COUNT?rate:0].pulses4/(b*96u);}
 return (uint32_t)(q*256.0f*(expanded(s)?(float)rf_divisions[rate<21?rate:0].pulses4/96.0f:(float)TICKS_PER_STEP[rate&7]/24.0f));
}
uint32_t seq_step_q8(const seq_t *s,int rate){uint64_t q=step_wide_q8(s,rate);return q>=UINT32_MAX?UINT32_MAX-1:(uint32_t)q;}

static const dpart_t *dpart(const seq_t *s, int k) { return &s->pat[s->ppat[k]].drum[k]; }
static int is_drum(int t) { return t < NKIT; }
static int is_bass(int t) { return t >= TRK_BASS0 && t < TRK_BASS0 + NBASS; }
int seq_freeze_matches(const seq_t *s,int lane)
{
    int part=lane<22?lane/11:lane-20;
    return s->freeze && lane<24 && !long_bank.length[s->ppat[part]][part] && s->variation.lane==lane && s->variation.pattern==s->ppat[part];
}
int seq_freeze_held(const seq_t *s,int lane)
{return seq_freeze_matches(s,lane) && s->freeze->state==FREEZE_HELD;}
static bpart_t *bpart(const seq_t *s, int b) {
    return seq_freeze_held(s,22+b)?&s->freeze->bass:&s->pat[s->ppat[TRK_BASS0 + b]].bass[b];
}
/* FWD only: count proves every slot was observed, including rejected/rest gates.
 * Publish only at the next local boundary, after the requested pass is complete. */
static void freeze_begin(seq_t *s,int lane,int step)
{
    if((unsigned)step>=NSTEPS || !seq_freeze_matches(s,lane) || s->freeze->state==FREEZE_HELD)return;
    pattern_freeze_t *f=s->freeze;
    if(lane>=22 && bpart(s,lane-22)->dir!=DIR_FWD){f->count=0;return;}
    int len=s->lane_enabled?seq_lane_length(s,lane):lane<22?dpart(s,lane/11)->len:bpart(s,lane-22)->len;
    if(!step){
        if(f->state==FREEZE_REQUEST && f->count==len){f->state=FREEZE_HELD;return;}
        f->count=0;f->bass.len=(uint8_t)len;
        f->bass.rate=(uint8_t)(s->lane_sound?seq_lane_rate(s,lane):lane<22?dpart(s,lane/11)->rate:bpart(s,lane-22)->rate);
        f->bass.dir=DIR_FWD;f->bass.transpose=24;
    }
    if(f->count==step)f->count++;else f->count=0;
    f->bass.step[step].flags=G_REST;f->bass.step[step].note=0;
}
static void freeze_record(seq_t *s,int lane,int step,int note,int flags)
{
    if((unsigned)step>=NSTEPS || !seq_freeze_matches(s,lane) || s->freeze->state==FREEZE_HELD || !s->freeze->count)return;
    s->freeze->bass.step[step].note=(uint8_t)note;
    s->freeze->bass.step[step].flags=(uint8_t)flags;
}

int seq_part_len(const seq_t *s, int t)
{
    int n = s->lane_sound ? seq_lane_length(s,t<NKIT?t*11:t+20) : is_drum(t) ? dpart(s, t)->len : t == TRK_BRK ? 16 : bpart(s, t - TRK_BASS0)->len;
    if(t<TRK_BRK)n=(int)long_length(s->ppat[t],t,(unsigned)n);
    return n < 1 ? 1 : n > LONG_STEPS ? LONG_STEPS : n;
}

static __attribute__((noinline)) int part_rate(const seq_t *s, int t)
{
    return s->lane_sound ? seq_lane_rate(s,t<NKIT?t*11:t+20) : (is_drum(t) ? dpart(s, t)->rate : t == TRK_BRK ? RATE_16 : bpart(s, t - TRK_BASS0)->rate) & 3;
}

/* swing offset of a step, Q8: odd 16ths / 32nds come late; triplets are never swung */
static __attribute__((noinline)) uint64_t swing_q8(const seq_t *s, int rate, uint64_t step_q8)
{
    uint32_t sw = s->pat[s->ppat[TRK_DRUM]].swing;   /* the 909 is the bar: its pattern's groove */
    if ((expanded(s) && rf_divisions[rate].kind!=1) || rate == RATE_16T || rate == RATE_8T || rate == RATE_4T || rate == RATE_32T || !sw)
        return 0;
    if (sw > 100u)
        sw = 100u;
    return step_q8 / 200u * sw;                     /* 100 -> half a step late = 75 % (32-bit: no __udivdi3) */
}

/* Adjacent offsets change the interval, not the underlying grid. The first
 * step after Start or a pattern cue fires on the cue boundary. External clock
 * keeps the existing admitted-pulse scheduler unchanged. */
static uint64_t step_window(const seq_t *s,int lane,int p,int next,int first,uint64_t length,uint64_t swing)
{
    uint64_t interval = (next&1) ? length+swing : (p&1) ? length-swing : length;
    if(s->ext || lane>=24 || (lane<22 && !s->lane_enabled) ||
       (lane>=22 && bpart(s,lane-22)->dir==DIR_RANDOM))return interval;
    unsigned pattern=s->ppat[poly_part(lane)];
    int delta=step_timing_get(pattern,lane,next)-(first?0:step_timing_get(pattern,lane,p));
    if(!delta)return interval;
    uint64_t shift=length/100u*(unsigned)(delta<0?-delta:delta);
    return delta<0?interval-shift:interval+shift;
}

#ifdef X0X_CLOCK_CUE_PHASE
static uint32_t *cue_timer(seq_t *s,int lane){return lane<22&&lane%11?&s->lane[(lane/11)*10+lane%11-1].to_next:&s->t[poly_part(lane)].to_next;}
/* The external denominator stays Q10. Only the admitted-pulse coordinate moves;
 * internal in-flight BPM denominators and selected-rate latches remain intact. */
static uint64_t cue_remaining(const seq_t *s,int lane){
 if(s->cue_phase[lane]<=0)return 0;
 uint64_t deadline=(uint64_t)(uint32_t)s->cue_phase[lane]*timer_period(s)/200u;
 uint64_t elapsed=(uint64_t)s->ext_since*1024u;
 return deadline>elapsed?deadline-elapsed:0;
}
static __attribute__((noinline)) void cue_clock(seq_t *s){
 if(!expanded(s)||!s->ext){CUE_CLEAR(s);return;}
 for(int lane=0;lane<25;lane++)if(s->cue_valid&(1u<<lane)){
  if(s->rate_units[lane]&4095u){CUE_IDLE(s,lane);continue;}
  s->cue_phase[lane]-=800;
  *cue_timer(s,lane)=rate_store(s,lane,cue_remaining(s,lane));
 }
}
static __attribute__((noinline)) void cue_set(seq_t *s,int lane,int rate,int p,int np){
 if(!expanded(s)||!s->ext){CUE_IDLE(s,lane);return;}
 if(!(s->cue_valid&(1u<<lane))){
  uint64_t phase=timer_period(s)?(uint64_t)s->ext_since*204800u/timer_period(s):0;
  s->cue_phase[lane]=(int32_t)(phase<800?phase:799);s->cue_valid|=1u<<lane;
 }
 unsigned pulses=rf_divisions[rate].pulses4,base=pulses*200u;
 unsigned swing=s->pat[s->ppat[TRK_DRUM]].swing;if(swing>100)swing=100;
 unsigned offset=rf_divisions[rate].kind==1?pulses*swing:0;
 unsigned interval=(np&1)?base+offset:base-offset;
 if(!(np&1)&&!(p&1))interval=base;
 s->cue_phase[lane]+=(int32_t)interval;
 *cue_timer(s,lane)=rate_store(s,lane,cue_remaining(s,lane));
}
#endif

static uint32_t rng_next(uint32_t *r)
{
    uint32_t x = *r ? *r : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

/* the step after p in this part's direction (also used to look ahead for TIEs) */
static __attribute__((noinline)) int next_pos(seq_t *s, int t, int p, int commit)
{
    seq_track_t *tr = &s->t[t];
    int len = seq_part_len(s, t), dir = is_bass(t) ? bpart(s, t - TRK_BASS0)->dir : DIR_FWD, n;
    if(s->lane_sound && p>=len)p%=len;
    switch (dir & 3) {
    case DIR_REV:
        return (p - 1 + len) % len;
    case DIR_PINGPONG:
        if (len == 1)
            return 0;
        n = p + tr->pp_dir;
        if (n >= len || n < 0) {
            n = p - tr->pp_dir;
            if (commit)
                tr->pp_dir = (int8_t)-tr->pp_dir;
        }
        return n;
    case DIR_RANDOM:
        if (!commit)
            return (p + 1) % len;                    /* a TIE look-ahead cannot know: assume forward */
        return (int)(rng_next(&tr->rng) % (uint32_t)len);
    default:
        return (p + 1) % len;
    }
}

static void midi(const seq_sink_t *o, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (o->midi)
        o->midi(o->ctx, st, d1, d2);
}

enum { PAD_PENDING=64, PAD_ARMED=128 };
int seq_pad_channel_available(const seq_t *s,int channel)
{
    int i;if(channel==255)return 1;
    for(i=0;i<NTRACKS;i++)if(s->ch[i]==channel)return 0;
    return channel>=0 && channel<16;
}
int seq_pad_desired(const seq_t *s,uint8_t notes[3])
{
    const arrangement_settings_t *a=s->arrangement.intent;harmony_triad_t chord;int i;
    harmony_spec_t spec={s->arrangement.key,s->arrangement.mode,s->arrangement.degree,s->arrangement.parent};
    for(i=0;i<3;i++)notes[i]=255;
    if(!s->playing || s->pattern_preview || !(s->arrangement.flags&ARR_ENABLED) || !a || a->pad_channel==255 || !spec.degree)return PAD_NO_CHORD;
#ifdef X0X_NOTE_CONSTRAINTS
    if(s->pad_constraints&&s->pad_constraints->enabled){
        note_constraint_result result;
        if(!harmony_resolve(&spec,a->pad_root,0,127,&chord))return PAD_RANGE;
        int rc=nc_project(s->pad_constraints,chord.midi,0,s->pad_notes_out,&result);
        if(rc!=NC_OK)return PAD_CONSTRAINT;if(!result.count)return PAD_RANGE;
        for(i=0;i<3;i++)notes[i]=result.note[i];
    }else
#endif
    {
        if(!harmony_resolve(&spec,a->pad_root,a->pad_low,a->pad_high,&chord))return PAD_RANGE;
        for(i=0;i<3;i++)notes[i]=chord.midi[i];
    }
    if(!seq_pad_channel_available(s,a->pad_channel))return PAD_COLLISION;
    if(!s->send_notes)return PAD_OUTPUT_DISABLED;
    if(!s->midi_ready)return PAD_DISCONNECTED;
    return PAD_NONE;
}
int seq_pad_pending(const seq_t *s) {return (s->pad_status&PAD_PENDING)!=0;}
static __attribute__((noinline)) int pad_publish(seq_t *s,const seq_sink_t *o,const uint8_t *notes,int channel)
{
    uint32_t packets[6],n=0;int i;
    if(s->pad_channel_out<16)for(i=0;i<3;i++)
#ifdef X0X_NOTE_CONSTRAINTS
      if(s->pad_notes_out[i]<128)
#endif
        packets[n++]=8u|((uint32_t)(0x80|s->pad_channel_out)<<8)|((uint32_t)s->pad_notes_out[i]<<16);
    if(notes)for(i=0;i<3;i++)
#ifdef X0X_NOTE_CONSTRAINTS
      if(notes[i]<128)
#endif
        packets[n++]=9u|((uint32_t)(0x90|channel)<<8)|((uint32_t)notes[i]<<16)|(90u<<24);
    if(n && (!o->midi_batch_try || !o->midi_batch_try(o->ctx,packets,n))) {s->pad_status|=PAD_PENDING;return 0;}
    s->pad_channel_out=notes?(uint8_t)channel:255;
    for(i=0;i<3;i++)s->pad_notes_out[i]=notes?notes[i]:255;
    s->pad_status&=(uint8_t)~PAD_PENDING;return 1;
}
static void pad_release(seq_t *s,const seq_sink_t *o)
{ s->pad_status&=(uint8_t)~PAD_ARMED;(void)pad_publish(s,o,0,255); }
static __attribute__((noinline)) void pad_sync(seq_t *s,const seq_sink_t *o)
{
    uint8_t notes[3];int i,reason=seq_pad_desired(s,notes),same;
    s->pad_status=(uint8_t)((s->pad_status&(PAD_PENDING|PAD_ARMED))|reason);
    if(reason || !(s->pad_status&PAD_ARMED)) {pad_release(s,o);return;}
    same=s->pad_channel_out==s->arrangement.intent->pad_channel;
    for(i=0;i<3;i++)same=same && s->pad_notes_out[i]==notes[i];
    if(same){s->pad_status&=(uint8_t)~PAD_PENDING;return;}
    (void)pad_publish(s,o,notes,s->arrangement.intent->pad_channel);
}

enum { FOLLOW_BLOCKED_A=1, FOLLOW_ACCENT_A=4, FOLLOW_RETUNE_A=16, FOLLOW_MIDI_REFRESH_A=64 };
static __attribute__((noinline)) int midi_try(const seq_sink_t *o,uint8_t st,uint8_t n,uint8_t v)
{
    if(o->midi_try)return o->midi_try(o->ctx,st,n,v);
    if(!o->midi)return 0;
    midi(o,st,n,v);return 1;
}
static __attribute__((noinline)) int bass_midi_shared(const seq_t *s,int b)
{
    int peer=b^1;
    return s->bass_notes_out[b]!=255 && s->bass_notes_out[b]==s->bass_notes_out[peer] &&
        s->bass_channels_out[b]==s->bass_channels_out[peer];
}
/* These shared bass paths must remain single copies: both constant-specialized
 * advance loops use them, and MIDI cleanup also runs outside the musical loop. */
static __attribute__((noinline)) int bass_midi_off(seq_t *s,int b,const seq_sink_t *o)
{
    unsigned bit=FOLLOW_MIDI_REFRESH_A<<b;
    if(!bass_midi_shared(s,b) && s->bass_notes_out[b]!=255 && s->bass_channels_out[b]<16 &&
        !midi_try(o,(uint8_t)(0x80|s->bass_channels_out[b]),s->bass_notes_out[b],0)) {
        s->arrangement.reserved|=(uint8_t)bit;return 0; /* keep actual ownership until accepted */
    }
    s->bass_notes_out[b]=s->bass_channels_out[b]=255;
    s->arrangement.reserved&=(uint8_t)~bit;return 1;
}
static __attribute__((noinline)) void bass_release(seq_t *s,int b,const seq_sink_t *o)
{
    seq_track_t *tr=&s->t[TRK_BASS0+b];
    if(tr->sounding) {if(o->bass_off)o->bass_off(o->ctx,b);tr->sounding=0;}
    (void)bass_midi_off(s,b,o);tr->to_off=0;
#ifdef X0X_ARP_PROTOTYPE
    s->generated_mask&=(uint8_t)~(1u<<b);
#endif
}
void seq_notes_clear(seq_t *s,const seq_sink_t *o)
{
#ifdef X0X_ARP_PROTOTYPE
    if(o->bass_sources_clear)o->bass_sources_clear(o->ctx);
#endif
    int b;
    if(o->midi_cancel)o->midi_cancel(o->ctx);
    pad_release(s,o);
    for(b=0;b<NBASS;b++) {
        int sounding=s->t[TRK_BASS0+b].sounding;
        bass_release(s,b,o);if(!sounding && o->bass_off)o->bass_off(o->ctx,b);
        s->t[TRK_BASS0+b].held_note=0;s->t[TRK_BASS0+b].trigger_rejected=0;
    }
    s->arrangement.reserved&=(uint8_t)(FOLLOW_MIDI_REFRESH_A|(FOLLOW_MIDI_REFRESH_A<<1));
}
static void bass_midi_on(seq_t *s,int b,int note,int accent,int retrigger,const seq_sink_t *o)
{
    unsigned bit=FOLLOW_MIDI_REFRESH_A<<b;
    uint8_t channel=s->ch[TRK_BASS0+b],old=s->bass_notes_out[b],old_channel=s->bass_channels_out[b];
#ifdef X0X_AUTO_BREAK_MIDI
    if(s->auto_midi_mask&(UINT32_C(1)<<(22+b))){(void)bass_midi_off(s,b,o);return;}
#endif
    if(retrigger)s->arrangement.reserved|=(uint8_t)bit;
    if(!s->send_notes || !s->midi_ready || channel>=16) {(void)bass_midi_off(s,b,o);return;}
    /* Two basses may share one receiver tone. Existing ownership pairs are references;
       the final reference alone emits Off. A shared tone has one MIDI attack. */
    {
        int peer=b^1;unsigned peer_bit=FOLLOW_MIDI_REFRESH_A<<peer;
        if(s->bass_notes_out[peer]==(uint8_t)note && s->bass_channels_out[peer]==channel) {
            if(s->arrangement.reserved&peer_bit) {
                if(!bass_midi_off(s,peer,o))return;
            } else {
                if(old!=(uint8_t)note || old_channel!=channel) {
                    if(!bass_midi_off(s,b,o))return;
                }
                s->bass_notes_out[b]=(uint8_t)note;s->bass_channels_out[b]=channel;
                s->arrangement.reserved&=(uint8_t)~bit;return;
            }
        }
        if(bass_midi_shared(s,b)) {
            if(!midi_try(o,(uint8_t)(0x90|channel),(uint8_t)note,accent?127:90))return;
            s->bass_notes_out[b]=(uint8_t)note;s->bass_channels_out[b]=channel;
            s->arrangement.reserved&=(uint8_t)~bit;return;
        }
    }
    if(old==(uint8_t)note && old_channel==channel && !(s->arrangement.reserved&bit))return;
    if(old!=255 && old_channel<16) {
        uint8_t on=(uint8_t)(0x90|channel),off=(uint8_t)(0x80|old_channel),velocity=accent?127:90;
        int off_first=(s->arrangement.reserved&bit) || old_channel!=channel;
        if(o->midi_pair_try) {
            if(!(off_first?o->midi_pair_try(o->ctx,off,old,0,on,(uint8_t)note,velocity):
                 o->midi_pair_try(o->ctx,on,(uint8_t)note,velocity,off,old,0)))return;
        } else if(o->midi_try) {
            /* A feedback sink lacking pair support must accept Off before any new On. */
            if(!bass_midi_off(s,b,o))return;
            if(!midi_try(o,on,(uint8_t)note,velocity))return;
        } else {
            if(!o->midi)return;
            if(off_first){midi(o,off,old,0);midi(o,on,(uint8_t)note,velocity);}
            else {midi(o,on,(uint8_t)note,velocity);midi(o,off,old,0);}
        }
    } else if(!midi_try(o,(uint8_t)(0x90|channel),(uint8_t)note,accent?127:90))return;
    s->bass_notes_out[b]=(uint8_t)note;s->bass_channels_out[b]=channel;s->arrangement.reserved&=(uint8_t)~bit;
}
void seq_midi_prepare(seq_t *s,int connected,const seq_sink_t *o)
{
    int b;uint8_t notes[3];
#ifdef X0X_ARP_PROTOTYPE
    if(s->midi_ready && !connected && o->bass_sources_clear)o->bass_sources_clear(o->ctx);
#endif
    if(s->midi_ready && !connected && o->midi_cancel)o->midi_cancel(o->ctx);
    if(!connected)s->out_stop_pending=0;
    s->midi_ready=(uint8_t)(connected!=0);
    if(seq_pad_desired(s,notes))pad_release(s,o);
    for(b=0;b<NBASS;b++) {
        seq_track_t *tr=&s->t[TRK_BASS0+b];
#ifdef X0X_AUTO_BREAK_MIDI
        if(s->auto_midi_mask&(UINT32_C(1)<<(22+b)))(void)bass_midi_off(s,b,o);
#endif
        if(s->mute & (1u<<(MUTE_BASS0+b))) {bass_release(s,b,o);continue;}
        if(!tr->sounding || !s->playing || !s->send_notes || !s->midi_ready || s->ch[TRK_BASS0+b]>=16 ||
            (s->bass_notes_out[b]!=255 && s->ch[TRK_BASS0+b]!=s->bass_channels_out[b]))(void)bass_midi_off(s,b,o);
    }
}
void seq_midi_sync(seq_t *s,int connected,const seq_sink_t *o)
{
    int b;seq_midi_prepare(s,connected,o);
    if(!s->playing)return;
    for(b=0;b<NBASS;b++) {
        seq_track_t *tr=&s->t[TRK_BASS0+b];
        if(tr->sounding && !(s->mute&(1u<<(MUTE_BASS0+b))))
            bass_midi_on(s,b,tr->held_note&127u,(s->arrangement.reserved&(FOLLOW_ACCENT_A<<b))!=0,0,o);
    }
    pad_sync(s,o);
}
int seq_bass_resolve(seq_t *s,int b,int source,int transpose,uint8_t *note)
{
    unsigned mode=arrangement_bass_mode(s->arrangement.flags,b);
    if(mode==BASS_FOLLOW_SCALE){
        const arrangement_settings_t *a=s->arrangement.intent;
        return a && harmony_scale_note(a->key,a->mode,source,transpose,a->bass_low[b],a->bass_high[b],note);
    }
    if(s->pattern_preview || !(s->arrangement.flags&ARR_ENABLED) || !mode || !s->arrangement.degree) {
        int n=source+transpose;*note=(uint8_t)(n<0?0:n>127?127:n);return 1;
    }
    {
        harmony_spec_t spec={s->arrangement.key,s->arrangement.mode,s->arrangement.degree,s->arrangement.parent};
        const arrangement_settings_t *intent=s->arrangement.intent;
        return intent && harmony_resolve_note(&spec,source,transpose,intent->bass_low[b],intent->bass_high[b],
            mode==BASS_FOLLOW_ROOT?HARMONY_ROOT_ONLY:HARMONY_CHORD_TONES,note);
    }
}
/* source_note bit 7 marks a temporary projected NOTE, never persisted. */
static int bass_variation_legal(const seq_t *s,int b,int note)
{
    const pattern_variation_t *v=&s->variation;
    return v->lane!=22+b || v->pattern!=s->ppat[TRK_BASS0+b] ||
        (pattern_variation_valid(v) && note>=v->low && note<=v->high && (v->notes&(1u<<(note%12))));
}
static int bass_source_resolve(seq_t *s,int b,int source,int transpose,uint8_t *note,const seq_sink_t *o)
{
    if(seq_freeze_held(s,22+b)){*note=(uint8_t)(source&127);return 1;}
#ifdef X0X_ARP_PROTOTYPE
    if(s->generated_mask&(1u<<b))return seq_bass_resolve(s,b,source&127,0,note) && (!o->bass_projected || o->bass_projected(o->ctx,b,note)==1);
#endif
    return seq_bass_resolve(s,b,source&127,transpose,note) &&
        (!(source&128) || bass_variation_legal(s,b,*note));
}
/* At most one octave either way; no RNG state, heap, project or articulation writes.
 * Check the FINAL pitch against both snapshot and the normal live follow resolver. */
static uint8_t bass_variation_source(seq_t *s,int b,int step,uint8_t source,int transpose,uint8_t *note
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,const seq_sink_t *o
#endif
)
{
    const pattern_variation_t *v=&s->variation;uint8_t resolved;
    unsigned cycle=s->t[TRK_BASS0+b].variation_cycle;int base=*note;
    if(v->lane!=22+b || v->pattern!=s->ppat[TRK_BASS0+b] ||
       !pattern_variation_selected(v,step,seq_part_len(s,TRK_BASS0+b),cycle))return source;
#ifdef X0X_SCOPED_LOCKS_PROJECT
    uint16_t lock_mask=0xfffu;uint8_t lock_low=0,lock_high=127;
    if(o&&o->bass_variation_domain&&!o->bass_variation_domain(o->ctx,b,step,&lock_mask,&lock_low,&lock_high))return source;
#endif
    unsigned h=(unsigned)v->seed+1u+((unsigned)step*73u);
    if(v->options&1u)h^=((cycle>>(v->every+1u))+1u)*0x9e3779b9u;
    h^=h<<13;h^=h>>17;h^=h<<5;
    int direction=v->mode==1?1:v->mode==2?-1:(h&1u)?1:-1;
    for(int distance=1;distance<=12;distance++)for(int side=0;side<(v->mode?1:2);side++){
        int candidate=base+distance*(side?-direction:direction),input=candidate-transpose;
        if(input<0 || input>127 || candidate<0 || candidate>127 || !bass_variation_legal(s,b,candidate))continue;
#ifdef X0X_SCOPED_LOCKS_PROJECT
        if(candidate<lock_low||candidate>lock_high||!(lock_mask&(1u<<(candidate%12))))continue;
#endif
        if(seq_bass_resolve(s,b,input,transpose,&resolved) && resolved==candidate){*note=resolved;return (uint8_t)(input|128);}
    }
    return source; /* no legal alternative: keep the exact base event */
}
static void bass_retune_held(seq_t *s,int b,const seq_sink_t *o)
{
    seq_track_t *tr=&s->t[TRK_BASS0+b];uint8_t note;
    unsigned bit=FOLLOW_RETUNE_A<<b;
    if(seq_freeze_held(s,22+b))return;
    if(!(s->arrangement.reserved&bit))return;
    s->arrangement.reserved &= (uint8_t)~bit;
    if(s->mute&(1u<<(MUTE_BASS0+b))) {bass_release(s,b,o);return;}
    if(!tr->sounding)return;
    if(arrangement_bass_mode(s->arrangement.flags,b)!=BASS_FOLLOW_SCALE &&
       (s->pattern_preview || !(s->arrangement.flags&ARR_ENABLED) || !arrangement_bass_mode(s->arrangement.flags,b) || !s->arrangement.degree))return;
    if(!bass_source_resolve(s,b,
#ifdef X0X_ARP_PROTOTYPE
        (s->generated_mask&(1u<<b))?tr->source_note:
#endif
        (tr->held_note&127u)|(tr->source_note&128u),0,&note,o)) {
        bass_release(s,b,o);tr->held_note=0;s->arrangement.reserved|=(uint8_t)(FOLLOW_BLOCKED_A<<b);return;
    }
    if(note!=(tr->held_note&127u)) {
        int accent=(s->arrangement.reserved&(FOLLOW_ACCENT_A<<b))!=0;
        if(o->bass_retune)o->bass_retune(o->ctx,b,note,accent);
        else if(o->bass_on)o->bass_on(o->ctx,b,note,accent,1);
        tr->held_note=(uint8_t)(note|(tr->held_note&128u));
        bass_midi_on(s,b,note,accent,0,o);
    }
}
void seq_cc_reconcile(seq_t *s,const seq_sink_t *o){
    const arrangement_settings_t *a=s->arrangement.intent;
    if(a){s->arrangement.key=a->key;s->arrangement.mode=a->mode;s->arrangement.parent=a->parent;
        if(s->song && s->song_pos<s->song->len)s->arrangement.degree=ARR_DEGREE(a->degree[s->song_pos]);}
    for(int b=0;b<NBASS;b++){
        seq_track_t *tr=&s->t[TRK_BASS0+b];uint8_t note;
        if(seq_freeze_held(s,22+b))continue;
        if(!tr->sounding)continue; /* never revive a probability/range-rejected NOTE via TIE */
        if(!bass_source_resolve(s,b,tr->source_note,(int)bpart(s,b)->transpose-24,&note,o)){
            bass_release(s,b,o);tr->held_note=0;s->arrangement.reserved|=(uint8_t)(FOLLOW_BLOCKED_A<<b);continue;
        }
        if(note!=(tr->held_note&127u)){
            int accent=(s->arrangement.reserved&(FOLLOW_ACCENT_A<<b))!=0;
            if(o->bass_retune)o->bass_retune(o->ctx,b,note,accent);
            else if(o->bass_on)o->bass_on(o->ctx,b,note,accent,1);
            tr->held_note=(uint8_t)(note|(tr->held_note&128u));bass_midi_on(s,b,note,accent,0,o);
        }
    }
    seq_midi_sync(s,s->midi_ready,o);
}

static void fire_drum_range(seq_t *s, int k, int p, const seq_sink_t *o,int first,int end)
{
    const dpart_t *d = dpart(s, k);
    float vel = long_drum_at(d,s->ppat[k],k,NDRUM,p) ? 1.0f : (float)s->accent_q7 / 127.0f;
    int v;
    for (v = first; v < end; v++) {
        freeze_begin(s,k*NDRUM+v,p);
        int hit=seq_freeze_held(s,k*NDRUM+v)?bstep_gate(&s->freeze->bass.step[p])==G_NOTE:long_drum_at(d,s->ppat[k],k,v,p);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
        if(expanded(s)&&s->lane_enabled&&!seq_freeze_held(s,k*NDRUM+v))hit=le_runtime_gate(s->ppat[k],(unsigned)(k*NDRUM+v),(unsigned)p,hit);
#endif
        if(!seq_freeze_held(s,k*NDRUM+v) && s->variation.lane==k*NDRUM+v && s->variation.pattern==s->ppat[k]
#ifdef X0X_HIERARCHY_VARIATION
            && (!o->variation_gate_allowed || o->variation_gate_allowed(o->ctx,(unsigned)(k*NDRUM+v),s->ppat[k],(unsigned)p)==1)
#endif
            )
            hit=pattern_variation_hit(&s->variation,hit,p,s->lane_enabled?seq_lane_length(s,k*NDRUM+v):seq_part_len(s,k),seq_lane_cycles(s,k*NDRUM+v));
        if (!hit || ((s->mute | s->vmute) & (1u << (k * NDRUM + v))))
            continue;
        int played=o->drum(o->ctx,k,v,vel);
        if (!played)
            continue;                                /* its chance said no: no MIDI either */
        freeze_record(s,k*NDRUM+v,p,0,G_NOTE);
        if (s->send_notes && s->ch[k] != SEQ_CH_OFF) {
#ifdef X0X_AUTO_BREAK_MIDI
            if(s->auto_midi_mask&(UINT32_C(1)<<(k*NDRUM+v)))continue;
#endif
            uint8_t mv = played>=2&&played<=128?(uint8_t)(played-1):(uint8_t)(vel*127.0f);
#ifdef X0X_AUTO_BREAK_MIDI
            if(s->auto_midi_mask&UINT32_C(0x80000000)){if(o->midi_pair_try)(void)o->midi_pair_try(o->ctx,(uint8_t)(0x90|s->ch[k]),GM_DRUM[k][v],mv,(uint8_t)(0x80|s->ch[k]),GM_DRUM[k][v],0);}
            else
#endif
            {
            midi(o, (uint8_t)(0x90 | s->ch[k]), GM_DRUM[k][v], mv);
            midi(o, (uint8_t)(0x80 | s->ch[k]), GM_DRUM[k][v], 0);
            }
        }
    }
}

static void fire_drum(seq_t *s,int k,int p,const seq_sink_t *o) { fire_drum_range(s,k,p,o,0,NDRUM); }

static __attribute__((noinline)) void fire_bass(seq_t *s,int b,int p,uint64_t step_q8,uint32_t carry,const seq_sink_t *o)
{
    freeze_begin(s,22+b,p);
    seq_track_t *tr=&s->t[TRK_BASS0+b];bpart_t *bp=bpart(s,b);
    bstep_t event=long_bass_at(bp,s->ppat[TRK_BASS0+b],b,p);
    const bstep_t *st=&event;
#ifdef X0X_ARP_PROTOTYPE
    bstep_t generated;int arpeggio=0;
    if(!seq_freeze_held(s,22+b) && o->bass_generated && o->bass_generated(o->ctx,b,p,&generated.note)==1){generated.flags=(uint8_t)(G_NOTE|((p&3)?0:BS_ACCENT));st=&generated;arpeggio=1;}
    s->generated_mask=(uint8_t)((s->generated_mask&~(1u<<b))|(arpeggio<<b));
#endif
#ifdef X0X_STAGGERED_MUTATION
    bstep_t staggered;
    pattern_t *saved_pattern=&s->pat[s->ppat[TRK_BASS0+b]];
    if(p<NSTEPS && !seq_freeze_held(s,22+b) && !arpeggio && stg_get(saved_pattern,(unsigned)b,SM_ENABLE)){
        uint32_t now=(uint32_t)le_runtime_position();
        if(s->stagger_owner[b]!=s->ppat[TRK_BASS0+b]){s->stagger_owner[b]=s->ppat[TRK_BASS0+b];s->stagger_origin[b]=now;}
        stg_step(saved_pattern,(unsigned)b,(unsigned)p,now-s->stagger_origin[b],&staggered);
        if(o->variation_gate_allowed && o->variation_gate_allowed(o->ctx,(unsigned)(22+b),s->ppat[TRK_BASS0+b],(unsigned)p)!=1)
            staggered.flags=st->flags;
        st=&staggered;
    }
#endif
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    bstep_t overlay;
    if(expanded(s)&&!seq_freeze_held(s,22+b)&&le_runtime_effective(s->ppat[TRK_BASS0+b],(unsigned)(22+b))){overlay=*st;overlay.flags=(uint8_t)((overlay.flags&~BS_GATE_MASK)|(le_runtime_gate(s->ppat[TRK_BASS0+b],(unsigned)(22+b),(unsigned)p,0)?G_NOTE:G_REST));st=&overlay;}
#endif
    int gate=bstep_gate(st),hold,nx;uint8_t note;
    uint8_t prev_slide=tr->held_note&128u;
    unsigned blocked=FOLLOW_BLOCKED_A<<b,accentbit=FOLLOW_ACCENT_A<<b,retunebit=FOLLOW_RETUNE_A<<b;
    if(s->mute&(1u<<(MUTE_BASS0+b)))gate=G_REST;
    if(gate==G_REST) {bass_release(s,b,o);tr->held_note=0;s->arrangement.reserved&=(uint8_t)~retunebit;return;}
    if(gate==G_NOTE)s->arrangement.reserved&=(uint8_t)~retunebit; /* NOTE handles final projection once */
    else bass_retune_held(s,b,o);
    if(gate==G_TIE && (tr->trigger_rejected || (s->arrangement.reserved&blocked) ||
        (!tr->sounding && !s->pattern_preview && (s->arrangement.flags&ARR_ENABLED) && s->arrangement.degree && arrangement_bass_mode(s->arrangement.flags,b))))return;
    if(gate==G_TIE && tr->sounding)note=tr->held_note&127u; /* TIE's stored note is not played */
    else {
        if(!bass_source_resolve(s,b,st->note,(int)bp->transpose-24,&note,o)) {
            bass_release(s,b,o);tr->held_note=0;s->arrangement.reserved|=(uint8_t)blocked;return;
        }
        uint8_t source=gate==G_NOTE && !seq_freeze_held(s,22+b)
#ifdef X0X_ARP_PROTOTYPE
            && !arpeggio
#endif
            ?bass_variation_source(s,b,p,st->note,(int)bp->transpose-24,&note
#ifdef X0X_SCOPED_LOCKS_PROJECT
             ,o
#endif
             ):st->note;
        s->arrangement.reserved&=(uint8_t)~blocked; /* successful projection; chance rejection is separate */
        {
            int accent=(st->flags&BS_ACCENT)!=0,slide=tr->sounding && prev_slide;
            int triggered=o->bass_trigger?o->bass_trigger(o->ctx,b,note,accent,slide):1;
            if(!o->bass_trigger && o->bass_on)o->bass_on(o->ctx,b,note,accent,slide);
            if(!triggered) {bass_release(s,b,o);tr->held_note=0;tr->trigger_rejected=1;return;}
            tr->source_note=source;
            bass_midi_on(s,b,note,accent,!slide,o);tr->sounding=1;tr->trigger_rejected=0;
            s->arrangement.reserved=(uint8_t)((s->arrangement.reserved&~(blocked|accentbit))|(accent?accentbit:0));
        }
    }
    freeze_record(s,22+b,p,note,st->flags);
    nx=next_pos(s,TRK_BASS0+b,p,0);
    hold=(st->flags&BS_SLIDE) ||
#ifdef X0X_ARP_PROTOTYPE
        (!arpeggio &&
#endif
        (long_bass_at(bp,s->ppat[TRK_BASS0+b],b,nx).flags&BS_GATE_MASK)==G_TIE
#ifdef X0X_ARP_PROTOTYPE
        )
#endif
        ;
    tr->held_note=(uint8_t)(note|((st->flags&BS_SLIDE)?128u:0));
    tr->to_off=hold?0:carry+step_q8/2u;
}

int seq_part_muted(const seq_t *s, int p)
{
    uint32_t m = seq_part_mask(p);
    return (s->mute & m) == m;
}

/* the song's bar k into the parts and their mutes (into next[]: the caller switches) */
static void song_read(seq_t *s, int k, uint8_t *next)
{
    const song_bar_t *b = &s->song->bar[k];
    uint32_t mute = 0;                                  /* the bar decides every part's mute (built up, */
    int p;                                              /* not masked: ~mask reads as a ROM address) */
    for (p = 0; p < NTRACKS; p++) {
        next[p] = b->pat[p] < NPAT ? b->pat[p] : 0;
        if (b->mute >> p & 1u)
            mute |= seq_part_mask(p);
    }
    s->mute = mute;
}

static __attribute__((noinline)) void row_reset(seq_t *s,int kit,int from_top);
static int latched_rate(const seq_t *s,int lane);
static void latch_rate(seq_t *s,int lane,int rate);

/* Compact per-row clocks. Existing five tracks retain gate/RNG/motion state. */
static seq_lane_clock_t *row_clock(seq_t *s,int lane)
{return &s->lane[(lane/11)*10+lane%11-1];}
int seq_lane_length(const seq_t *s,int lane)
{int part=poly_part(lane);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 const le_voice_result *r=le_runtime_effective(s->ppat[part],(unsigned)lane);if(expanded(s)&&(lane>=22||s->lane_enabled)&&r)return r->length;
#endif
 if(part<TRK_BRK && long_bank.length[s->ppat[part]][part])return long_bank.length[s->ppat[part]][part];
 int base=poly_length(s->pat,s->lane_sound,s->ppat[part],lane);
 return part<TRK_BRK?(int)long_length(s->ppat[part],part,base):base;}
int seq_lane_rate(const seq_t *s,int lane)
{int part=poly_part(lane);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 const le_voice_result *r=le_runtime_effective(s->ppat[part],(unsigned)lane);if(expanded(s)&&(lane>=22||s->lane_enabled)&&r)return r->rate;
#endif
 return poly_rate(s->pat,s->lane_sound,s->ppat[part],lane);}
unsigned seq_lane_cycles(const seq_t *s,int lane)
{return s->lane_enabled && lane<22 && lane%11 ? row_clock((seq_t *)s,lane)->bars : s->t[poly_part(lane)].bars;}
int seq_lane_position(const seq_t *s,int lane)
{return s->lane_enabled && lane<22 && lane%11 ? row_clock((seq_t *)s,lane)->pos : s->t[poly_part(lane)].started?s->t[poly_part(lane)].pos:255;}
int seq_lane_latched_rate(const seq_t *s,int lane);
static int latched_rate(const seq_t *s,int lane) {return seq_lane_latched_rate(s,lane);}
int seq_lane_latched_rate(const seq_t *s,int lane)
{
 if(expanded(s))return !s->playing?seq_lane_rate(s,lane):(int)(*rate_clock((seq_t *)s,lane)&31u);
 unsigned bit=(unsigned)lane*3,n=bit/8,sh=bit%8,x=s->lane_rate[n];
 if(n+1<sizeof s->lane_rate)x|=(unsigned)s->lane_rate[n+1]<<8;
 return (x>>sh)&7;
}
static void latch_rate(seq_t *s,int lane,int rate)
{
 if(expanded(s)){s->rate_units[lane]&=4095u;uint8_t *c=rate_clock(s,lane);*c=(uint8_t)((*c&96u)|(unsigned)rate);return;}
 unsigned bit=(unsigned)lane*3,n=bit/8,sh=bit%8,x=s->lane_rate[n],mask=7u<<sh;
 if(n+1<sizeof s->lane_rate)x|=(unsigned)s->lane_rate[n+1]<<8;
 x=(x&~mask)|((unsigned)rate<<sh);s->lane_rate[n]=(uint8_t)x;
 if(n+1<sizeof s->lane_rate)s->lane_rate[n+1]=(uint8_t)(x>>8);
}
static __attribute__((noinline)) void row_reset(seq_t *s,int kit,int from_top)
{
 int v;for(v=1;v<NDRUM;v++){
  int lane=kit*11+v,rate=seq_lane_rate(s,lane);seq_lane_clock_t *c=row_clock(s,lane);
  if(from_top){c->pos=255;c->bars=0;}
  latch_rate(s,lane,rate);if(!expanded(s))c->ext_ticks=(uint8_t)(TICKS_PER_STEP[rate]-1);
  c->to_next=s->ext?rate_idle(s,lane):0;
 }
}
static __attribute__((noinline)) void row_fire(seq_t *s,int lane,const seq_sink_t *o)
{
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 if(expanded(s))le_runtime_boundary(s->ppat[poly_part(lane)],(unsigned)lane,poly_sync_family(s->pat,s->lane_sound,lane));
#endif
 seq_lane_clock_t *c=row_clock(s,lane);int rate=rate_boundary(s,lane),len=seq_lane_length(s,lane);
 int p=c->pos==255?0:(c->pos+1>=len?0:c->pos+1),np=p+1>=len?0:p+1;
 uint32_t unit=expanded(s)?rate_unit(s,lane):256u,carry=c->to_next<unit?c->to_next:0;
 if(expanded(s))carry=adopt_rate_unit(s,lane,carry);
 uint64_t L=rate_interval(s,rate),sw=swing_q8(s,rate,L);
 int first=c->pos==255;
 if(!first && !p)c->bars++;
 c->pos=(uint8_t)p;latch_rate(s,lane,rate);
 fire_drum_range(s,lane/11,p,o,lane%11,lane%11+1);
 uint64_t due=carry+step_window(s,lane,p,np,first,L,sw);
 c->to_next=s->ext && !expanded(s)?NEVER:expanded(s)?rate_store(s,lane,due):due;
 CUE_SET(s,lane,rate,p,np);
}

#include "../app/song_template.h"
static void arrangement_latch(seq_t *s, uint16_t block)
{
    s->pad_status|=PAD_ARMED;
    volatile arrangement_runtime_t *a = &s->arrangement;
    uint8_t next[NTRACKS];
    int t;
    if (s->song_audition) {
        block &= 127u;
        unsigned pattern = intro_128_pattern(block);
        for (t=0; t<NTRACKS; ++t) next[t] = (uint8_t)pattern;
        a->mute = 0;
    } else {
        if (block >= s->song->len) block = 0;
        song_read(s, block, next);
        a->mute = s->song->bar[block].mute;
    }
    s->song_pos = block;
    unsigned metadata = s->song_audition ? 0 : a->intent->degree[block];
    a->degree = ARR_DEGREE(metadata);
    a->clock_started=(uint8_t)((a->clock_started&1u)|((metadata&24u)>>2));
    a->key = a->intent->key; a->mode = a->intent->mode; a->parent = a->intent->parent;
    a->reserved |= FOLLOW_RETUNE_A | (FOLLOW_RETUNE_A<<1);
    s->song_rep = (uint8_t)s->song_audition ? 1 : ARR_BARS(&s->song->bar[block],metadata);
    for (t = 0; t < NTRACKS; t++) {
        a->pat[t] = next[t];
        if (next[t] != s->ppat[t]) {
            seq_track_t *tr = &s->t[t];
            INPUT_PATTERN_RETIRE(s);s->ppat[t] = next[t]; if(s->lane_sound){latch_rate(s,t<NKIT?t*11:t+20,part_rate(s,t));if(t<NKIT)row_reset(s,t,1);} tr->started = 0; tr->bars = 0; tr->variation_step=tr->variation_cycle=0; tr->pp_dir = 1;
            tr->to_next = s->ext ? rate_idle(s,t<NKIT?t*11:t+20) : 0;
            if(!expanded(s))tr->ext_ticks = (uint8_t)(TICKS_PER_STEP[part_rate(s,t)] - 1);
        }
        s->pcue[t] = 255;
    }
}

static __attribute__((noinline)) void poly_mode_boundary(seq_t *s)
{
 if(s->lane_sound){int enabled=poly_mode(s->lane_sound);if(enabled!=s->lane_enabled){s->lane_enabled=(uint8_t)enabled;if(enabled){row_reset(s,0,1);row_reset(s,1,1);}}}
}

static __attribute__((noinline)) void poly_musical_tick(seq_t *s);

static void arrangement_tick(seq_t *s)
{
    volatile arrangement_runtime_t *a = &s->arrangement;
    if(!arrangement_active(s)){if(s->lane_sound)poly_musical_tick(s);return;}
    if(!s->playing)return;
    if (!(a->clock_started&1u)) { a->clock_started |= 1u; return; }
    if (++a->tick < 96) return;
    a->tick = 0;
    poly_mode_boundary(s);rate_bar(s);
    if (s->song_audition) {
        if (s->song_pos == 127 && s->audition_loops != UINT16_MAX) ++s->audition_loops;
        arrangement_latch(s,(uint16_t)(s->song_pos + 1));
        return;
    }
    if (a->queued < s->song->len) {
        uint8_t block = a->queued;
        a->queued = 255; arrangement_latch(s,block);
    } else if (s->song_rep <= 1) arrangement_latch(s,(uint16_t)(s->song_pos + 1));
    else s->song_rep--;
}

/* the live state (next[], the mutes) into the song's bar k, growing it */
static void song_write(seq_t *s, int k, const uint8_t *next)
{
    song_bar_t *b = &s->song->bar[k];
    int p;
    b->mute = 0;
    for (p = 0; p < NTRACKS; p++) {
        b->pat[p] = next[p];
        if (seq_part_muted(s, p))
            b->mute |= (uint8_t)(1u << p);
    }
    if (s->song->len < k + 1)
        s->song->len = (uint16_t)(k + 1);
}

static int song_plays(const seq_t *s) { return s->song_on && s->song && (s->song_rec || s->song->len); }

/* the bar's end (the 909 wrapping), or the start: cues, the chain or the song decide each
 * part's next pattern. Returns the parts whose pattern changed (bit t). */
static uint32_t bar_end(seq_t *s, int start)
{
    uint8_t next[NTRACKS];
    uint32_t changed = 0;
    int t, cued = 0;
    for (t = 0; t < NTRACKS; t++)
        next[t] = s->ppat[t];
    if (song_plays(s) && !s->song_rec) {               /* the song: its next bar (looping), or this one again */
        int k = start ? s->song_start : s->song_pos + 1;
        if (!start && s->song_rep > 1 && s->song_pos < s->song->len) {
            k = s->song_pos;
            s->song_rep--;
        } else {
            if (k >= s->song->len)
                k = 0;
            s->song_rep = (uint8_t)SONG_REP(&s->song->bar[k]);
        }
        s->song_pos = (uint16_t)k;
        song_read(s, k, next);
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = 0xFF;
    } else {
        for (t = 0; t < NTRACKS; t++)
            if (s->pcue[t] < NPAT) {
                next[t] = s->pcue[t];
                s->pcue[t] = 0xFF;
                cued = 1;
            }
        if (!cued && !start && s->chain_a != s->chain_b) {
            int a = s->chain_a < s->chain_b ? s->chain_a : s->chain_b;
            int b = s->chain_a < s->chain_b ? s->chain_b : s->chain_a, c = s->ppat[TRK_DRUM];
            c = (c < a || c >= b) ? a : c + 1;
            for (t = 0; t < NTRACKS; t++)
                next[t] = (uint8_t)c;
        }
        if (song_plays(s)) {                           /* recording: what plays is the song */
            int k = start ? s->song_start : s->song_pos + 1;
            if (k >= NSONG) {
                s->song_rec = 0;                       /* full */
            } else {
                if (start && k < s->song->len)         /* overdub from where the song is */
                    song_read(s, k, next);
                s->song_pos = (uint16_t)k;
                song_write(s, k, next);
            }
        }
    }
    for (t = 0; t < NTRACKS; t++)
        if (next[t] != s->ppat[t]) {
            INPUT_PATTERN_RETIRE(s);s->ppat[t] = next[t];
            changed |= 1u << t;
        }
    return changed;
}

static void auto_mutate(seq_t *s, int b
#ifdef X0X_SCOPED_LOCKS_PROJECT
 ,const seq_sink_t *o
#endif
)
{
    bpart_t *bp = bpart(s, b);
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    tr->bars++;
    if (s->song_audition) return;
#ifdef X0X_STAGGERED_MUTATION
    if(stg_get(&s->pat[s->ppat[TRK_BASS0+b]],(unsigned)b,SM_ENABLE))return;
#endif
    if (!(s->variation.lane==22+b && s->variation.pattern==s->ppat[TRK_BASS0+b]) && bp->gen.mutate_bars && tr->bars % bp->gen.mutate_bars == 0)
    {
#ifdef X0X_SCOPED_LOCKS_PROJECT
        if(o&&o->bass_mutate_locked){bpart_t candidate;if(o->bass_mutate_locked(o->ctx,b,&s->mut_rng[b],&candidate)==0)*bp=candidate;}
        else
#endif
        tb3po_mutate(bp, &s->mut_rng[b]);
    }
}

/* fire track t's next step now; returns the parts whose pattern changed (the 909 wrapping) */
static __attribute__((noinline)) uint32_t fire_step(seq_t *s, int t, const seq_sink_t *o, int arrangement)
{
    seq_track_t *tr = &s->t[t];
    int lane=t<NKIT?t*11:t+20;
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    if(expanded(s)&&lane<24&&(lane>=22||s->lane_enabled))le_runtime_boundary(s->ppat[t],(unsigned)lane,poly_sync_family(s->pat,s->lane_sound,lane));
#endif
    int rate=s->lane_sound?rate_boundary(s,lane):part_rate(s,t),p,wrapped;
    if(s->lane_sound)latch_rate(s,lane,rate);
    uint32_t changed = 0;
    uint64_t L = step_wide_q8(s, rate);
    uint32_t unit=expanded(s)?rate_unit(s,lane):256u;
    uint32_t carry = tr->to_next < unit ? tr->to_next : 0;
    if(expanded(s))carry=adopt_rate_unit(s,lane,carry);   /* the step was due this far into the sample: keep it */
    int bass = is_bass(t);
    const int first = !tr->started;
    if (!tr->started) {
        p = (bass && bpart(s, t - TRK_BASS0)->dir == DIR_REV) ? seq_part_len(s, t) - 1 : 0;
        tr->started = 1;
        wrapped = 0;
    } else {
        p = next_pos(s, t, tr->pos, 1);
        wrapped = !bass ? p == 0 : p == 0 || (bpart(s, t - TRK_BASS0)->dir == DIR_REV && p == seq_part_len(s, t) - 1);
    }
    if (wrapped && t == TRK_DRUM && !arrangement && !s->lane_sound && (changed = bar_end(s, 0)) != 0) {
        rate = part_rate(s, t);                       /* the 909's new pattern */
        L = seq_step_q8(s, rate);
        p = 0;
    }
    if (wrapped && bass)
        auto_mutate(s, t - TRK_BASS0
#ifdef X0X_SCOPED_LOCKS_PROJECT
         ,o
#endif
         );
    if (wrapped && (t == TRK_BRK || is_drum(t)))   /* (the 303s count theirs in auto_mutate) */
        tr->bars++;
    if (changed & 1u)                                /* the 909's new pattern: its passes from 1 again, as */
        tr->bars = 0;                                /* restart() does for the others (probability cycles) */
    if(bass){
        if(tr->variation_step>=seq_part_len(s,t)){tr->variation_step=0;tr->variation_cycle++;}
        tr->variation_step++;
    }
    tr->pos = (uint8_t)p;
    if (o->step)                                     /* first: the step's motion and p-locks, which the hit */
        o->step(o->ctx, t, p);                       /* below must hear (a drum takes its tune as it fires) */
    if (is_drum(t))
        { if(s->lane_enabled)fire_drum_range(s,t,p,o,0,1);else fire_drum(s,t,p,o); }
    else if (t == TRK_BRK) {
        if (o->brk)
            o->brk(o->ctx, p, tr->bars, (float)(uint32_t)(L >> 8) + (float)(uint8_t)L / 256.0f,
                   (s->lane_sound ? poly_break_gate(s->pat,s->lane_sound,s->ppat[TRK_BRK],p) : (int)(s->pat[s->ppat[TRK_BRK]].brk.steps >> p & 1u)) && !(s->mute & (1u << MUTE_BRK)));
    } else
        fire_bass(s, t - TRK_BASS0, p, L, expanded(s)?carry*256u/rate_unit(s,lane):carry, o);
    if (s->ext && !expanded(s)) {
        tr->to_next = NEVER;                         /* the clock arms the next one */
    } else {
        /* the step that follows p: swung if it is an odd one */
        int np = next_pos(s, t, p, 0);
        if(expanded(s))L=rate_interval(s,rate);
        uint64_t sw = swing_q8(s, rate, L);
        uint64_t due=carry+step_window(s,lane,p,np,first||changed,L,sw);
        tr->to_next = expanded(s)?rate_store(s,lane,due):due;
        CUE_SET(s,lane,rate,p,np);
    }
    return changed;
}

static void restart(seq_t *s, uint32_t parts)  /* parts whose pattern switched: from step 1 (not the 909's) */
{
    int t;
    for (t = 1; t < NTRACKS; t++) {
        if (!(parts >> t & 1u))
            continue;
        s->t[t].started = 0;
#ifdef X0X_CLOCK_CUE_PHASE
        /* Charles Vestal/fc79 X0X v1.2.2 #26: this tick already armed step1. */
        s->t[t].to_next = 0;if(!expanded(s))s->t[t].ext_ticks = 0;
#else
        s->t[t].to_next = s->ext ? rate_idle(s,t<NKIT?t*11:t+20) : 0;
        if(!expanded(s))s->t[t].ext_ticks = (uint8_t)(TICKS_PER_STEP[part_rate(s, t)] - 1);
#endif
        s->t[t].bars = 0;
        s->t[t].variation_step=s->t[t].variation_cycle=0;
        s->t[t].pp_dir = 1;
        if(s->lane_sound && t<NKIT)row_reset(s,t,1);
    }
}

static __attribute__((noinline)) void do_start(seq_t *s, int from_top, const seq_sink_t *o, int arrangement)
{
    int t;
#ifdef X0X_ARP_PROTOTYPE
    if(o->bass_sources_clear)o->bass_sources_clear(o->ctx);
#endif
    if (from_top) {
        s->arrangement.reserved=0;
        if(s->lane_sound)s->arrangement.tick=s->arrangement.clock_started=0;
        if (arrangement) {
            s->arrangement.tick = s->arrangement.clock_started = 0;
            s->arrangement.queued = 255;
            arrangement_latch(s,s->song_start);
        } else bar_end(s, 1);                         /* legacy 909 cycle semantics */
    }
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        if (from_top) {
            tr->started = 0;
            tr->trigger_rejected=0;
            tr->bars = 0;
            tr->variation_step=tr->variation_cycle=0;
            tr->pp_dir = 1;
        }
        if(s->lane_sound){latch_rate(s,t<NKIT?t*11:t+20,part_rate(s,t));if(t<NKIT)row_reset(s,t,from_top);}
        tr->to_off = 0;
        tr->to_next = s->ext ? rate_idle(s,t<NKIT?t*11:t+20) : 0;
        if(!expanded(s))tr->ext_ticks = (uint8_t)(TICKS_PER_STEP[part_rate(s, t)] - 1);   /* the first clock is the downbeat */
    }
    s->clk_to_next = 0;
#ifdef X0X_SYNTH_FADE_PROTOTYPE
    s->fade_run_epoch++;
    s->fade_from_top=(uint8_t)from_top;
#endif
    s->playing = 1;
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
    le_runtime_transport(1,from_top);
#ifdef X0X_STAGGERED_MUTATION
    if(from_top)for(unsigned b=0;b<NBASS;b++)s->stagger_owner[b]=255;
#endif
#endif
    if((s->clock.role_source&3u)==CLOCK_FOLLOW){
        /* Start and Continue are timestamp barriers. Pending clocks in this
         * drain belong to the previous transport epoch. */
        s->ext_pending=0;
        s->clock.state=CLOCK_RUNNING;s->ext_since=0;s->clk_to_next=(timing_rate_get()/2u+1u)<<8;
    }
    s->pad_status|=PAD_ARMED;
#ifdef X0X_WEB
    web_seq_transport(1, from_top);
#endif
#ifdef X0X_EUCLIDEAN_LIVE
    euclidean_live_transport(1,from_top);
#endif
    /* Start/Continue packet was accepted before local transport is released. */
}

uint32_t seq_retirement_diagnostic[4];
__attribute__((noinline)) void seq_retirement_note(const seq_t *s,unsigned reason,unsigned count){
 if((s->clock.role_source&3u)!=CLOCK_FOLLOW)return;
#ifdef X0X_USB_RX_TRACE_V1
 if(s->clock.role_source==CLOCK_FOLLOW)
  plat_usb_rx_trace_retirement(reason,count,s->clock.generation,s->transport_epoch,s->ext_since);
#endif
 if(seq_retirement_diagnostic[0])return;
#ifdef X0X_FIRST_REJECT_DETAIL
 if(reason!=2u)seq_first_reject_detail[8]&=~FR_VALID;
#endif
 seq_retirement_diagnostic[1]=s->clock.generation;seq_retirement_diagnostic[2]=s->transport_epoch;seq_retirement_diagnostic[3]=s->ext_since;
 __asm__ volatile("" ::: "memory");seq_retirement_diagnostic[0]=reason|((count&255u)<<8);
}
static unsigned clock_role(const seq_t *s){return s->clock.role_source&3u;}
static int clock_output(const seq_t *s){
#ifdef X0X_FOLLOW_CONTROL
    if(clock_role(s)==CLOCK_STANDALONE && s->clock_input_off)return s->send_clock;
#endif
    return clock_role(s)==CLOCK_LEAD || (clock_role(s)==CLOCK_LEGACY && !s->ext && s->send_clock);}
static int clock_schedule(const seq_t *s){unsigned role=clock_role(s);return (role-1u)<2u || s->send_clock;}
static __attribute__((noinline)) void clock_tick(seq_t *s){
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
le_runtime_pulse(s->playing);
#endif
if(s->clock.tick_lo!=UINT32_MAX || s->clock.tick_hi!=UINT32_MAX){if(++s->clock.tick_lo==0)s->clock.tick_hi++;}s->clock.age=0;s->clock.flags|=CLOCK_TICK_VALID;}
static void clock_generation(seq_t *s){if(s->clock.generation!=UINT32_MAX)s->clock.generation++;}
static void clock_cutoff(seq_t *s,const seq_sink_t *o){CUE_CLEAR(s);EFFECTS_CLOCK_RESET(s);s->ext_pending=0;if(o->clock_retire)o->clock_retire(o->ctx,7);}
void seq_clock_request(seq_t *s,uint8_t packed,const seq_sink_t *o){
    s->clock.flags&=(uint8_t)~(CLOCK_CONFIG_APPLIED|CLOCK_INVALIDATED);
    s->clock.pending=(uint8_t)(packed+1u);s->clock.state=CLOCK_TRANSITION;
    clock_cutoff(s,o);seq_stop(s);
}
int seq_clock_admit(seq_t *s,unsigned source,unsigned status){
    unsigned role=clock_role(s);
#ifdef X0X_FOLLOW_CONTROL
    if(s->clock_input_off)return 0;
#endif
    if(s->clock.pending || (s->clock.flags&CLOCK_RETIRED) || s->clock.generation==UINT32_MAX)return 0;
    if(role==CLOCK_LEGACY)return 1;
    if(role!=CLOCK_FOLLOW || source!=s->clock.role_source>>2)return 0;
    /* Reacquired ticks measure age only. An explicit owner Start/Continue is required. */
    return 1;
}
static void do_stop(seq_t *s, const seq_sink_t *o, int arrangement)
{
    int retired=(s->out_stop_pending&2u)!=0;
#ifdef X0X_AUTO_BREAK_MIDI
    if(o->auto_stop)o->auto_stop(o->ctx);
#endif
    if(o->midi_transport_cancel)o->midi_transport_cancel(o->ctx);
    else if(o->midi_cancel)o->midi_cancel(o->ctx);
    pad_release(s,o);
    int b, t;
#ifdef X0X_ARP_PROTOTYPE
    if(o->bass_sources_clear)o->bass_sources_clear(o->ctx);
#endif
    s->playing = 0;
    if(clock_role(s)==CLOCK_FOLLOW && s->clock.state!=CLOCK_LOST && s->clock.state!=CLOCK_TRANSITION)s->clock.state=CLOCK_STOPPED;
    if (arrangement) s->arrangement.queued = 255;
#ifdef X0X_WEB
    web_seq_transport(0, 0);
#endif
#ifdef X0X_EUCLIDEAN_LIVE
    euclidean_live_transport(0,0);
#endif
    for (b = 0; b < NBASS; b++)
        bass_release(s, b, o);
    if (o->brk_stop)
        o->brk_stop(o->ctx);
    for (t = 0; t < NTRACKS; t++)
        s->t[t].to_next = rate_idle(s,t<NKIT?t*11:t+20);
    s->out_stop_pending=(uint8_t)(!retired && clock_output(s) && s->midi_ready);
}

static __attribute__((noinline)) void poly_musical_tick(seq_t *s)
{
    volatile arrangement_runtime_t *a=&s->arrangement;uint32_t changed;int t;
    if(!s->playing)return;
    if(!(a->clock_started&1u)){a->clock_started|=1u;return;}
    if(++a->tick<96)return;
    a->tick=0;poly_mode_boundary(s);rate_bar(s);changed=bar_end(s,0);
    for(t=0;t<NTRACKS;t++)if(changed&(1u<<t)){
        seq_track_t *tr=&s->t[t];tr->started=0;tr->bars=0;tr->variation_step=tr->variation_cycle=0;tr->pp_dir=1;
        latch_rate(s,t<NKIT?t*11:t+20,part_rate(s,t));if(!expanded(s))tr->ext_ticks=(uint8_t)(TICKS_PER_STEP[part_rate(s,t)]-1);
        tr->to_next=s->ext?rate_idle(s,t<NKIT?t*11:t+20):0;if(t<NKIT)row_reset(s,t,1);
    }
}

#ifdef X0X_CLOCK_ADMISSION_WINDOW
/* An interval can lie outside the nominal domain because of edge jitter.
 * Compare256 measured intervals with the unchanged Q8 one-sample tolerance:
 * bounded phase jitter of120 samples changes that mean by less than one sample.
 * The prediction used by the long-rate timer is bounded independently. */
static __attribute__((noinline)) int admission_bad(seq_t *s){
 uint32_t hz=timing_rate_get(),low=hz*60u*256u/(300u*24u),high=hz*60u*256u/(20u*24u);
 if(!s->ext_since)return 0; /* reference edge, no measured interval */
 if(s->ext_since>=hz || s->ext_since*256u>high*2u)return 1;
 s->admission_frames+=s->ext_since;
 if(++s->admission_ticks==0){uint32_t q=s->admission_frames;s->admission_frames=0;return q<low-256u || q>high+256u;}
 return 0;
}
#endif

/* external clock ticks: arm the steps they complete */
static __attribute__((noinline)) void ext_ticks(seq_t *s, int arrangement,const seq_sink_t *o)
{
    int t;
    uint32_t n = s->ext_pending;
    int late=s->lane_sound && n>1;
#ifdef X0X_CLOCK_EFFECTS_STABILITY
    int effects_measured=n==1;
#ifndef X0X_RX_TIMESTAMP_INTEGRATION
    if(!effects_measured)EFFECTS_CLOCK_RESET(s); /* unmeasured legacy batch */
#endif
#endif
    s->ext_pending = 0;
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    uint32_t stamp_frames[STAMP_BATCH_MAX],stamp_age=0;unsigned stamp_index=0;
    int stamped=seq_stamp_claim(s,n,stamp_frames,&stamp_age);
#ifdef X0X_CLOCK_EFFECTS_STABILITY
    if(expanded(s)&&stamped==1)effects_measured=1;
    if(!effects_measured)EFFECTS_CLOCK_RESET(s);
#endif
    if(expanded(s)&&(stamped<0||(n>1&&stamped!=1))){
#else
    if(expanded(s)&&n>1){
#endif
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
seq_retirement_note(s,stamped<0?2u:1u,n);
#else
seq_retirement_note(s,1,n);
#endif
clock_cutoff(s,o);do_stop(s,o,arrangement && arrangement_active(s));seq_transport_retire(s);s->clock.state=CLOCK_LOST;s->ext_period=0;s->ext_since=0;return;}
    for (; n; n--) {
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
        if(expanded(s)&&stamped==1)s->ext_since=stamp_frames[stamp_index++];
#endif
#ifdef X0X_CLOCK_ADMISSION_WINDOW
        if(expanded(s)&&admission_bad(s)){
#ifdef X0X_FIRST_REJECT_DETAIL
         if(!seq_retirement_diagnostic[0])seq_first_reject_detail[8]&=~FR_VALID;
#endif
         seq_retirement_note(s,2,n);clock_cutoff(s,o);do_stop(s,o,arrangement && arrangement_active(s));seq_transport_retire(s);s->clock.state=CLOCK_LOST;s->ext_period=0;s->ext_since=0;return;}
#endif
        if (s->ext_since > 0 && s->ext_since < timing_rate_get()) {  /* tempo: smoothed tick period */
            uint32_t q = s->ext_since << 8;
            s->ext_period = s->ext_period ? s->ext_period - (s->ext_period >> 3) + (q >> 3) : q;
            s->ext_bpm = (float)timing_rate_get() * 60.0f * 256.0f / (24.0f * (float)s->ext_period);
        }
        /* Expanded interpolation supports the explicit20..300 BPM domain.
         * A single late/too-fast measured period must not wrap a long interval. */
#ifndef X0X_CLOCK_ADMISSION_WINDOW
        if(expanded(s) && s->ext_period && (s->ext_period<(timing_rate_get()*60u*256u)/(300u*24u)-256u || s->ext_period>(timing_rate_get()*60u*256u)/(20u*24u)+256u)){clock_cutoff(s,o);do_stop(s,o,arrangement && arrangement_active(s));seq_transport_retire(s);s->clock.state=CLOCK_LOST;s->ext_period=0;s->ext_since=0;return;}
#endif
#ifdef X0X_CLOCK_EFFECTS_STABILITY
        if(effects_measured)EFFECTS_CLOCK_TICK(s);
#endif
        s->ext_since = 0;
        if(clock_role(s)==CLOCK_FOLLOW)s->clk_to_next=(timing_rate_get()/2u+1u)<<8;
        clock_tick(s);
        if (!s->playing)
            continue;
        CUE_CLOCK(s);
#if defined(X0X_WEB) && defined(X0X_BROWSER_COMPOSITION_TRANSACTIONS)
        web_composition_pulse();
#endif
        /* Musical block changes precede track arming on the same incoming clock. */
        if (arrangement) arrangement_tick(s);else if(s->lane_sound)poly_musical_tick(s);
#ifdef X0X_EUCLIDEAN_LIVE
        euclidean_live_pulse(s->clock.tick_lo,s->clock.tick_hi,1);
#endif
        if(expanded(s)){
            for(t=0;t<NTRACKS;t++)if(rate_remaining(s,t<NKIT?t*11:t+20,s->t[t].to_next)==UINT64_MAX)s->t[t].to_next=rate_store(s,t<NKIT?t*11:t+20,0);
            if(s->lane_enabled)for(t=0;t<20;t++)if(rate_remaining(s,(t/10)*11+t%10+1,s->lane[t].to_next)==UINT64_MAX)s->lane[t].to_next=rate_store(s,(t/10)*11+t%10+1,0);
            continue;
        }
        if(s->lane_enabled) { int lane;
            for(lane=0;lane<22;lane++)if(lane%11) {
                seq_lane_clock_t *c=&s->lane[(lane/11)*10+lane%11-1];
                int rate=latched_rate(s,lane),tps=TICKS_PER_STEP[rate];
                if(++c->ext_ticks>=tps){int len=seq_lane_length(s,lane),np=c->pos==255?0:c->pos+1>=len?0:c->pos+1;
                    uint32_t L=s->ext_period?s->ext_period*(uint32_t)tps:seq_step_q8(s,rate);
                    c->ext_ticks=0;c->to_next=late?0:(np&1)?swing_q8(s,rate,L):0;}
            }
        }
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            int rate = s->lane_sound?latched_rate(s,t<NKIT?t*11:t+20):part_rate(s,t), tps = TICKS_PER_STEP[rate];
            if (++tr->ext_ticks < tps)
                continue;
            tr->ext_ticks = 0;
            {
                int np = tr->started ? next_pos(s, t, tr->pos, 0) : 0;
                uint32_t L = s->ext_period ? s->ext_period * (uint32_t)tps : seq_step_q8(s, rate);
                tr->to_next = late?0:(np & 1) ? swing_q8(s, rate, L) : 0;
            }
        }
        /* Queued clock ticks have no sample timestamps. Preserve every logical
         * event in clock order; overdue swing is collapsed rather than replayed
         * as fabricated historical audio. A single fresh tick retains swing. */
        if(s->lane_sound)for(t=0;t<NTRACKS;t++){
            if(s->t[t].to_next<256u)(void)fire_step(s,t,o,arrangement);
            if(s->lane_enabled && t<NKIT){int v;for(v=1;v<NDRUM;v++)if(s->lane[t*10+v-1].to_next<256u)row_fire(s,t*11+v,o);}
        }
    }
#ifdef X0X_RX_TIMESTAMP_INTEGRATION
    if(expanded(s)&&stamped==1){s->ext_since=stamp_age;s->clock.age=stamp_age;}
#endif
}

static __attribute__((noinline)) int clock_prepare(seq_t *s,uint32_t k,const seq_sink_t *o)
{
    s->ext_since = UINT32_MAX-s->ext_since<k?UINT32_MAX:s->ext_since+k;
    if(s->clock.flags&CLOCK_TICK_VALID)s->clock.age=UINT32_MAX-s->clock.age<k?UINT32_MAX:s->clock.age+k;
    if(s->clock.flags&CLOCK_RETIRED){
        s->clock.flags&=(uint8_t)~CLOCK_RETIRED;s->clock.pending=0;clock_generation(s);s->clock.flags=(uint8_t)((s->clock.flags&~CLOCK_CONFIG_APPLIED)|CLOCK_INVALIDATED);
        clock_cutoff(s,o);
        if(clock_role(s)!=CLOCK_LEGACY){s->req_stop=1;s->out_stop_pending=2;s->clock.state=CLOCK_LOST;}
    }
    if (s->transport_hold) { /* stopped: retain elapsed clock time, discard pre-start clock ticks */
        CUE_CLEAR(s);EFFECTS_CLOCK_RESET(s); /* held clocks are not timestamped measurements */
        s->ext_pending = 0; /* Start/Continue/Stop requests remain pending until release */
        return 0;
    }
    if (s->ext_pending) {
#ifdef X0X_CLOCK_ADMISSION_REFERENCE
        /* The first received edge is a reference, not an interval measured
         * from arbitrary idle or an internal MIDI-clock tick. Existing explicit
         * external interval witnesses and their range checks remain intact. */
        if(!s->ext || (clock_role(s)==CLOCK_FOLLOW && !(s->clock.flags&CLOCK_TICK_VALID)))s->ext_since=0;
#endif
        s->ext = 1;
    }
    else if(clock_role(s)==CLOCK_FOLLOW && s->clock.state==CLOCK_RUNNING && s->ext_since>timing_rate_get()/2u){
        seq_retirement_note(s,3,0);s->clock.state=CLOCK_LOST;s->clock.flags=(uint8_t)((s->clock.flags&~CLOCK_CONFIG_APPLIED)|CLOCK_INVALIDATED);clock_generation(s);clock_cutoff(s,o);seq_stop(s);
    }
    /* External Follow never uses the internal pulse countdown. Cache its
     * exact loss event here without reducing the independent tick/age status. */
    if(clock_role(s)==CLOCK_FOLLOW)s->clk_to_next=(s->ext_since>timing_rate_get()/2u?1u:timing_rate_get()/2u+1u-s->ext_since)<<8;
    return 1;
}

/* One shared transport/mode cleanup path. Outlining prevents both legacy and
 * arrangement advance entrypoints from cloning the same ownership protocol. */
static __attribute__((noinline)) void clock_transport(seq_t *s,const seq_sink_t *o,int arrangement)
{
    if (s->req_stop) {
        if(s->transport_epoch!=UINT32_MAX)s->transport_epoch++;
        if(s->stop_epoch!=UINT32_MAX)s->stop_epoch++;
        __asm__ volatile("" ::: "memory");
        s->req_stop = 0;
        /* Request-time Stop clears older run intents. A subsequent run survives. */
        do_stop(s, o, arrangement && arrangement_active(s));
    }
    if(s->out_stop_pending){
        if(!clock_output(s) || !s->midi_ready)s->out_stop_pending=0;
        else if(midi_try(o,0xFC,0,0))s->out_stop_pending=0;
    }
    /* Retain stopped position under backpressure. Cleanup ownership must be
     * accepted before a new FA/FB; otherwise a later Off could kill a new On. */
    /* A mode transition owns this stopped boundary. Discard late main run
     * publication before the old role can enqueue FA/FB, including a request
     * whose producer checked pending before the audio IRQ staged the mode. */
    if(s->clock.pending)s->req_start=s->req_cont=0;
    int transport_ready=!s->out_stop_pending;
    if(transport_ready && !s->clock.pending && (s->req_start || s->req_cont)){
        int b;seq_midi_prepare(s,s->midi_ready,o);
        if(s->pad_channel_out!=255)transport_ready=0;
        for(b=0;b<NBASS;b++)if(s->bass_notes_out[b]!=255)transport_ready=0;
        if(transport_ready && clock_output(s) && s->midi_ready)transport_ready=midi_try(o,s->req_start?0xFA:0xFB,0,0);
    }
    if(s->clock.pending && transport_ready){
        int b;seq_midi_prepare(s,s->midi_ready,o);
        if(s->pad_channel_out!=255)transport_ready=0;
        for(b=0;b<NBASS;b++)if(s->bass_notes_out[b]!=255)transport_ready=0;
        if(transport_ready){
            s->clock.role_source=(uint8_t)(s->clock.pending-1u);
#ifdef X0X_FOLLOW_CONTROL
            if(clock_role(s)!=CLOCK_STANDALONE)s->clock_input_off=0;
#endif
            if(clock_role(s)==CLOCK_FOLLOW){seq_retirement_diagnostic[0]=0;
#ifdef X0X_FIRST_REJECT_DETAIL
            seq_first_reject_detail[0]=seq_first_reject_detail[8]=0;
#endif
            }clock_generation(s);
            s->clock.flags=(uint8_t)((s->clock.flags&~(CLOCK_TICK_VALID|CLOCK_INVALIDATED))|CLOCK_CONFIG_APPLIED);s->clock.age=UINT32_MAX;
            s->clock.state=clock_role(s)==CLOCK_FOLLOW?CLOCK_WAITING:CLOCK_STOPPED;
            s->ext=(uint8_t)(clock_role(s)==CLOCK_FOLLOW);s->ext_since=0;s->ext_period=0;
            /* The exact cutoff is the new role's ingress generation boundary.
             * Retire RT received while cleanup was blocked, including packets
             * main has not reviewed yet; new producer packets after this cutoff
             * belong to the already-published role/generation. */
            clock_cutoff(s,o);s->clock.pending=0;
            s->req_start=s->req_cont=0;
        }
    }
    if (s->req_start && transport_ready && !s->clock.pending) {
        if(s->transport_epoch!=UINT32_MAX)s->transport_epoch++;
        s->req_start = 0;
        do_start(s, 1, o, arrangement && arrangement_active(s));
    }
    if (s->req_cont && transport_ready && !s->clock.pending) {
        if(s->transport_epoch!=UINT32_MAX)s->transport_epoch++;
        s->req_cont = 0;
        do_start(s, 0, o, arrangement && arrangement_active(s));
    }
}

static inline __attribute__((always_inline)) uint32_t until_event_common(seq_t *s, uint32_t n, int arrangement,int poly)
{
    uint32_t m = n, e, role;
    uint64_t remaining;
    int rf=poly && expanded(s);
    int t;
    if (!s->playing)
        return n;
    role=clock_role(s);
    if (s->ext && (arrangement || poly) && role!=CLOCK_FOLLOW) {
        e = s->ext_since > timing_rate_get() / 2u ? 1u : timing_rate_get() / 2u + 1u - s->ext_since;
        if (e < m) m = e;
    }
    for (t = 0; t < NTRACKS; t++) {
        uint32_t unit=rf?rate_unit(s,t<NKIT?t*11:t+20):256u;
        remaining=rf?rate_remaining(s,t<NKIT?t*11:t+20,s->t[t].to_next):s->t[t].to_next;
        if (!(rf&&CUE_WAIT(s,t<NKIT?t*11:t+20)) && remaining!=(rf?UINT64_MAX:NEVER) && remaining/unit<m)m=(uint32_t)(remaining/unit);
        if(s->t[t].to_off && (e=s->t[t].to_off>>8)<m)m=e;
    }
    if(poly && s->lane_enabled)for(t=0;t<20;t++){
        int lane=(t/10)*11+t%10+1;uint32_t unit=rf?rate_unit(s,lane):256u;
        remaining=rf?rate_remaining(s,lane,s->lane[t].to_next):s->lane[t].to_next;
        if(!(rf&&CUE_WAIT(s,lane)) && remaining!=(rf?UINT64_MAX:NEVER) && remaining/unit<m)m=(uint32_t)(remaining/unit);
    }
    if ((!s->ext || role==CLOCK_FOLLOW) && (role || s->send_clock || WEB_CLOCK || arrangement || poly) && (e = s->clk_to_next >> 8) < m)
        m = e;
    return m ? m : 1;
}

static __attribute__((noinline)) void advance_common(seq_t *s, uint32_t k, const seq_sink_t *o, int arrangement,int poly)
{
    int t, guard, clock_rebased = 0,rf=poly && expanded(s);
    uint32_t dq = k << 8;
    if(!clock_prepare(s,k,o))return;
    if(!s->ext_pending && clock_role(s)==CLOCK_LEGACY && s->ext && s->ext_since > timing_rate_get() / 2u) {    /* clock gone for 0.5 s: back to internal */
        s->ext = 0;CUE_CLEAR(s);EFFECTS_CLOCK_RESET(s);
        if (arrangement || poly) {
            s->clk_to_next = seq_step_q8(s,RATE_16) / 6u; /* resume next tick, without duplicating the last one */
            clock_rebased = 1;
        }
        for (t = 0; t < NTRACKS; t++)
            if (s->playing && (rf?rate_remaining(s,t<NKIT?t*11:t+20,s->t[t].to_next)==UINT64_MAX:s->t[t].to_next==NEVER))
                s->t[t].to_next = poly && !rf ? seq_step_q8(s,latched_rate(s,t<NKIT?t*11:t+20))/TICKS_PER_STEP[latched_rate(s,t<NKIT?t*11:t+20)] * (TICKS_PER_STEP[latched_rate(s,t<NKIT?t*11:t+20)]-s->t[t].ext_ticks) : (rf?rate_store(s,t<NKIT?t*11:t+20,0):0);
        if(poly && !rf && s->lane_enabled)for(t=0;t<20;t++)if(s->playing && s->lane[t].to_next==NEVER){int lane=(t/10)*11+t%10+1,rate=latched_rate(s,lane);s->lane[t].to_next=seq_step_q8(s,rate)/TICKS_PER_STEP[rate]*(TICKS_PER_STEP[rate]-s->lane[t].ext_ticks);}
    }
    clock_transport(s,o,arrangement);
    if (s->ext_pending)
        ext_ticks(s, arrangement,o);
    if (!s->playing) {
#ifdef X0X_AUTO_BREAK_MIDI
        s->auto_midi_mask=0;
#endif
        seq_midi_prepare(s,s->midi_ready,o);
        if (!s->ext)
            s->clk_to_next = 0;
        for (t = 0; t < NTRACKS; t++)                /* stopped: a cue takes effect at once */
            if (s->pcue[t] < NPAT) {
                #ifdef X0X_INPUT_EVENT_DELIVERY
                if(s->ppat[t]!=s->pcue[t])INPUT_PATTERN_RETIRE(s);
                #endif
                s->ppat[t] = s->pcue[t];
                s->pcue[t] = 0xFF;
            }
        return;
    }
    for (t = 0; t < NTRACKS; t++) {                 /* move time */
        seq_track_t *tr = &s->t[t];
        uint32_t unit=rf?rate_unit(s,t<NKIT?t*11:t+20):256u;
        uint64_t left=rf?rate_remaining(s,t<NKIT?t*11:t+20,tr->to_next):tr->to_next;
        if(left!=(rf?UINT64_MAX:NEVER)){left=left>(uint64_t)k*unit?left-(uint64_t)k*unit:0;tr->to_next=rf?rate_store(s,t<NKIT?t*11:t+20,left):(uint32_t)left;}
        if (tr->to_off)
            tr->to_off = tr->to_off > dq ? tr->to_off - dq : 1;   /* 1: due, still "set" */
    }
    if(poly && s->lane_enabled)for(t=0;t<20;t++){int lane=(t/10)*11+t%10+1;seq_lane_clock_t *c=&s->lane[t];uint32_t unit=rf?rate_unit(s,lane):256u;uint64_t left=rf?rate_remaining(s,lane,c->to_next):c->to_next;if(left!=(rf?UINT64_MAX:NEVER)){left=left>(uint64_t)k*unit?left-(uint64_t)k*unit:0;c->to_next=rf?rate_store(s,lane,left):(uint32_t)left;}}
    if (!clock_rebased && !s->ext && (clock_schedule(s) || WEB_CLOCK || arrangement || poly))
        s->clk_to_next = s->clk_to_next > dq ? s->clk_to_next - dq : 0;
#if defined(X0X_WEB) && defined(X0X_BROWSER_COMPOSITION_TRANSACTIONS)
    if(!s->ext && s->clk_to_next<256u)web_composition_pulse();
#endif
#ifdef X0X_AUTO_BREAK_MIDI
    s->auto_midi_mask=o->auto_midi_mask?o->auto_midi_mask(o->ctx,!s->ext&&(clock_schedule(s)||WEB_CLOCK||arrangement||poly)&&s->clk_to_next<256u):0;
    for(int b=0;b<NBASS;b++)if(s->auto_midi_mask&(UINT32_C(1)<<(22+b)))(void)bass_midi_off(s,b,o);
#endif
    if(!s->ext && poly && !arrangement && s->clk_to_next<256u)poly_musical_tick(s);
    if (!s->ext && arrangement && s->clk_to_next < 256u)
        arrangement_tick(s); /* before any same-sample notes/steps */
#ifdef X0X_EUCLIDEAN_LIVE
    if(!clock_rebased&&!s->ext&&(clock_schedule(s)||WEB_CLOCK||arrangement||poly)&&s->clk_to_next<256u)euclidean_live_pulse(s->clock.tick_lo,s->clock.tick_hi,0);
#endif
    /* fire what is due; the drum part first, since its wrap may switch the pattern */
    for (guard = 0; guard < 8; guard++) {
        int fired = 0;
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            if (tr->to_off && tr->to_off < 256u) {    /* gate falls (before a new step at the same time) */
                bass_release(s, t - TRK_BASS0, o);
                fired = 1;
            }
            if (!(rf&&CUE_WAIT(s,t<NKIT?t*11:t+20)) && (rf?rate_remaining(s,t<NKIT?t*11:t+20,tr->to_next):tr->to_next) < (rf?rate_unit(s,t<NKIT?t*11:t+20):256u)) {
                uint32_t ch = fire_step(s, t, o, arrangement);
                if (ch)
                    restart(s, ch);                   /* a part's new pattern starts on step 1 */
                fired = 1;
            }
            if(poly && s->lane_enabled && t<NKIT){int v;for(v=1;v<NDRUM;v++)if(!(rf&&CUE_WAIT(s,t*11+v)) && (rf?rate_remaining(s,t*11+v,s->lane[t*10+v-1].to_next):s->lane[t*10+v-1].to_next)<(rf?rate_unit(s,t*11+v):256u)){row_fire(s,t*11+v,o);fired=1;}}
        }
        if (!fired)
            break;
    }
    if (arrangement) for(t=0;t<NBASS;t++)bass_retune_held(s,t,o);
    seq_midi_sync(s,s->midi_ready,o); /* retry only FINAL played pitches, after boundary/NOTE/TIE */
    if (!s->ext && (clock_schedule(s) || WEB_CLOCK || arrangement || poly) && s->clk_to_next < 256u) {
        uint32_t period = seq_step_q8(s, RATE_16) / 6u;
        clock_tick(s);
        if (clock_output(s)) midi(o, 0xF8, 0, 0);
#ifdef X0X_WEB
        web_seq_tick(period);
#endif
        s->clk_to_next += period;           /* 24 ppqn */
    }
}

#ifdef X0X_SEQUENCER_SIZE
/* Fixed five-track legacy path: same Q8 minimum as common(0,0), kept explicit
 * so the size profile cannot turn the qualified zero-loop entry into a loop. */
typedef char legacy_event_five_tracks[(NTRACKS==5)?1:-1];
uint32_t seq_until_event(seq_t *s,uint32_t n){
 if(!s->playing)return n;
 uint32_t m=n,e,role=clock_role(s);
#define EVENT_TRACK(i) do{if(s->t[i].to_next!=UINT32_MAX && (e=s->t[i].to_next>>8)<m)m=e;if(s->t[i].to_off && (e=s->t[i].to_off>>8)<m)m=e;}while(0)
 EVENT_TRACK(0);EVENT_TRACK(1);EVENT_TRACK(2);EVENT_TRACK(3);EVENT_TRACK(4);
#undef EVENT_TRACK
 if((!s->ext || role==CLOCK_FOLLOW) && (role || s->send_clock || WEB_CLOCK) && (e=s->clk_to_next>>8)<m)m=e;
 return m?m:1;
}
#else
uint32_t seq_until_event(seq_t *s, uint32_t n) { return until_event_common(s,n,0,0); }
#endif
uint32_t seq_until_event_arrangement(seq_t *s, uint32_t n) {
    if (s->pattern_preview && !s->song_audition && !s->lane_sound) return seq_until_event(s,n);
    return until_event_common(s,n,1,s->lane_sound!=0);
}
void seq_advance(seq_t *s, uint32_t k, const seq_sink_t *o) { advance_common(s,k,o,0,0); }
void seq_advance_arrangement(seq_t *s, uint32_t k, const seq_sink_t *o) {
    advance_common(s,k,o,!s->pattern_preview || s->song_audition,s->lane_sound!=0);
}

/* A main producer may be interrupted after capturing its intent. Retirement
 * and completed role changes advance generation even when pending is clear.
 * Validate that capture and publish all request flags under the same guard. */
static __attribute__((noinline)) void run_request(seq_t *s,int from_top,int pattern_preview)
{
    uint32_t generation,saved=plat_control_enter();
    unsigned retired=s->clock.flags&CLOCK_RETIRED;
    generation=s->clock.generation;
    plat_control_leave(saved);
    RUN_REQUEST_BOUNDARY(s);
    saved=plat_control_enter();
    if(!s->clock.pending && retired==(s->clock.flags&CLOCK_RETIRED) &&
       generation!=UINT32_MAX && generation==s->clock.generation &&
       (pattern_preview || !seq_arrangement_empty(s))){
        if(from_top){
            if(s->playing)s->req_stop=1;
            s->pattern_preview=(uint8_t)pattern_preview;
            if(pattern_preview)s->song_on=s->song_rec=0;
            s->req_cont=0;s->req_start=1;
        }
        else if(!s->playing || s->req_stop){s->req_start=0;s->req_cont=1;}
    }
    plat_control_leave(saved);
}
void seq_start(seq_t *s) {run_request(s,1,0);}
void seq_start_pattern(seq_t *s) {run_request(s,1,1);}
void seq_transport_retire(seq_t *s){seq_transport_retire_cause(s,7); }
void seq_transport_retire_cause(seq_t *s,unsigned reason) {seq_retirement_note(s,reason,s->ext_pending);s->clock.flags|=CLOCK_RETIRED;s->out_stop_pending=s->req_stop?2:0;s->req_start=s->req_cont=0;}
void seq_stop(seq_t *s) {s->out_stop_pending&=1u;s->req_start=s->req_cont=0;s->req_stop = 1;}
void seq_continue(seq_t *s) {run_request(s,0,s->pattern_preview);}
void seq_ext_clock(seq_t *s) { s->ext_pending++; }
void seq_cue(seq_t *s, int p)
{
    int t;
    if (p >= 0 && p < NPAT)
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = (uint8_t)p;
}
void seq_cue_part(seq_t *s, int t, int p)
{
    if (t >= 0 && t < NTRACKS && p >= 0 && p < NPAT)
        s->pcue[t] = (uint8_t)p;
}
int seq_cue_of(const seq_t *s, int t) { return s->pcue[t] < NPAT ? s->pcue[t] : -1; }
int seq_next_step(seq_t *s, int t, int p) { return next_pos(s, t, p, 0); }
void seq_chain(seq_t *s, int a, int b)
{
    s->chain_a = (uint8_t)a;
    s->chain_b = (uint8_t)b;
}

/* Initialized lane storage shares the arrangement-capable transport loop.
 * The raw legacy specialization remains constant0 and unchanged in behavior;
 * arrangement_tick selects chord arrangement versus plain96-tick progression. */
uint32_t seq_until_event_poly(seq_t *s,uint32_t n) {return seq_until_event_arrangement(s,n);}
void seq_advance_poly(seq_t *s,uint32_t k,const seq_sink_t *o) {seq_advance_arrangement(s,k,o);}
