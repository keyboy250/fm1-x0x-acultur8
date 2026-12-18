/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "performance_admission.h"
typedef struct {void *ctx;int (*reserve)(void *,uint32_t,uint32_t,uint32_t);int (*commit)(void *,uint32_t,uint32_t,const uint8_t *,uint32_t);void (*cancel)(void *);} ew_io;
#define EW_VERSION 1u
#define EW_CACHE 8u
#define EW_MAX_REQUEST 67u
#define EW_MAX_REPLY 102u
enum {EW_CAPS,EW_PREVIEW,EW_APPLY,EW_RESULT};
enum {EW_OK,EW_FRAME,EW_SESSION,EW_NO_SESSION,EW_CONFLICT,EW_EXPIRED,EW_ID,EW_ROUTE,EW_BUFFER,EW_MISSING,EW_WAIT,EW_DELIVERY};
/* Unbound main-only payload processor. Fresh identity must be verified by the
 * caller. First begin attempt latches until boot. No public MIDI assignment. */
int euclidean_wire_begin(const uint32_t boot[4],int verified_fresh_identity);
int euclidean_wire_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io);

/* Private typed group recovery; shared boot identity, independent request IDs.
 * Main-context serialized callers only. These APIs do not publish a wire or
 * reserve output: a future transport owner must reserve its reply first.
 * Cache publication precedes return; dropped replies can query/exact-retry.
 * A canonical request duplicates q exactly in expected->recipe. */
#include "euclidean_project.h"
typedef struct {int32_t rc;uint32_t changed;} ac8_euclidean_group_receipt;
int euclidean_group_session_apply(const uint32_t boot[4],uint32_t id,const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,ac8_euclidean_group_receipt *out,const performance_route_guard *route);
int euclidean_group_session_result(const uint32_t boot[4],uint32_t id,ac8_euclidean_group_receipt *out,const performance_route_guard *route);

/* In-process delivery envelope, NOT a physical MIDI wire assignment. Callback
 * adapters must reserve framed capacity and validate route on commit. Commit
 * consumes its reservation even when delivery fails. */
typedef struct {uint32_t version,code;ac8_euclidean_group_receipt result;} ac8_euclidean_group_delivery;
int euclidean_group_session_deliver(unsigned op,const uint32_t boot[4],uint32_t id,const ac8_euclidean_group_request *q,const ac8_euclidean_group_witness *expected,const performance_route_guard *route,const ew_io *io);

/* Private group payload version3, distinct from browser-v2 edit lists.
 * Caller owns output storage and serialized main-context invocation. No USB
 * command assignment/registration is implied. IO reserves framed capacity,
 * including any outer transport header, and checks real route on commit. */
#define EGW_VERSION 3u
#define EGW_MAX_REQUEST 182u
#define EGW_MAX_REPLY 827u
int euclidean_group_wire_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard,const ew_io *io);

#ifdef X0X_EUCLIDEAN_USB_SNAPSHOT
/* Main-only compact reply sink. reserve/cancel are the existing transport
 * callbacks; transport.commit is unused. Request decoding precedes reserve,
 * so reserve may transfer/overwrite the original RX storage. commit_words
 * consumes the reservation, copies the bounded immutable words before return,
 * and atomically verifies the actual route before publishing. It must never
 * retain the supplied stack pointers. No namespace/boot binding is implied. */
typedef struct {
 ew_io transport;
 int (*commit_words)(void *,uint32_t,uint32_t,const uint8_t header[32],const uint32_t *,uint32_t);
} egw_snapshot_io;
int euclidean_group_snapshot_process(const uint8_t *input,uint32_t n,const performance_route_guard *guard,const egw_snapshot_io *io);
#endif
