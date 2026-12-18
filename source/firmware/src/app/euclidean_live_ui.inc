/* Private main-owner controller. No wire route, persistent recipe or boot ID. */
static struct {uint32_t ticket;uint8_t unit,last,ok;} eul_ui;
static inline __attribute__((always_inline)) int euclidean_live_ui_recipe(ac8_euclidean_group_request *q){
 unsigned scope=ui.euclidean[2],code;
 if(scope>EUCLIDEAN_SCOPE_MAX||ui.euclidean[0]>64||ui.euclidean[1]>63||(!scope&&is_drum()&&ui.sel[ui.part]>=11)||(!is_drum()&&!is_303()))return VR_INVALID;
 code=scope?24u+scope:is_drum()?ui.part*11u+ui.sel[ui.part]:22u+(unsigned)bidx();
 unsigned packed=(unsigned)seq.ppat[ui.part]|(code<<5)|((unsigned)ui.euclidean[0]<<10)|((unsigned)ui.euclidean[1]<<17)|((unsigned)ui.song_sel<<23);
 euclidean_ui_recipe(packed,q);
 return euclidean_group_valid(q)?VR_OK:VR_INVALID;
}
static inline __attribute__((always_inline)) void euclidean_live_ui_show(const eul_status *s){
 const char *text;
 if(s->state==EUL_PREVIEW)text="LIVE PREVIEW: WAIT";
 else if(s->state==EUL_READY){say(eul_ui.unit==24?"BEAT READY":"BAR READY"," | SEL: ARM");return;}
 else if(s->state==EUL_ARM||s->state==EUL_PENDING)text="LIVE ARMED: WAIT";
 else if(s->result==VR_OK){
  char line[28];char *end=put_i(put_s(line,s->exact?"LIVE C":"PARTIAL C"),s->changed);
  put_i(put_s(put_i(put_s(end," L"),s->locks)," T"),s->ties);say(line,0);return;
 }else text=s->result==EUL_CANCELLED?"CANCELLED":s->result==EUL_MISSED?"MISSED: NO CHANGE":s->result==EUL_CLOCK?"CLOCK CHANGED: NO EDIT":s->result==AC8_EUCLIDEAN_STALE?"CHANGED: NO EDIT":s->result==VR_FULL?"NO UNDO ROOM: UNCHANGED":s->result==VR_PROTECTED?"PROJECT PROTECTED":"LIVE EDIT REFUSED";
 say(text,0);
}
static POLY_COLD void euclidean_live_ui_poll(void){
 if(!eul_ui.ticket)return;eul_status s;
 if(ui_euclidean_live_status(eul_ui.ticket,&s)!=VR_OK){eul_ui.ticket=0;say("LIVE PREVIEW REPLACED",0);return;}
 unsigned shown=s.state==EUL_ARM?EUL_PENDING:s.state;
 if(eul_ui.last!=shown){eul_ui.last=(uint8_t)shown;eul_ui.ok=(uint8_t)(s.result==VR_OK);euclidean_live_ui_show(&s);}
}
static POLY_COLD void euclidean_live_ui_request(unsigned unit,int confirm){
 ac8_euclidean_group_request q;int rc=euclidean_live_ui_recipe(&q);uint32_t ticket=eul_ui.ticket;
 if(rc==VR_OK){
  if(confirm&&!memcmp(&q,&eul.request,sizeof q))rc=ui_euclidean_live_confirm(ticket,unit);
  else rc=ui_euclidean_live_preview(&q,&ticket);
 }
 if(rc!=VR_OK){if(rc==VR_BUSY)say("WAIT / HOME TO CANCEL",0);else euclidean_ui_error(rc);return;}
 eul_ui.ticket=ticket;eul_ui.unit=(uint8_t)unit;eul_ui.last=255;euclidean_live_ui_poll();
}
static POLY_COLD int euclidean_live_ui_button(int b){
 if((b==B_OCTDN||b==B_OCTUP)&&seq.playing){euclidean_live_ui_request(b==B_OCTUP?96:24,0);return 1;}
 if(!eul_ui.ticket||(b!=B_SEL&&b!=B_HOME))return 0;
 eul_status s;if(ui_euclidean_live_status(eul_ui.ticket,&s)!=VR_OK){euclidean_live_ui_poll();return 0;}
 if(b==B_HOME){if(s.state==EUL_DONE)return 0;(void)ui_euclidean_live_cancel(eul_ui.ticket);euclidean_live_ui_poll();return 1;}
 if(!seq.playing)return 0;
 if(s.state==EUL_READY){euclidean_live_ui_request(eul_ui.unit,1);return 1;}
 eul_ui.last=255;euclidean_live_ui_poll();return 1;
}
static POLY_COLD void euclidean_live_ui_reset(void){
 if(eul_ui.ticket)(void)ui_euclidean_live_cancel(eul_ui.ticket);
 memset(&eul_ui,0,sizeof eul_ui);eul_ui.unit=96;eul_ui.last=255;
}
static inline __attribute__((always_inline)) void euclidean_live_ui_footer(const char **a,const char **b,const char **c){
 *a=!eul_ui.ticket?"OCT-: BEAT  OCT+: BAR":eul_ui.last==EUL_READY?"LIVE READY":eul_ui.last==EUL_DONE?(eul_ui.ok?"LAST LIVE APPLIED":"LAST LIVE REFUSED"):"LIVE PENDING";
 *b=!eul_ui.ticket?"OCT: PREVIEW":eul_ui.last==EUL_READY?"SEL: ARM":eul_ui.last==EUL_DONE?"SEL: RESULT":seq.transport_hold?"CLOCK HELD / WAIT":"WAIT FOR BOUNDARY";
 *c=eul_ui.ticket&&eul_ui.last!=EUL_DONE?"HOME: CANCEL":"GATES ONLY";
}
