/* SPDX-License-Identifier: GPL-3.0-only */
/* Main producer only. Ordinary RAM; no additional pool reservation. */
static struct {performance_motion_readback snapshot;uint32_t ticket,source,route;} pwm;
typedef char pwm_wire_words[(sizeof(performance_motion_readback)==50u*4u)?1:-1];
static const uint32_t pwm_schema[]={PMR_VERSION,200,50,PWM_PAGE_WORDS,PWM_PAGES};
static void pwm_query(const pw_request *q,pw_reply *r,const performance_route_guard *guard){
 uint32_t saved=plat_control_enter();
 if(!guard||!guard->current||guard->current(guard->ctx,guard->source,guard->route)!=1)r->code=PW_BAD_ROUTE;
 else if(q->op==PW_MOTION_CAPTURE){
  performance_motion_readback snapshot;
  if(pwm.ticket==UINT32_MAX)r->code=PW_EXHAUSTED;
  else if(engine_performance_motion_readback(&snapshot)||snapshot.state.epoch!=q->w[5]||snapshot.state.clock!=q->w[6])r->code=PW_STALE_CONTEXT;
  else{
   pwm.snapshot=snapshot;pwm.source=guard->source;pwm.route=guard->route;
   r->w[0]=++pwm.ticket;memcpy(r->w+1,pwm_schema,sizeof pwm_schema);
   r->w[6]=snapshot.state.epoch;r->w[7]=snapshot.state.clock;r->w[8]=snapshot.state.run_epoch;r->n=9;
  }
 }else{
  unsigned ticket=q->w[5],page=q->w[6];
  if(guard->source!=pwm.source||guard->route!=pwm.route)r->code=PW_BAD_ROUTE;
  else if(!ticket||ticket>pwm.ticket)r->code=PW_BAD_ID;
  else if(ticket!=pwm.ticket)r->code=PW_EXPIRED;
  else if(page>=PWM_PAGES)r->code=PW_BAD_FRAME;
  else if(!engine_performance_motion_context_locked(&pwm.snapshot.state))r->code=PW_STALE_CONTEXT;
  else{
   unsigned count=page==PWM_PAGES-1u?2u:PWM_PAGE_WORDS;
   r->w[0]=ticket;r->w[1]=page;r->w[2]=PWM_PAGES;r->w[3]=count;
   memcpy(r->w+4,(const uint8_t *)&pwm.snapshot+page*PWM_PAGE_WORDS*4u,count*4u);r->n=4+count;
  }
 }
 plat_control_leave(saved);
}
