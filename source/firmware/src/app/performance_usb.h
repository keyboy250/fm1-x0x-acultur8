/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Private transport primitives, not a bound editor command. Main is the only
 * producer. Route witnesses are not boot identities or authentication.
 * Admission must recheck its route inside the native command's critical section. */
enum {PUSB_NONE,PUSB_QUEUED,PUSB_PARTIAL,PUSB_HANDED,PUSB_RETIRED};
typedef struct {uint32_t route,total,handed,state;} performance_usb_status;
int performance_usb_route(uint32_t *route);
int performance_usb_peek(const uint8_t **payload,uint32_t *n,uint32_t *route);
/* Complete F0..F7 frame2..118 bytes.1 queued,0 occupied,-1 route,-2 invalid.
 * Enqueue or DMA handoff never asserts host receipt. */
int performance_usb_send(const uint8_t *frame,uint32_t n,uint32_t route);
void performance_usb_read(performance_usb_status *out);

/* Main-only whole-buffer lease. Route retirement consumes the lease. */
int performance_usb_reserve(uint32_t route,uint32_t max_frame);
int performance_usb_commit(const uint8_t *frame,uint32_t n,uint32_t route);
void performance_usb_cancel(uint32_t route);

#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
/* Main-only: call only after decoding the handed-out RX request completely.
 * Success destroys RX contents. Caller writes up to158 words, then commits.
 * Handler done/reset never release this storage; main must explicitly release
 * after output handoff/retirement (or cancelling an unpublished reservation).
 * This is not a namespace or fresh-boot identity binding. */
int performance_usb_snapshot_reserve(uint32_t route,uint32_t **body);
int performance_usb_snapshot_commit(const uint8_t prefix[37],uint32_t words,uint32_t route);
int performance_usb_snapshot_release(void);
#endif
