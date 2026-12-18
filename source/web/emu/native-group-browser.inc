/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-only inspection/delivery of the CURRENT typed native group core.
 * Old browser-v2 recovery remains separate; no journal or wire migration. */
static uint8_t web_ng_input[224];static uint32_t web_ng_words[189];
static int web_ng_reserve(void *ctx,uint32_t source,uint32_t route,uint32_t n){(void)ctx;if(!web_eu_current(0,source,route)||n!=16)return -1;if(web_eu_lease)return 0;web_eu_lease=1;return 1;}
static int web_ng_commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *bytes,uint32_t n){(void)ctx;int ok=web_eu_lease&&web_eu_current(0,source,route)&&bytes&&n==16;web_eu_lease=0;if(!ok)return -1;memcpy(web_ng_words+5,bytes,16);web_ng_words[4]=4;return 1;}
__attribute__((used,visibility("default"))) uint8_t *web_native_group_input(void){return web_ng_input;}
__attribute__((used,visibility("default"))) uint32_t *web_native_group_command(unsigned op,unsigned n,uint32_t route,uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t id){
 uint32_t *out=web_ng_words;out[0]=1;out[1]=op;out[2]=EW_FRAME;out[3]=web_eu_route;out[4]=0;
 if(!web_eu_current(0,0,route)){out[2]=EW_ROUTE;return out;}
 if(op>3||n!=(op==1?104u:op==2?224u:0u))return out;
 if(!op){uint32_t caps[7]={1,EW_CACHE,104,120,612,16,egs.highwater};memcpy(out+5,caps,sizeof caps);out[2]=EW_OK;out[4]=7;return out;}
 uint32_t boot[4]={a,b,c,d};if(memcmp(boot,ew.boot,sizeof boot)){out[2]=EW_SESSION;return out;}
 ac8_euclidean_group_request q;ac8_euclidean_group_witness witness;const performance_route_guard guard={0,web_eu_current,0,route};
 if(op==1){ac8_euclidean_group_state state;memcpy(&q,web_ng_input,sizeof q);int rc=ui_euclidean_group_preview(&q,&state,&witness);out[2]=EW_OK;out[4]=1;out[5]=(uint32_t)rc;if(!rc){memcpy(out+6,&state,sizeof state);memcpy(out+159,&witness,sizeof witness);out[4]=184;}return out;}
#ifdef X0X_BROWSER_RECOVERY_INPUT
 if(op==2&&id>egs.highwater&&web_recovery_input_busy()){out[2]=EW_WAIT;return out;}
#endif
 if(op==2){memcpy(&q,web_ng_input,sizeof q);memcpy(&witness,web_ng_input+104,sizeof witness);}
 const ew_io io={0,web_ng_reserve,web_ng_commit,web_eu_cancel};out[2]=euclidean_group_session_deliver(op==2?EW_APPLY:EW_RESULT,boot,id,op==2?&q:0,op==2?&witness:0,&guard,&io);return out;
}
