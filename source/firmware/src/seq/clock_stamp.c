#include "clock_stamp.h"
/* All timestamps use one local 24 MHz counter. The smoothed reference also
 * keeps one short measurement from reducing the freshness window. */
#define STAMP_MIN_PERIOD 200000u /* 300 BPM at 24 PPQN */
#define STAMP_MAX_PERIOD 3000000u /* 20 BPM at 24 PPQN */
#define STAMP_WITNESS_LIMIT 12000000u /* 0.5 seconds */
enum { STAMP_CONFIRM_HALF = 2 };
/* Unsigned subtraction also rejects values below the lower bound. */
static inline int between(uint32_t value,uint32_t lower,uint32_t upper){
 return value-lower<=upper-lower;
}
/* At startup a long USB service gap and the following short gap can
 * look like a doubled seed. A third fresh clock near their mean resolves
 * that ambiguity. Do not extend this recovery to steady playback. */
static uint32_t startup_balanced_reference(uint32_t seed,uint32_t short_gap,
                                            uint32_t delta,uint32_t age){
 uint32_t mean=(seed+short_gap)>>1;
 uint32_t tolerance=mean>>3;
 /* Measure the imbalance in the observed seed/correction pair.
  * The third clock independently confirms their mean below. */
 if(seed<mean+(mean>>2)||seed>delta+(delta>>1)||
    !between(short_gap,delta>>1,delta-(delta>>2))||
    !between(delta,mean-tolerance,mean+tolerance)||age>delta)
  return 0;
 return mean;
}

static int balanced_late_edge(uint32_t prior,uint32_t short_gap,uint32_t late_gap,
                              uint32_t age,unsigned single){
 /* Use the reference before the short edge pulled the estimate down.
  * A missing tick near 2 periods is still outside the single-edge limit. */
 if(!prior||short_gap>prior-(prior>>3))return 0;
 uint32_t sum=short_gap+late_gap;
 uint32_t limit=prior+(prior>>1)+(prior>>3);
 if(late_gap>limit){
  /* A fresh singleton may use the measured short gap already admitted
   * before it. Both the lead and the total span must stay bounded. */
  return single&&age<=(prior>>2)&&late_gap<=limit+(prior>>4)&&late_gap<=STAMP_MAX_PERIOD&&
         short_gap-(prior>>1)<=(prior>>3)&&
         sum<=2u*prior+(prior>>2);
 }
 /* Bound the average across the original pair to 7/6 of the prior period.
  * The preceding-short and single-edge bounds still apply independently. */
 return between(sum,2u*prior-(prior>>2),2u*prior+prior/3u);
}
static int bounded_middle_short(uint32_t prior,uint32_t period,uint32_t before,uint32_t short_gap,
                                uint32_t after,uint32_t following_age){
 uint32_t short_floor=(period>>1)-(period>>5);
 if(!between(after,prior-(prior>>2),prior+(prior>>2))||
    before+short_gap+after<2u*prior+(prior>>1))return 0;
 if(short_gap>=short_floor)return 1;
 /* A fresh following clock confirms the phase for a narrowly shorter
  * interior gap when both surrounding intervals are more tightly bounded. */
 return short_gap>=short_floor-(period>>9)&&before<=prior+(prior>>3)+(prior>>5)&&
        between(after,prior-(prior>>3),prior+(prior>>3))&&
        following_age<=period-(period>>2);
}
static __attribute__((noinline)) int bounded_terminal_short(uint32_t prior,uint32_t period,uint32_t before,uint32_t delta,
                                  uint32_t age,uint32_t preceding,unsigned needs_short,unsigned two_clock){
 uint32_t span=before+delta;
 uint32_t short_floor=(period>>1)-(period>>5);
 if(before>prior+(prior>>1)){
  /* The leading gap must already have passed the balanced late-edge
   * check. The terminal clock still needs a fresh, near-two-period pair. */
  if(needs_short||age>period-(period>>2)||span-2u*prior>(prior>>3)+(prior>>4))return 0;
  uint32_t lead_limit=prior+(prior>>1)+(prior>>3)+(prior>>4);
  if(before<=lead_limit&&delta>=short_floor-(period>>7))return 1;
  /* A short predecessor and a fresh second edge can confirm a slightly
   * longer lead. The complete pair must stay close to its existing span ceiling. */
  return two_clock&&before-lead_limit-1u<(prior>>7)&&
         between(preceding,(prior>>1)+(prior>>3),prior-(prior>>2))&&
         delta>=short_floor-(period>>5)&&age<=(period>>1)+(period>>3)+(period>>4)&&
         span>=2u*prior+(prior>>3);
 }
 if(span>2u*prior)return 0;
 unsigned modest_lead=before<=prior+(prior>>3)+(prior>>5);
 /* Delayed service can leave both clocks queued. Only the ordinary
  * short floor and a modest lead qualify for the extra quarter period. */
 if(delta>=short_floor&&span>=prior+(prior>>1)+(prior>>3))
  return age<=period||(two_clock&&modest_lead&&age<=period+(period>>2));
 /* A less stretched first gap can support a slightly shorter pair only
  * while the newest edge is well inside its usual freshness deadline. */
 if(age>period-(period>>2)||delta<short_floor-(period>>7)||
    span<prior+(prior>>1)+prior/10u)return 0;
 if(modest_lead)return 1;
 /* A slightly longer lead needs a fresher terminal edge and a narrower
  * combined span, with both clocks present in the same two-edge drain. */
 uint32_t age_limit=(period>>1)+(period>>3)+(period>>4);
 /* The smaller stretch can tolerate a slightly later drain without
  * relaxing the freshness limit at the upper end of the lead range. */
 if(before<=prior+prior/6u)age_limit+=period>>6;
 if(!two_clock||!between(span,prior+(prior>>1)+(prior>>3),prior+(prior>>1)+(prior>>2)))return 0;
 if(before<=prior+prior*17u/100u)return age<=age_limit;
 /* Require a longer combined span before widening the lead bound. */
 return age<=age_limit&&before<=prior+prior/5u&&span>=prior+(prior>>1)+prior*3u/20u;
}
static int confirmed_terminal_near_half(uint32_t prior,uint32_t period,uint32_t before,
                                        uint32_t delta,uint32_t age,uint32_t preceding){
 /* A nearly sufficient lead needs a fresh terminal edge, a stretched
  * committed predecessor, and bounded two- and three-gap spans. */
 uint32_t eighth=prior>>3;
 uint32_t sixteenth=prior>>4;
 uint32_t pair=before+delta;
 uint32_t pair_center=prior+(prior>>1);
 uint32_t triple_center=2u*prior+(prior>>1);
 uint32_t short_floor=(period>>1)-(period>>5);
 uint32_t triple=preceding+pair;
 /* A less stretched predecessor can corroborate a compressed pair
  * when the lead and both measured spans remain in narrow windows. */
 uint32_t thirtysecond=prior>>5;
 uint32_t sixtyfourth=prior>>6;
 if(between(preceding,prior+thirtysecond+sixtyfourth,prior+sixteenth-1u)&&
    between(before,prior+eighth+thirtysecond,prior+eighth+thirtysecond+sixtyfourth)&&
    delta>=short_floor-(period>>6)&&age<=(period>>1)+(period>>3)+(period>>4)&&
    between(pair,pair_center+eighth-sixtyfourth,pair_center+eighth+sixtyfourth)&&
    between(triple,triple_center+eighth+thirtysecond,
                   triple_center+eighth+sixteenth+sixtyfourth))
  return 1;
 if(!between(preceding,prior+sixteenth,prior+eighth))return 0;
 if(before<=prior+eighth)
  return delta>=short_floor&&age<=period-(period>>2)&&
         before>=prior+eighth-(prior>>6)&&
         between(pair,pair_center+sixteenth+(prior>>5),pair_center+eighth)&&
         between(triple,triple_center+eighth+sixteenth,triple_center+(prior>>2));
 /* A less stretched lead supports the same short floor only when the
  * newest edge is especially fresh and both spans corroborate the pair. */
 if(between(before,prior+eighth+sixteenth,prior+prior/5u)&&
    delta>=short_floor-(period>>6)&&age<=(period>>2)&&
    between(pair,pair_center+eighth+(prior>>5),pair_center+eighth+sixteenth)&&
    between(triple,triple_center+eighth+sixteenth+(prior>>5),
                   triple_center+(prior>>2)+(prior>>5)))
  return 1;
 /* A queued pair with a nearly half-period tail can use the extra
  * quarter-period deadline only when both spans corroborate the lead. */
 uint32_t lead_center=prior+(prior>>2);
 uint32_t pair_limit=pair_center+(prior>>2);
 uint32_t tolerance=prior>>6;
 if(between(before,lead_center-(prior>>5),lead_center)&&
    delta>=(period>>1)-(period>>7)&&age<=period+(period>>2)&&
    between(pair,pair_limit-tolerance,pair_limit+tolerance)&&
    between(triple,triple_center+(prior>>2)+eighth-(prior>>5),
                   triple_center+(prior>>2)+eighth+(prior>>5)))
  return 1;
 /* A lead near one and a quarter periods can support a shorter
  * terminal edge only with a fresher sample and longer measured spans. */
 uint32_t quarter=prior>>2;
 return between(before,prior+quarter,prior+quarter+(prior>>7))&&
        delta>=short_floor-(period>>6)&&age<=(period>>1)+(period>>3)+(period>>4)&&
        between(pair,pair_center+eighth+sixteenth+(prior>>5),pair_center+quarter)&&
        between(triple,triple_center+quarter+sixteenth,triple_center+quarter+eighth);
}
static int confirmed_short_middle(uint32_t prior,uint32_t period,uint32_t before,uint32_t middle,
                                  uint32_t after,uint32_t following_age,uint32_t preceding,
                                  unsigned needs_short){
 /* Every path needs a near-period confirming edge and a bounded drain span. */
 uint32_t span=before+middle+after;
 uint32_t short_floor=(period>>1)-(period>>5);
 uint32_t lead=prior+(prior>>3);
 uint32_t lead_floor=lead+(prior>>4);
 uint32_t span_floor=3u*prior-(prior>>2);
 if(before>prior+(prior>>2)||!between(after,prior-(prior>>3),lead)||
    span>3u*prior)return 0;
 if(before>=lead_floor&&span>=span_floor&&preceding<=prior-(prior>>2))
  return middle>=short_floor-(period>>6)&&following_age<=(period>>1)+(period>>3)+(period>>4);
 if(needs_short||!between(preceding,prior-(prior>>3),lead))return 0;
 if(before<lead_floor){
  /* A slightly shorter lead can be confirmed by two near-period
   * neighbors, with a narrow span below the usual three-clock window. */
  uint32_t window=prior>>5;
  /* A queued three-clock drain can tolerate a later confirming edge
   * if both neighboring intervals and both overall spans agree. */
  if(between(preceding,prior+(prior>>4)+window,lead)&&
     before>=lead_floor-(prior>>6)&&after>=prior+(prior>>4)&&
     middle>=short_floor-(period>>7)&&
     following_age<=(period>>1)+(period>>3)+(period>>4)&&
     between(span,span_floor,span_floor+window)&&
     between(preceding+span,4u*prior-(prior>>3)-window,4u*prior-(prior>>4)-window))
   return 1;
  /* The deeper tolerance requires a stretched predecessor and a smaller lead. */
  uint32_t tolerance=preceding>=prior+(prior>>4)+window&&before<=lead+window+(prior>>6)
                     ?(period>>8)+(period>>10):(period>>9);
  return middle>=short_floor-tolerance&&
         before>=lead+window&&span-(span_floor-window)<window&&
         following_age<=(period>>3)+(period>>5);
 }
 /* A compressed middle clock can be confirmed by a fresh, slightly
  * stretched successor and the committed predecessor. Keep both spans
  * bounded so the allowance remains specific to a witnessed drain. */
 uint32_t sixteenth=prior>>4;
 uint32_t window=prior>>5;
 if(between(preceding,prior+sixteenth+window,lead)&&
    between(before,lead_floor,lead_floor+(prior>>6))&&
    after>=prior+sixteenth&&middle>=short_floor-(period>>5)&&
    following_age<=(period>>3)+(period>>5)&&
    between(span,span_floor-window,span_floor)&&
    between(preceding+span,4u*prior-3u*sixteenth-window,4u*prior-(prior>>3)))
  return 1;
 /* A near-period predecessor is sufficient only for a marginally short
  * middle edge and a fresh final edge in a more tightly bounded drain. */
 /* Three witnessed edges can absorb a compressed middle interval
  * only inside the same bounded lead, span and final-edge freshness. */
 uint32_t confirmed_floor=short_floor-(period>>6)-(period>>8);
 return middle>=confirmed_floor&&span>=span_floor&&following_age<=(period>>3)&&
        span<=3u*prior-(prior>>3);
}
static int confirmed_late_middle(uint32_t prior,uint32_t period,uint32_t before,uint32_t middle,
                                 uint32_t after,uint32_t following_age){
 /* The preceding late clock must already have passed the independent
  * balance check. A fresh third clock confirms the extended short floor. */
 uint32_t span=before+middle;
 uint32_t short_floor=(period>>1)-(period>>5);
 uint32_t after_tolerance=(prior>>3)+(prior>>5);
 return before<=STAMP_MAX_PERIOD&&before<=prior+(prior>>1)+(prior>>3)+(prior>>4)&&
        middle>=short_floor-(period>>7)-(period>>9)&&
        span-2u*prior<=(prior>>3)+(prior>>4)&&
        between(after,prior-after_tolerance,prior+after_tolerance)&&
        following_age<=(period>>1);
}
static int confirmed_near_half_head(uint32_t prior,uint32_t period,uint32_t preceding,
                                    uint32_t delta,uint32_t following,uint32_t following_age){
 /* A slightly short head needs a stretched predecessor and a fresh,
  * near-period neighbor in the same two-edge drain. Check both spans. */
 uint32_t half=period>>1;
 uint32_t eighth=period>>3;
 uint32_t three_halves=period+half;
 return between(preceding,prior+(prior>>3),prior+(prior>>2))&&
        delta>=half-(period>>6)&&
        between(following,period-eighth,period+eighth)&&
        between(delta+following,three_halves,three_halves+eighth)&&
        between(preceding+delta+following,2u*period+half+eighth,3u*period-(period>>2))&&
        following_age<=(period>>2);
}

static int confirmed_short_head(uint32_t period,uint32_t preceding,uint32_t delta,
                                uint32_t following,uint32_t following_age){
 /* The accepted late interval and the short head must account for two
  * clocks. A fresh, near-period second edge confirms the current phase. */
 uint32_t balance=period>>4;
 uint32_t follow_tolerance=period>>3;
 return preceding>period+(period>>1)&&preceding<=period+(period>>1)+follow_tolerance&&
        delta>=(period>>1)-(period>>5)&&
        between(preceding+delta,2u*period-balance,2u*period+balance)&&
        between(following,period-follow_tolerance,period+follow_tolerance)&&
        following_age<=(period>>2);
}

static __attribute__((noinline)) int confirmed_late_pair(uint32_t prior,uint32_t period,
                                                          uint32_t raw,uint32_t lead,uint32_t tail,
                                                          uint32_t age){
 if(lead>STAMP_MAX_PERIOD||!between(tail,(period>>1)-(period>>5),period-(period>>3)))return 0;
 uint32_t span=lead+tail;
 uint32_t late_limit=period+(period>>1)+(period>>3);
 if(between(raw,prior>>1,(prior>>1)+(prior>>3)))
  return lead>late_limit+(period>>4)&&lead<=period+(period>>1)+(period>>2)&&
         age<=period-(period>>2)&&span-2u*prior<=(prior>>3);
 /* A stretched predecessor and long–short pair can still preserve
  * the observed phase when the compensating edge is especially fresh. */
 return between(raw,period+(period>>3),period+(period>>3)+(period>>5))&&
        lead<=late_limit&&tail<=(period>>1)+(period>>3)&&age<=(period>>2)&&
        between(span,2u*period+(period>>3),2u*period+(period>>3)+(period>>4));
}

#ifdef X0X_FIRST_REJECT_DETAIL
static __attribute__((noinline)) int stamp_reject(stamp_decision *o,unsigned code,unsigned index,uint32_t delta,uint32_t period,uint32_t age,uint32_t since){
 o->reject_index=index;o->reject_delta=delta;o->reject_period=period;o->reject_age=age;o->reject_since=since;return (int)code;
}
#define REJECT(code,index,delta,age) stamp_reject(out,code,index,delta,p,age,now-s->last)
#else
#define REJECT(code,index,delta,age) (code)
#endif
int clock_stamp_admit(stamp_state *s,const stamp_edge *e,unsigned n,uint32_t now,uint32_t route,unsigned running,stamp_decision *out){
 uint32_t last=s->last,p=s->period,raw=s->last_interval,previous=s->prior_period,age=0;
 uint32_t preceding_gap=0,half_seed=s->half_seed;
 unsigned acquiring=s->acquiring,needs_short=s->needs_short,confirmed_tail=0;
 unsigned startup_short=s->startup_short;
 out->logical_ticks=out->latest_age=out->latest_arrival=0;
 if(!running)return REJECT(STAMP_HOLD,255u,0u,0u);
 if(!n||n>STAMP_BATCH_MAX)return REJECT(STAMP_COUNT,255u,0u,0u);
 if(!route||route!=s->route)return REJECT(STAMP_CONTEXT,255u,0u,0u);
 if(p-STAMP_MIN_PERIOD>STAMP_MAX_PERIOD-STAMP_MIN_PERIOD||
    raw-STAMP_MIN_PERIOD>STAMP_MAX_PERIOD-STAMP_MIN_PERIOD)
  return REJECT(STAMP_REFERENCE,255u,0u,0u);
 if(now-last>STAMP_WITNESS_LIMIT)return REJECT(STAMP_STALE,255u,0u,0u);
 for(unsigned i=0;i<n;i++){
  if(e[i].generation!=s->generation||e[i].epoch!=s->epoch||e[i].source!=s->source)return REJECT(STAMP_CONTEXT,i,e[i].arrival-last,now-e[i].arrival);
  age=now-e[i].arrival;
  /* In a drain the earlier edges establish measured intervals.
   * Keep them within the witness window and apply the existing freshness
   * deadline to the newest edge, which anchors the resumed phase.
   * Modular subtraction also refuses timestamps in the future. */
  uint32_t freshness_period=raw>p?raw:p;
  uint32_t age_limit=(i+1==n||(n==2&&s->acquiring)||acquiring==STAMP_CONFIRM_HALF)?
     freshness_period*2u:STAMP_WITNESS_LIMIT;
  if(age>age_limit)return REJECT(STAMP_STALE,i,e[i].arrival-last,age);
  uint32_t delta=e[i].arrival-last;
  if(!delta)return REJECT(STAMP_AMBIGUOUS,i,delta,age); /* one transfer timestamp cannot prove two edges */
  /* A still-compressed confirmation must advance toward the provisional
   * period. A repeated short gap cannot confirm a half-period correction. */
  if(acquiring==STAMP_CONFIRM_HALF&&(delta>p+(p>>3)||
     (delta<p-(p>>3)&&(delta<p-(p>>2)||delta<=raw+(p>>4)))))
   return REJECT(STAMP_INTERVAL,i,delta,age);
  /* On the first correction only, an interval near half of the startup
   * period can establish the reference on either side of the half boundary. */
  uint32_t half=p/2u;
  unsigned confirm_next=0;
  /* The confirming edge may share the two-edge startup drain with
   * the correction. All earlier per-edge checks still apply to both. */
  if(half_seed&&(n==1||(n==2&&i==1&&s->acquiring==1))&&
     delta>p+half&&delta<=STAMP_MAX_PERIOD){
   uint32_t reference=startup_balanced_reference(half_seed,raw,delta,age);
   if(reference>=STAMP_MIN_PERIOD&&reference<=STAMP_MAX_PERIOD)p=reference;
  }
  /* If two post-correction clocks are in the same drain, the second
   * can corroborate the balanced startup reference for the first. */
  if(half_seed&&n==2&&!i&&!s->acquiring&&delta>=p+(p>>2)&&
     now-e[1].arrival<=(p>>1)){
   uint32_t following=e[1].arrival-e[0].arrival;
   uint32_t reference=following<=STAMP_MAX_PERIOD?
    startup_balanced_reference(half_seed,raw,following,now-e[1].arrival):0;
   uint32_t tolerance=reference>>3;
   if(reference>=STAMP_MIN_PERIOD&&reference<=STAMP_MAX_PERIOD&&
      between(delta,reference-tolerance,reference+tolerance))
    p=reference;
  }
  half_seed=0;
  if(acquiring==1&&delta>=STAMP_MIN_PERIOD&&delta<=p&&
     delta*5u>=half*4u&&delta*4u<=half*5u){half_seed=p;p=half;}
  else if(acquiring==1&&half>=STAMP_MIN_PERIOD&&delta>=STAMP_MIN_PERIOD&&
          delta<half&&delta*16u>=p*5u&&delta*5u<half*4u){
   /* A late seed and an early first correction can skew both intervals.
    * Count the received edge once and require the next gap near half the seed. */
   p=half;
   confirm_next=1;
  }
  /* One fresh, marginally short singleton can follow a near-period
   * first correction. The tolerance expires on the very next edge. */
  uint32_t half_floor=(p>>1)-(p>>7);
  unsigned startup_short_ok=startup_short&&n==1&&delta>=half_floor&&age<=p;
  startup_short=acquiring==1&&!half_seed&&!confirm_next&&
      between(delta,p-(p>>3),p+(p>>3));
  if(delta<p/2u&&!confirmed_tail&&!startup_short_ok&&!(
     n==2&&!i&&!s->acquiring&&previous&&
     (confirmed_short_head(p,raw,delta,e[1].arrival-e[0].arrival,now-e[1].arrival)||
      (!needs_short&&confirmed_near_half_head(previous,p,raw,delta,
                                             e[1].arrival-e[0].arrival,now-e[1].arrival))))){
   uint32_t leading_min=previous+(previous>>3);
   /* A two-clock drain can use a small lead tolerance when its terminal
    * interval already clears the ordinary short-gap floor. */
   if(n==2&&i==1&&delta>=(p>>1)-(p>>5))
    leading_min-=previous>>8;
   if(s->acquiring||!i||!previous)
    return REJECT(STAMP_INTERVAL,i,delta,age);
   if(i+1==n){
    if(!(preceding_gap>=leading_min&&
         bounded_terminal_short(previous,p,preceding_gap,delta,age,s->last_interval,needs_short,n==2))&&
       !(n==2&&!needs_short&&confirmed_terminal_near_half(previous,p,preceding_gap,delta,age,s->last_interval)))
     return REJECT(STAMP_INTERVAL,i,delta,age);
   }else{
    if(preceding_gap<leading_min)return REJECT(STAMP_INTERVAL,i,delta,age);
    uint32_t after=e[i+1].arrival-e[i].arrival,following_age=now-e[i+1].arrival;
    if(preceding_gap>previous+(previous>>1)){
     if(n!=3||i!=1||needs_short||
        !confirmed_late_middle(previous,p,preceding_gap,delta,after,following_age))
      return REJECT(STAMP_INTERVAL,i,delta,age);
    }else if(!bounded_middle_short(previous,p,preceding_gap,delta,after,following_age)){
     if(n!=3||i!=1||
        !confirmed_short_middle(previous,p,preceding_gap,delta,after,following_age,
                                s->last_interval,needs_short))
      return REJECT(STAMP_INTERVAL,i,delta,age);
    }
   }
  }
  if(needs_short){
   /* A provisionally admitted late edge must be followed by one short edge
    * within a bounded pair, using the period before the late edge. */
   if(delta>previous-(previous>>3)||raw+delta>2u*previous+(previous>>2))
    return REJECT(STAMP_INTERVAL,i,delta,age);
   needs_short=0;
  }else if(delta>p+p/2u){
   if(acquiring)return REJECT(STAMP_INTERVAL,i,delta,age);
   if(!i&&n==2&&previous&&confirmed_late_pair(previous,p,raw,delta,
                                             e[1].arrival-e[0].arrival,now-e[1].arrival)){
    confirmed_tail=1;
   }else if(!balanced_late_edge(previous,raw,delta,age,n==1)){
    /* Only an independently confirmed pair can use the wider lead bounds. */
    uint32_t tolerance=p>>4;
    unsigned stretched_predecessor=raw>p+tolerance;
    if(!previous||raw<p-tolerance||raw>p+tolerance+(p>>6)||
       delta>STAMP_MAX_PERIOD)
     return REJECT(STAMP_INTERVAL,i,delta,age);
    uint32_t late_limit=p+(p>>1)+(p>>3);
    /* A fresh singleton can provisionally cross the ordinary late limit
     * when the preceding interval is already pulling the reference down.
     * The next physical clock still has to satisfy the short-pair checks. */
    int fresh_single=n==1&&age<=(p>>2)&&raw<=p-(p>>7)&&
                     delta<=late_limit+(p>>4);
    if(stretched_predecessor||(delta>late_limit&&!fresh_single)){
     /* Otherwise require the fresh compensating edge in this drain. */
     if(i||n!=2||delta<=late_limit||delta>late_limit+(p>>4))
      return REJECT(STAMP_INTERVAL,i,delta,age);
     unsigned extended_pair=stretched_predecessor||delta>late_limit+(p>>5);
     uint32_t newest_limit=extended_pair?p>>2:p-(p>>2);
     uint32_t next_gap=e[1].arrival-e[0].arrival;
     uint32_t pair_span=e[1].arrival-last;
     if(now-e[1].arrival>newest_limit||next_gap>p-(p>>3)||
        pair_span<2u*p||pair_span>2u*p+(p>>2))
      return REJECT(STAMP_INTERVAL,i,delta,age);
    }
    needs_short=1;
   }
  }
  last=e[i].arrival;
  preceding_gap=delta;
  raw=delta<STAMP_MIN_PERIOD?STAMP_MIN_PERIOD:delta>STAMP_MAX_PERIOD?STAMP_MAX_PERIOD:delta;
  /* Move one eighth of the distance toward the new measurement. */
  previous=acquiring?0u:p;
  if(!confirm_next){
   if(raw>=p)p+=(raw-p+4u)>>3;
   else p-=(p-raw+4u)>>3;
  }
  acquiring=confirm_next?STAMP_CONFIRM_HALF:0;
 }
 s->last=last;s->period=p;s->last_interval=raw;s->prior_period=previous;
 s->acquiring=acquiring;s->needs_short=needs_short;s->half_seed=half_seed;s->startup_short=startup_short;
 out->logical_ticks=n;out->latest_age=age;out->latest_arrival=last;
 return STAMP_OK;
}
