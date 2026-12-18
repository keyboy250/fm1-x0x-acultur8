/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "performance_protocol.h"
enum {PDEL_SENT=0,PDEL_WAIT=1,PDEL_BUSY=2,PDEL_ROUTE=-1,PDEL_INVALID=-2};
typedef struct {
 void *ctx;
 int (*reserve)(void *,uint32_t source,uint32_t route,uint32_t max_payload);
 int (*commit)(void *,uint32_t source,uint32_t route,const uint8_t *,uint32_t);
 void (*cancel)(void *);
} pd_io;
/* Main-only unbound outbox. reserve precedes native admission; commit consumes
 * its lease. Failed/ambiguous commit retains the reply, never reruns admission. */
int pd_service(const uint8_t *request,uint32_t n,uint32_t source,uint32_t route,const pd_io *io);
int pd_pump(uint32_t source,uint32_t route,const pd_io *io);
/* Drops a pending reply only; it does NOT cancel/undo a native command. */
int pd_abandon(void);
int pd_pending(void); /* main-only retained reply; never a queued mutation */
typedef struct {
 uint32_t *words;volatile uint32_t *write,*read,*route,*connected;uint32_t capacity;
 void *ctx;uint32_t (*enter)(void *);void (*leave)(void *,uint32_t);
} pd_queue;
/* Complete F0..F7 message, <=118 bytes. One producer, IRQ consumer. Publishes
 * one cursor only after all packets are staged and route rechecked under guard. */
int pd_try_enqueue(pd_queue *q,const uint8_t *frame,uint32_t n,uint32_t expected_route);

int pd_service_routed(const uint8_t *request,uint32_t n,uint32_t source,uint32_t route,const pd_io *io,const performance_route_guard *guard);
