/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef FM1_USB_RX_TRACE_H
#define FM1_USB_RX_TRACE_H

#include <stdint.h>

#define USB_RX_TRACE_ABI 1u
#define USB_RX_TRACE_CAPACITY 64u
#define USB_RX_TRACE_SEED 2166136261u
#define USB_RX_TRACE_QUEUED (1u << 20)

enum { RX_TRACE_IDLE, RX_TRACE_ACTIVE, RX_TRACE_SEALED };

typedef struct {
    uint32_t tick, serial, cell;
} usb_rx_trace_edge;

typedef struct {
    usb_rx_trace_edge edges[USB_RX_TRACE_CAPACITY];
    uint32_t nonce, route, total, fingerprint, dropped;
    uint32_t reject_serial, reject_tick, reject_generation, reject_epoch;
    uint32_t fault[5], retirement[5], decision[4];
    uint8_t state, reject_valid, invalid, decision_valid;
} usb_rx_trace;

static inline int usb_rx_trace_is_edge(uint32_t packet)
{
    unsigned status = (packet >> 8) & 255u;
    return (packet & 15u) == 15u &&
           (status == 248u || status == 250u || status == 251u || status == 252u);
}

static inline int usb_rx_trace_arm(usb_rx_trace *t, uint32_t nonce, uint32_t route)
{
    if (!nonce || route == UINT32_MAX || (t->state == RX_TRACE_ACTIVE && t->route == route) ||
        t->nonce == nonce)
        return 0;
    t->nonce = nonce;
    t->route = route;
    t->total = t->dropped = 0;
    t->fingerprint = USB_RX_TRACE_SEED;
    t->reject_valid = t->invalid = t->decision_valid = 0;
    for (unsigned i = 0; i < 5; ++i)
        t->fault[i] = t->retirement[i] = 0;
    t->state = RX_TRACE_ACTIVE;
    return 1;
}

static inline int usb_rx_trace_seal(usb_rx_trace *t, uint32_t nonce, uint32_t route)
{
    if (t->state != RX_TRACE_ACTIVE || t->nonce != nonce || t->route != route)
        return 0;
    t->state = RX_TRACE_SEALED;
    return 1;
}

/* Called by the endpoint producer after queue admission. No extra timer read. */
static inline void usb_rx_trace_record(usb_rx_trace *t, uint32_t route, uint32_t tick,
                                       uint32_t serial, uint32_t packet, unsigned slot, int queued)
{
    if (route != t->route || t->total == UINT32_MAX) {
        t->invalid = 1;
        return;
    }
    uint32_t cell = (packet & 65535u) | ((uint32_t)slot << 16);
    t->fingerprint = (t->fingerprint ^ cell) * 16777619u;
    t->edges[t->total % USB_RX_TRACE_CAPACITY] =
        (usb_rx_trace_edge){tick, serial, cell | (queued ? USB_RX_TRACE_QUEUED : 0u)};
    t->total++;
    if (!queued)
        t->dropped++;
}

static inline uint32_t usb_rx_trace_oldest(const usb_rx_trace *t)
{
    return t->total > USB_RX_TRACE_CAPACITY ? t->total - USB_RX_TRACE_CAPACITY : 0;
}

static inline int usb_rx_trace_read(const usb_rx_trace *t, uint32_t ordinal, usb_rx_trace_edge *out)
{
    if (t->state != RX_TRACE_SEALED || ordinal < usb_rx_trace_oldest(t) || ordinal >= t->total)
        return 0;
    *out = t->edges[ordinal % USB_RX_TRACE_CAPACITY];
    return 1;
}

/* MIDI FIFO serial, copied from the sidecar used by the admission kernel. */
uint32_t plat_usb_rx_trace_serial(void);
void plat_usb_rx_trace_reject(uint32_t serial, uint32_t tick, uint32_t route,
                             uint32_t generation, uint32_t epoch);
void plat_usb_rx_trace_fault(uint32_t code, uint32_t counts, uint32_t generation,
                            uint32_t epoch, uint32_t route);
void plat_usb_rx_trace_decision(uint32_t serial, uint32_t delta, uint32_t period,
                               uint32_t age, uint32_t since);
void plat_usb_rx_trace_retirement(uint32_t reason, uint32_t count, uint32_t generation,
                                 uint32_t epoch, uint32_t age);

/* Called by the editor with its control interrupt gate held. */
unsigned plat_usb_rx_trace_query(unsigned op, uint32_t nonce, uint32_t ordinal,
                                 uint32_t route, int stopped_follow, uint32_t *words);

#endif
