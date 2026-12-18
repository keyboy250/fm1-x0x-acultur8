/* Experimental same-core main/audio owner. Not deadline/hardware qualified.
 * Main offers an immutable interval; only audio may plan/publish within it.
 * No wire ABI or UI route is enabled by these private typed entry points. */
enum {EUL_IDLE,EUL_PREVIEW,EUL_READY,EUL_ARM,EUL_PENDING,EUL_DONE};
enum {EUL_CANCELLED=-20,EUL_MISSED=-21,EUL_CLOCK=-22};
typedef struct {
 el_schedule schedule;
 ac8_euclidean_group_request request;
 uint32_t context[4],ticket,changed;
 int32_t result;
 uint16_t block,locks,ties;
 uint8_t patterns[5];
 volatile uint8_t state;
 uint8_t unit;
 volatile uint8_t idle;
 uint8_t phase,seen,source,exact;
#ifdef X0X_EUCLIDEAN_LIVE_READBACK
 uint8_t captured;
#endif
} eul_owner;
static eul_owner eul;
#ifdef X0X_EUCLIDEAN_LIVE_READBACK
#define EUL_CAPTURED(v) do{eul.captured=(v);__asm__ volatile("":::"memory");}while(0)
#else
#define EUL_CAPTURED(v) ((void)0)
#endif

typedef char eul_owner_budget[(sizeof(eul_owner)<=192)?1:-1];
typedef struct {uint32_t ticket,changed;int32_t result;uint16_t locks,ties;uint8_t state,exact;uint64_t due;} eul_status;
static void eul_done(int rc){if(eul.schedule.state==EL_PENDING)el_cancel(&eul.schedule,eul.schedule.id);eul.result=rc;__asm__ volatile("":::"memory");eul.state=EUL_DONE;}
static int eul_active(void){return eul.state>=EUL_PREVIEW&&eul.state<=EUL_PENDING;}
static int eul_admit(void){
 if(project_write_protected())return VR_PROTECTED;
 /* Gate-only edits must work while sequenced synth voices sound. Voice-idle
  * guards belong to synth configuration replacement, which this delta producer
  * cannot perform. Main edits are excluded by the offer and queued commands by
  * the complete queue witness; recording and interactive edits remain busy. */
 if(!undo_ready||!wider_lock_ready||!HIERARCHY_VALID()||external_edit||ui.rec||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||ui_saves_held()||seq.transport_hold||seq.transport_stage||seq.req_start||seq.req_cont||seq.req_stop||seq.clock.pending||!seq.playing||engine_queue_read()!=engine_queue_written())return VR_BUSY;
 return VR_OK;
}
static int eul_context(const el_clock *c,int ext){
 return eul.schedule.generation==c->generation&&eul.schedule.epoch==c->epoch&&eul.schedule.stop==c->stop&&eul.source==(unsigned)ext&&eul.block==seq.song_pos&&!memcmp(eul.patterns,(const void *)seq.ppat,5);
}
static void eul_summary(const ac8_euclidean_group_state *r){
 eul.changed=r->changed;eul.locks=eul.ties=0;eul.exact=1;
 for(unsigned i=0;i<r->count;i++){eul.locks+=r->lane[i].result.protected_cells;eul.ties+=r->lane[i].result.ties;eul.exact&=r->lane[i].result.exact;}
}
POLY_COLD int ui_euclidean_live_preview(const ac8_euclidean_group_request *q,uint32_t *ticket){
 if(!euclidean_group_valid(q)||!ticket||!egd_output(ticket,sizeof *ticket,q,0))return VR_INVALID;
 uint32_t irq=plat_control_enter();int rc=VR_OK;
 if(eul.idle||eul.state==EUL_PREVIEW||eul.state==EUL_ARM||eul.state==EUL_PENDING)rc=VR_BUSY;
 else if(eul.ticket==UINT32_MAX)rc=VR_FULL;
 else{
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 eul_remote_before_replace();
#endif
 eul.request=*q;*ticket=++eul.ticket;eul.result=VR_BUSY;eul.changed=eul.locks=eul.ties=0;eul.exact=0;eul.unit=0;eul.schedule.due=0;EUL_CAPTURED(0);__asm__ volatile("":::"memory");eul.state=EUL_PREVIEW;}
 plat_control_leave(irq);return rc;
}
POLY_COLD int ui_euclidean_live_confirm(uint32_t ticket,unsigned unit){
 if(unit!=24&&unit!=96)return VR_INVALID;
 uint32_t irq=plat_control_enter();int rc=VR_OK;
 if(eul.idle)rc=VR_BUSY;
 else if(!ticket||ticket!=eul.ticket)rc=AC8_EUCLIDEAN_STALE;
 else if(eul.state==EUL_READY){eul.unit=(uint8_t)unit;eul.state=EUL_ARM;}
 else if((eul.state==EUL_ARM||eul.state==EUL_PENDING||eul.state==EUL_DONE)&&eul.unit==unit)rc=VR_OK;
 else rc=VR_INVALID;
 plat_control_leave(irq);return rc;
}
POLY_COLD int ui_euclidean_live_cancel(uint32_t ticket){
 uint32_t irq=plat_control_enter();int rc=VR_OK;
 if(eul.idle)rc=VR_BUSY;
 else if(!ticket||ticket!=eul.ticket)rc=AC8_EUCLIDEAN_STALE;
 else if(eul_active())eul_done(EUL_CANCELLED);
 else if(eul.state!=EUL_DONE)rc=VR_INVALID;
 plat_control_leave(irq);return rc;
}
POLY_COLD int ui_euclidean_live_status(uint32_t ticket,eul_status *out){
 if(!out||!egd_output(out,sizeof *out,&eul.request,0))return VR_INVALID;
 uint32_t irq=plat_control_enter();int rc=VR_OK;
 if(!ticket||ticket!=eul.ticket)rc=AC8_EUCLIDEAN_STALE;
 else{eul_status value={eul.ticket,eul.changed,eul.result,eul.locks,eul.ties,eul.state,eul.exact,eul.schedule.due};*out=value;}
 plat_control_leave(irq);return rc;
}
static int euclidean_live_waiting(void){return eul.state==EUL_PREVIEW||eul.state==EUL_ARM||eul.state==EUL_PENDING;}
static void euclidean_live_main_idle(int offered){__asm__ volatile("":::"memory");eul.idle=(uint8_t)!!offered;__asm__ volatile("":::"memory");}
void euclidean_live_transport(int running,int top){
 if(eul_active())eul_done(EUL_CLOCK);
 if(running&&top)eul.seen=0;
}
void euclidean_live_pulse(uint32_t lo,uint32_t hi,int ext){
 uint64_t tick=((uint64_t)hi<<32)|lo;
 if(!ext){if(tick==UINT64_MAX){if(eul_active())eul_done(EUL_CLOCK);return;}tick++;}
 if(eul.seen)eul.phase=(uint8_t)((eul.phase+1)%96);else{eul.phase=0;eul.seen=1;}
 if(!eul_active())return;
 el_clock clock={tick,eul.schedule.origin,seq.clock.generation,seq.transport_epoch,seq.stop_epoch,seq.playing,seq.transport_hold,1,!!(seq.clock.flags&CLOCK_RETIRED)};
 if(clock.generation==UINT32_MAX||clock.epoch==UINT32_MAX||clock.stop==UINT32_MAX||tick==UINT64_MAX){eul_done(EUL_CLOCK);return;}
 if(eul.state!=EUL_PREVIEW&&!eul_context(&clock,ext)){eul_done(AC8_EUCLIDEAN_STALE);return;}
 if(eul.state==EUL_READY)return;
 /* Exact due ownership failure is terminal, never a retrospective edit. */
 if(eul.state==EUL_PENDING&&!eul.idle){if(tick>=eul.schedule.due)eul_done(EUL_MISSED);return;}
 if(!eul.idle)return;
 int rc=eul_admit();if(rc!=VR_OK){eul_done(rc);return;}
 if(eul.state==EUL_PENDING){
  if(tick<eul.schedule.due)return;
  if(tick>eul.schedule.due){eul_done(EUL_MISSED);return;}
 }
 up_delta changes[EGD_MAX_BYTES];unsigned count;ac8_euclidean_group_state report;ac8_euclidean_group_witness witness,expected;
 memcpy(&expected,eul.context,16);expected.recipe=eul.request;
#ifdef X0X_EUCLIDEAN_CALLER_SCRATCH
 rc=egd_build_scratch(&eul.request,eul.state==EUL_PREVIEW?0:&expected,changes,EGD_MAX_BYTES,&count,&report,&witness);
#else
 rc=egd_build(&eul.request,eul.state==EUL_PREVIEW?0:&expected,changes,EGD_MAX_BYTES,&count,&report,&witness);
#endif
 if(rc!=VR_OK){eul_done(rc);return;}
 if(eul.state==EUL_PREVIEW){
  if(tick<eul.phase){eul_done(EUL_CLOCK);return;}
  memcpy(eul.context,&witness,16);memcpy(eul.patterns,(const void *)seq.ppat,5);eul.block=seq.song_pos;eul.source=(uint8_t)ext;
  eul.schedule.origin=tick-eul.phase;eul.schedule.generation=clock.generation;eul.schedule.epoch=clock.epoch;eul.schedule.stop=clock.stop;
  eul_summary(&report);eul.result=VR_OK;EUL_CAPTURED(1);eul.state=EUL_READY;return;
 }
 if(eul.state==EUL_ARM){
  rc=el_arm(&eul.schedule,&clock,eul.ticket,eul.unit);if(rc!=EL_OK){eul_done(EUL_CLOCK);return;}eul.state=EUL_PENDING;return;
 }
 /* Audio owns the offered interval. Timer ingress may enqueue later work;
  * publication is admitted before that later work is applied by this owner. */
 if(!eul_context(&clock,ext)||engine_queue_read()!=engine_queue_written()){eul_done(AC8_EUCLIDEAN_STALE);return;}
 if(el_take(&eul.schedule,&clock)!=EL_OK){eul_done(EUL_CLOCK);return;}
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 rc=eul_remote_commit(changes,count);
 if(rc==AC8_EUCLIDEAN_ROUTE){eul_done(rc);return;}
#else
 rc=up_commit(&undo,changes,count,4096);
#endif
 if(rc<0){el_finish(&eul.schedule,eul.ticket,0);eul_done(rc==UP_FULL?VR_FULL:rc==UP_STALE?AC8_EUCLIDEAN_STALE:VR_INVALID);return;}
 if(rc){engine_motion_reset();UI_GENERATED_TOUCH();}
 eul_summary(&report);el_finish(&eul.schedule,eul.ticket,1);eul_done(VR_OK);
}

#ifdef X0X_EUCLIDEAN_LIVE_READBACK
#include "euclidean_live_readback.inc"
#endif
