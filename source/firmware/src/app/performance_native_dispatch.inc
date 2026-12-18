/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-only command54 binding. Physical identity/ownership is not provisioned
 * here; startup shares the existing Euclidean bi_begin result exactly once. */
#ifndef X0X_EUCLIDEAN_USB_COMMAND
#error Native performance command requires shared boot startup
#endif
#include "performance_wire.h"
#include "performance_protocol.h"
#include "performance_usb.h"
typedef char performance_namespace_clear[(PW_MIDI_COMMAND>53u&&PW_MIDI_COMMAND<=127u)?1:-1];
static POLY_COLD int pu_native_service(void){
 /* A retained reply retries delivery only, never admission. Route retirement
  * abandons the reply through the existing adapter without undoing an edit. */
 (void)pu_pump();
 const uint8_t *p;uint32_t n,route;
 if(performance_usb_peek(&p,&n,&route)!=1||n<4||p[0]!=ED_HDR0||p[1]!=ED_HDR1||p[2]!=ED_HDR2||p[3]!=PW_MIDI_COMMAND)return 0;
 if(pd_pending())return 1;
 int rc=pu_service(p+4,n-4,0,route);
 /* Reserve-blocked requests remain owned in RX. After admission the outbox
  * owns the exact reply, so RX can retire even when delivery must retry. */
 if(rc!=PDEL_WAIT||pd_pending())ota_frame_done();
 return 1;
}
static POLY_COLD int pu_native_reject_unowned(const uint8_t *p,uint32_t n){
 if(n<4||p[0]!=ED_HDR0||p[1]!=ED_HDR1||p[2]!=ED_HDR2||p[3]!=PW_MIDI_COMMAND)return 0;
 ota_frame_done();return 1;
}
