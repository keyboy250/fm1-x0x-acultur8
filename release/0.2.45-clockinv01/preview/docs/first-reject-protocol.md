# Private first-reject readback

Request: `F0 7D 46 4C 37 01 TT 03 F7`, where TT is a ticket from 1 through 127. This adds read-only operation 3 to existing command 55; operations 0, 1 and 2 remain byte-compatible. The pure `diagnostic_detail.py` codec opens no ports and is not wired into a live adapter. An older 0.1.94 unsupported reply is recognized explicitly.

The successful reply has 15 canonical uint32 words, each encoded in five 7-bit bytes, followed by the existing CRC32 envelope. Total wire size is 91 bytes. It fits the existing 18-word scratch workspace.

| Word | Meaning |
|---:|---|
| 0 | Protocol 65537 |
| 1 | Firmware 9000195 |
| 2 | Existing first-retirement tag |
| 3–5 | First-event generation, epoch, age in audio samples |
| 6 | Stage in bits 0–7; kernel status 8–15; logical edge index 16–23; 255 means unknown |
| 7 | Recorded count in low 16 bits, pending count in high 16 bits |
| 8–11 | Delta, period, edge age, time since last edge |
| 12–13 | Observed and expected ingress route witnesses |
| 14 | Validity/context flags |

Timing words 8–11 use the native 24 MHz counter and modular uint32 differences. They are distinct from word 5's audio-sample age. Route witnesses reserve zero and encode ingress route plus one; they are not a host MIDI-port identity or performance route ticket.

Stage codes 1–14 are timestamp unavailable, route mismatch, count mismatch, overbatch, disconnected, reference count, reference age, bootstrap count, bootstrap interval, bootstrap age, kernel rejection, zero frames, claim context and claim count. Kernel status retains the existing kernel enum. Logical edge indices can identify a missing later packet; kernel interval/ambiguity detail requires index 0 or 1.

Flags: bit 0 VALID, bit 1 HAS_EDGE, bit 2 CONNECTED, bit 3 ROUTE_MATCH, bit 4 GENERATION_MATCH, bit 5 EPOCH_MATCH, bit 6 SOURCE_MATCH. Context bits report the observed condition, not acceptance.

The first timestamp retirement freezes the detail. Subsequent faults cannot overwrite it. A different first-retirement reason, a mean/gross-gap admission failure, or no parent event leaves VALID clear; callers must ignore detail fields when invalid. The serializer also masks validity unless bound to parent reason 2. Normal explicit new Follow-session entry clears the old latch alongside the existing retirement tag. The new operation supplies no clear/reset function and never writes settings or storage.

The 36-byte diagnostic array is ordinary RAM. Collection uses negative paths only; the old return decisions, committed clock state and positive outputs are differentially tested against 0.1.94. The new read operation is tested for query-side-effect freedom. Target timing cost remains a physical acceptance gate.
