#include "clock_stamp_bridge.h"
#include "clock_stamp.h"
#include "../app/plat.h"
#include "../timing_rate.h"
#include <string.h>
#ifdef X0X_USB_RX_TRACE_V1
#include "../usb_rx_trace.h"
#endif
#ifdef X0X_FIRST_REJECT_DETAIL
#include "first_reject_detail.h"
uint32_t seq_first_reject_detail[FIRST_REJECT_WORDS];
extern uint32_t seq_retirement_diagnostic[4];
#endif
/* Single audio-owned sequencer context; producer only stores timestamp/route/
 * slot serial in the existing FIFO's sidecar, never reviews CC or publishes. */
static struct {
 seq_t *owner;stamp_state state;stamp_edge edge[STAMP_BATCH_MAX];
 uint32_t frames[STAMP_BATCH_MAX],age,count;
#ifdef X0X_USB_RX_TRACE_V1
 uint32_t trace_serial[STAMP_BATCH_MAX];
#endif
 uint8_t reference,barrier,bad,claim;
} sc;
static unsigned eligible(const seq_t *s){return s->playing&&s->clock.role_source==3&&!s->clock.pending&&!s->req_start&&!s->req_cont&&!s->req_stop;}
static uint32_t sample_frames(uint32_t ticks){return (uint32_t)((float)ticks/timing_rate_state.ticks_per_frame+0.5f);}
#ifdef X0X_FIRST_REJECT_DETAIL
static __attribute__((noinline)) void detail_fault(unsigned stage,unsigned index,uint32_t tick,uint32_t observed_route,unsigned kernel){
 uint32_t code=stage|(kernel<<8)|((index>254u?255u:index)<<16);
#ifdef X0X_USB_RX_TRACE_V1
 /* Capture the first rejected edge in this trace even when the older
  * Follow diagnostic is already sealed and must stay intact. */
 if(index<sc.count&&index<STAMP_BATCH_MAX&&observed_route==sc.state.route&&observed_route)
  plat_usb_rx_trace_reject(sc.trace_serial[index],tick,observed_route-1u,
                         sc.state.generation,sc.state.epoch);
 uint32_t pending=sc.owner?sc.owner->ext_pending:0;
 plat_usb_rx_trace_fault(code,(sc.count>65535u?65535u:sc.count)|((pending>65535u?65535u:pending)<<16),
                         sc.state.generation,sc.state.epoch,observed_route);
#endif
 if(seq_retirement_diagnostic[0]||seq_first_reject_detail[0])return;
 uint32_t now=plat_midi_timestamp_now(),flags=0;
 if((index<sc.count&&index<STAMP_BATCH_MAX)||stage==FR_ROUTE)flags|=FR_HAS_EDGE;
 if(plat_midi_connected())flags|=FR_CONNECTED;
 if(observed_route&&observed_route==sc.state.route)flags|=FR_ROUTE_MATCH;
 if(sc.owner&&sc.state.generation==sc.owner->clock.generation)flags|=FR_GENERATION_MATCH;
 if(sc.owner&&sc.state.epoch==sc.owner->transport_epoch)flags|=FR_EPOCH_MATCH;
 if(sc.state.source==0)flags|=FR_SOURCE_MATCH;
 seq_first_reject_detail[0]=code;
 seq_first_reject_detail[1]=0;
 seq_first_reject_detail[2]=(flags&FR_HAS_EDGE)?tick-sc.state.last:0;
 seq_first_reject_detail[3]=sc.state.period;
 seq_first_reject_detail[4]=(flags&FR_HAS_EDGE)?now-tick:0;
 seq_first_reject_detail[5]=now-sc.state.last;
 seq_first_reject_detail[6]=observed_route;
 seq_first_reject_detail[7]=sc.state.route;
 seq_first_reject_detail[8]=flags;
}
static __attribute__((noinline)) int detail_claim(unsigned count){
 if(!seq_retirement_diagnostic[0]){
  seq_first_reject_detail[1]=(sc.count>65535u?65535u:sc.count)|((count>65535u?65535u:count)<<16);
  if(seq_first_reject_detail[0])seq_first_reject_detail[8]|=FR_VALID;
 }
 return -1;
}
#define DETAIL_FAULT(stage,index,tick,route) detail_fault(stage,index,tick,route,0)
#define DETAIL_CLAIM(count) detail_claim(count)
#else
#define DETAIL_FAULT(stage,index,tick,route) ((void)0)
#define DETAIL_CLAIM(count) (-1)
#endif
void seq_stamp_reset(seq_t *s){memset(&sc,0,sizeof sc);sc.owner=s;}
void seq_stamp_begin(seq_t *s){
 if(sc.owner!=s||sc.state.generation!=s->clock.generation||sc.state.epoch!=s->transport_epoch||!eligible(s))seq_stamp_reset(s);
 sc.state.generation=s->clock.generation;sc.state.epoch=s->transport_epoch;
 sc.count=0;sc.bad=sc.barrier=sc.claim=0;
#ifdef X0X_FIRST_REJECT_DETAIL
 if(!seq_retirement_diagnostic[0]){seq_first_reject_detail[0]=0;seq_first_reject_detail[8]=0;}
#endif
}
void seq_stamp_packet(seq_t *s,uint32_t packet){
 unsigned status=(packet>>8)&255u,source=(packet>>4)&15u;
 if(status==250u||status==251u||status==252u){sc.barrier=1;sc.reference=0;return;}
 if(status!=248u||!eligible(s)||source)return;
 uint32_t tick=0,route=0;
 if(!plat_midi_timestamp(&tick,&route)||route==UINT32_MAX){DETAIL_FAULT(FR_TIMESTAMP,sc.count,tick,route);sc.bad=1;return;}
 route++; /* reserve zero as an invalid route, including host fixture route0 */
 if(sc.state.route&&sc.state.route!=route){DETAIL_FAULT(FR_ROUTE,sc.count,tick,route);sc.bad=1;return;}
 sc.state.route=route;
 if(sc.count<STAMP_BATCH_MAX)sc.edge[sc.count]=(stamp_edge){tick,s->clock.generation,s->transport_epoch,source};
#ifdef X0X_USB_RX_TRACE_V1
 if(sc.count<STAMP_BATCH_MAX)sc.trace_serial[sc.count]=plat_usb_rx_trace_serial();
#endif
 sc.count++;
}
static __attribute__((noinline)) int admit_drain(stamp_state *state,unsigned start,uint32_t now,stamp_decision *out){
 int rc=clock_stamp_admit(state,sc.edge+start,sc.count-start,now,sc.state.route,1,out);
 if(rc==STAMP_OK)return 1;
#ifdef X0X_FIRST_REJECT_DETAIL
 unsigned index=out->reject_index;
 if(index<sc.count-start)index+=start;
 detail_fault(FR_KERNEL,index,index<sc.count&&index<STAMP_BATCH_MAX?sc.edge[index].arrival:0,sc.state.route,(unsigned)rc);
#ifdef X0X_USB_RX_TRACE_V1
 if(index<sc.count&&index<STAMP_BATCH_MAX)
  plat_usb_rx_trace_decision(sc.trace_serial[index],out->reject_delta,out->reject_period,
                             out->reject_age,out->reject_since);
#endif
 if(!seq_retirement_diagnostic[0]&&(seq_first_reject_detail[0]&255u)==FR_KERNEL){
  seq_first_reject_detail[2]=out->reject_delta;seq_first_reject_detail[3]=out->reject_period;
  seq_first_reject_detail[4]=out->reject_age;seq_first_reject_detail[5]=now-sc.state.last;
 }
#endif
 sc.bad=1;return 0;
}
void seq_stamp_finish(seq_t *s){
 if(sc.barrier||!eligible(s)||!s->ext_pending)return;
 if(sc.bad)return;
 if(sc.count!=s->ext_pending){DETAIL_FAULT(FR_COUNT,255u,0,0);sc.bad=1;return;}
 if(sc.count>STAMP_BATCH_MAX){DETAIL_FAULT(FR_OVERBATCH,255u,0,sc.state.route);sc.bad=1;return;}
 if(!plat_midi_connected()){DETAIL_FAULT(FR_DISCONNECTED,255u,0,0);sc.bad=1;return;}
 uint32_t now=plat_midi_timestamp_now();
 if(!sc.reference){
  if(sc.count!=1){DETAIL_FAULT(FR_REFERENCE_COUNT,255u,0,0);sc.bad=1;return;}
  if(now-sc.edge[0].arrival>12000000u){DETAIL_FAULT(FR_REFERENCE_AGE,0,sc.edge[0].arrival,sc.state.route);sc.bad=1;return;}
  sc.state.last=sc.edge[0].arrival;sc.state.period=0;
  sc.state.last_interval=0;sc.state.half_seed=0;sc.state.startup_short=0;sc.state.acquiring=0;sc.reference=1;
  sc.frames[0]=0;sc.age=sample_frames(now-sc.state.last);sc.claim=1;return;
 }
 uint32_t previous=sc.state.last,period=sc.state.period;
#ifdef X0X_FIRST_REJECT_DETAIL
 uint32_t batch_previous=previous;
#endif
 stamp_decision out;
 if(!period){
  uint32_t delta=sc.edge[0].arrival-previous;
  if(sc.count>2){DETAIL_FAULT(FR_BOOTSTRAP_COUNT,255u,0,0);sc.bad=1;return;}
  if(delta<100000u||delta>6000000u||(sc.count==2&&(delta<200000u||delta>3000000u))){
   DETAIL_FAULT(FR_BOOTSTRAP_INTERVAL,0,sc.edge[0].arrival,sc.state.route);sc.bad=1;return;
  }
  if(now-sc.edge[0].arrival>delta*2u){DETAIL_FAULT(FR_BOOTSTRAP_AGE,0,sc.edge[0].arrival,sc.state.route);sc.bad=1;return;}
  if(sc.count==1){
   sc.state.last=sc.edge[0].arrival;
   if(delta>=200000u&&delta<=3000000u){
    sc.state.period=sc.state.last_interval=delta;
    sc.state.acquiring=1;
   }
   sc.frames[0]=sample_frames(delta);sc.age=sample_frames(now-sc.state.last);sc.claim=1;return;
  }
  /* Seed from the first observed interval and run the existing acquisition
   * checks on the second. Commit only after the complete pair validates. */
  stamp_state seed=sc.state;
  seed.last=sc.edge[0].arrival;
  seed.period=seed.last_interval=delta;
  seed.acquiring=1;
  if(!admit_drain(&seed,1,now,&out))return;
  sc.state=seed;
 }else if(!admit_drain(&sc.state,0,now,&out))return;
 for(unsigned i=0;i<sc.count;i++){
  sc.frames[i]=sample_frames(sc.edge[i].arrival-previous);
  if(!sc.frames[i]){DETAIL_FAULT(FR_ZERO_FRAMES,i,sc.edge[i].arrival,sc.state.route);
#ifdef X0X_FIRST_REJECT_DETAIL
   if(!seq_retirement_diagnostic[0]){seq_first_reject_detail[2]=sc.edge[i].arrival-previous;seq_first_reject_detail[3]=period;seq_first_reject_detail[5]=now-batch_previous;}
#endif
   sc.bad=1;return;}
  previous=sc.edge[i].arrival;
 }
 sc.age=sample_frames(out.latest_age);sc.claim=1;
 /* Witness updates are committed only after the complete batch validates.
  * The sequencer still owns smoothed tempo and its256-edge mean guard. */
}
int seq_stamp_claim(seq_t *s,unsigned count,uint32_t frames[STAMP_BATCH_MAX],uint32_t *age){
 if(sc.owner!=s||sc.barrier||s->clock.role_source!=3)return 0;
 if(sc.state.generation!=s->clock.generation||sc.state.epoch!=s->transport_epoch||!plat_midi_connected()){
  DETAIL_FAULT(FR_CLAIM_CONTEXT,255u,0,0);return DETAIL_CLAIM(count);
 }
 if(sc.bad)return DETAIL_CLAIM(count);
 if(!sc.claim)return 0;
 sc.claim=0;if(count!=sc.count||count>STAMP_BATCH_MAX){DETAIL_FAULT(FR_CLAIM_COUNT,255u,0,0);return DETAIL_CLAIM(count);}
 memcpy(frames,sc.frames,count*sizeof *frames);*age=sc.age;return 1;
}
