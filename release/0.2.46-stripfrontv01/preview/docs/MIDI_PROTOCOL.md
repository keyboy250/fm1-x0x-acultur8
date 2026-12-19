> 0.1.95 release review. The browser release uses the matching 0.1.95 browser core. See [0.1.95 release notes](release-notes.html).

## Addressing and context
User-facing MIDI channels are1–16; status nibbles are0–15. Current Euclidean/LFO NRPN uses channel16. Select parameter with CC99(MSB) then98(LSB). Send CC6(Data Entry MSB); CC38 optionally refines the LSB. The coarse value can apply before the fine message: do not promise an atomic pair.
NRPN4095 selects pattern index0–31, with data14 scaled round(data14*31/16383). Voice fields use4096+voiceIndex*64+field, with the selected pattern owned by that input source. Select the pattern first, then send a fresh CC99/98 voice-field selection; the target pattern is captured at selection. Channels/route retirement reset parser context. RPN selectors100/101 cancel this parser's selection.
Field values use lo+round(data14*(hi-lo)/16383), not raw canonical integers. For a desired canonical value, encode round((value-lo)*16383/(hi-lo)), then split into MSB/LSB. Example: PS-808 kick voice11 Hits field1 uses NRPN4801; CC99=37,CC98=65. For Hits4 in0–64, data14=1024, so CC6=8,CC38=0. This example edits state if sent: documentation only, not an instruction to transmit during this protected session.
Fields0–32 are Euclidean/four independent LFO settings. Fields33–38 exist only for Synth1/2 staggered mutation. Other holes within a64-wide stride are reserved. Direct staggered CC110–115 on channels15/16 target the current synth pattern; explicit NRPN pattern selection is clearer when preparing saved pattern automation.
## Ranges and labels
Shapes0–5 mean Square,Saw,Stepped,Sine,Triangle,Rounded square. Period1–64 means bars,65–68 means half/quarter/eighth/sixteenthbar. Phase0–255 spans a cycle. Length bounds differ from hits/rotation. Rate values are identifiers or allowed-rate positions depending on context; consult policy rather than assuming linear musical tempo. Levels2–16 is rounding for Rounded square.
Staggered cadence indices0–5 mean1,2,4,8,16,32bars; rhythm/notes amount indices0–7 mean0,5,10,15,25,40,60,100percent. Order0 alternates rhythmthen notes;1 reverses it. RESET is transient, not a stored configuration field.
## Acceptance and legacy registry
All804 named NRPN entries below are generated from current source bounds and canonical voice ordering. Local control tests are retained; real Reason automation coverage is not implied. Busy, write-protected or nonnative control mode may refuse writes. No send button or device API exists in this guide.
The complete803-row CC registry is included separately with current source hashes. The documentation tool now explicitly accounts for all75UI references, including R_LEVOICE and panel-only R_FINECLICKS. Four display names follow PS-808/PS-909; numeric addresses, ranges and contexts are unchanged. Unknown, missing, duplicate and reordered UI references still refuse. Retired sampler/browser-only/reserved entries remain labelled; optional14bit proposals remain proposals. This is source coverage, not complete physical MIDI or Reason automation acceptance.

## 0.1.95 Follow diagnostics

The read-only command 55 operation 3 is documented in the [first-reject protocol](first-reject-protocol.md). The retained musical CC and NRPN mappings below the release scope remain unchanged.
