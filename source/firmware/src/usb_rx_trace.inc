/* SPDX-License-Identifier: GPL-3.0-only */
static usb_rx_trace rx_trace;

uint32_t plat_usb_rx_trace_serial(void) { return mi_stamp_current.serial; }

void plat_usb_rx_trace_reject(uint32_t serial, uint32_t tick, uint32_t route,
                             uint32_t generation, uint32_t epoch)
{
    if (rx_trace.state != RX_TRACE_ACTIVE || rx_trace.invalid || rx_trace.reject_valid ||
        route != rx_trace.route)
        return;
    rx_trace.reject_serial = serial;
    rx_trace.reject_tick = tick;
    rx_trace.reject_generation = generation;
    rx_trace.reject_epoch = epoch;
    rx_trace.reject_valid = 1;
}

void plat_usb_rx_trace_fault(uint32_t code, uint32_t counts, uint32_t generation,
                            uint32_t epoch, uint32_t route)
{
    if (rx_trace.state != RX_TRACE_ACTIVE || rx_trace.invalid || rx_trace.fault[0])
        return;
    rx_trace.fault[0] = code;
    rx_trace.fault[1] = counts;
    rx_trace.fault[2] = generation;
    rx_trace.fault[3] = epoch;
    rx_trace.fault[4] = route;
}

void plat_usb_rx_trace_retirement(uint32_t reason, uint32_t count, uint32_t generation,
                                 uint32_t epoch, uint32_t age)
{
    if (rx_trace.state != RX_TRACE_ACTIVE || rx_trace.invalid ||
        (rx_trace.retirement[0] && rx_trace.retirement[2] == generation))
        return;
    rx_trace.retirement[0] = reason;
    rx_trace.retirement[1] = count;
    rx_trace.retirement[2] = generation;
    rx_trace.retirement[3] = epoch;
    rx_trace.retirement[4] = age;
}

void plat_usb_rx_trace_decision(uint32_t serial, uint32_t delta, uint32_t period,
                               uint32_t age, uint32_t since)
{
    if (rx_trace.state != RX_TRACE_ACTIVE || rx_trace.invalid ||
        !rx_trace.reject_valid || rx_trace.reject_serial != serial || rx_trace.decision_valid)
        return;
    rx_trace.decision[0] = delta;
    rx_trace.decision[1] = period;
    rx_trace.decision[2] = age;
    rx_trace.decision[3] = since;
    rx_trace.decision_valid = 1;
}

unsigned plat_usb_rx_trace_query(unsigned op, uint32_t nonce, uint32_t ordinal,
                                 uint32_t route, int stopped_follow, uint32_t *words)
{
    usb_rx_trace_edge edge;
    if (op == 4) {
        if (!stopped_follow || mi_r != mi_w || cc_ingress_panic ||
            !usb_rx_trace_arm(&rx_trace, nonce, route))
            return 0;
    } else {
        if (rx_trace.nonce != nonce || rx_trace.route != route || rx_trace.invalid)
            return 0;
        if (op == 5 && (!stopped_follow || mi_r != mi_w || cc_ingress_panic ||
                        !usb_rx_trace_seal(&rx_trace, nonce, route)))
            return 0;
    }
    words[0] = USB_RX_TRACE_ABI;
    words[1] = nonce;
    if (op == 9) {
        if (rx_trace.state != RX_TRACE_SEALED)
            return 0;
        words[2] = rx_trace.decision_valid;
        for (unsigned i = 0; i < 4; ++i)
            words[3+i] = rx_trace.decision_valid ? rx_trace.decision[i] : 0;
        return 7;
    }
    if (op == 8) {
        if (rx_trace.state != RX_TRACE_SEALED)
            return 0;
        for (unsigned i = 0; i < 5; ++i) {
            words[2+i] = rx_trace.fault[i];
            words[7+i] = rx_trace.retirement[i];
        }
        return 12;
    }
    if (op == 7) {
        if (!usb_rx_trace_read(&rx_trace, ordinal, &edge))
            return 0;
        words[2] = ordinal;
        words[3] = edge.tick;
        words[4] = edge.serial;
        words[5] = edge.cell;
        return 6;
    }
    if (op != 4 && rx_trace.state != RX_TRACE_SEALED)
        return 0;
    words[2] = rx_trace.state;
    words[3] = route;
    words[4] = rx_trace.total;
    words[5] = usb_rx_trace_oldest(&rx_trace);
    words[6] = rx_trace.fingerprint;
    words[7] = rx_trace.dropped;
    words[8] = rx_trace.reject_valid;
    words[9] = rx_trace.reject_valid ? rx_trace.reject_serial : 0;
    words[10] = rx_trace.reject_valid ? rx_trace.reject_tick : 0;
    words[11] = rx_trace.reject_valid ? rx_trace.reject_generation : 0;
    words[12] = rx_trace.reject_valid ? rx_trace.reject_epoch : 0;
    return 13;
}
