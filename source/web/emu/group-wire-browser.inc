/* SPDX-License-Identifier: GPL-3.0-only */
/* Browser-owned storage for the exact current private native payload codec.
 * No physical address, journal conversion or boot replacement is implied. */
static uint8_t web_gw_input[EGW_MAX_REQUEST];
static struct {uint32_t version,result,route,n;uint8_t bytes[EGW_MAX_REPLY];} web_gw_output;
static unsigned web_gw_wait;
static int web_gw_reserve(void *ctx,uint32_t source,uint32_t route,uint32_t n){(void)ctx;if(!web_eu_current(0,source,route)||n>EGW_MAX_REPLY)return -1;if(web_gw_wait||web_eu_lease)return 0;web_eu_lease=1;return 1;}
static int web_gw_commit(void *ctx,uint32_t source,uint32_t route,const uint8_t *bytes,uint32_t n){(void)ctx;int ok=web_eu_lease&&web_eu_current(0,source,route)&&bytes==web_gw_output.bytes&&n<=EGW_MAX_REPLY;web_eu_lease=0;return ok?1:-1;}
__attribute__((used,visibility("default"))) uint8_t *web_group_wire_input(void){return web_gw_input;}
__attribute__((used,visibility("default"))) uint32_t *web_group_wire_command(unsigned n,uint32_t route){
 web_gw_output.version=1;web_gw_output.result=EW_FRAME;web_gw_output.route=web_eu_route;web_gw_output.n=0;if(n>EGW_MAX_REQUEST)return (uint32_t *)&web_gw_output;
 web_gw_wait=0;
#ifdef X0X_BROWSER_RECOVERY_INPUT
 uint32_t id;if(n==182&&web_gw_input[1]==EW_APPLY&&ew_read(web_gw_input+22,&id)&&id>egs.highwater&&web_recovery_input_busy())web_gw_wait=1;
#endif
 const performance_route_guard guard={0,web_eu_current,0,route};const ew_io io={0,web_gw_reserve,web_gw_commit,web_eu_cancel};
 web_gw_output.result=euclidean_group_wire_process(web_gw_input,n,web_gw_output.bytes,EGW_MAX_REPLY,&web_gw_output.n,&guard,&io);web_gw_wait=0;return (uint32_t *)&web_gw_output;
}
