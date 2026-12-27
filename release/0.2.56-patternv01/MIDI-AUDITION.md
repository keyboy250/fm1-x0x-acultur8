# 3loomin8 0.2.53-nextv04 MIDI audition

The firmware provides a read-only audition status reply and guarded USB MIDI controls. The 128-bar cue table is read directly during playback. The audition can run while autosave is enabled because it does not create or edit a project song, and project saves are held while it runs.

## MIDI map

| Direction | Message | Behavior |
| --- | --- | --- |
| Host to FM-1 | `F0 7D 46 4C 38 01 token F7` | Request status. The token is a 7-bit request ID. |
| Host to FM-1 | Channel 16, CC 117, value 127 | Arm for five seconds. Requires FULL CC mode, HOME without a dialog, clean project, stopped internal transport, REC off, MASTER down, and a connected USB MIDI route. |
| Host to FM-1 | Channel 16, CC 118, value 127 | Consume the arm, recheck the guards, and start at bar 1. |
| Host to FM-1 | Channel 16, CC 119, value 127 | Disarm or stop. USB only. The physical PLAY button also stops the audition. |

The first three CC bytes are `BF 75 7F`, `BF 76 7F` and `BF 77 7F`. These assignments are specific to USB channel 16. The audition ignores incoming performance and transport traffic and holds project Save and load until stopped. The second synth and drum patterns remain the project's existing data. Time-based edits such as automatic note mutation and motion recording are suppressed during the pass. The audition uses internal musical bars and returns to P1 after P18's bar 128. It restores the pre-audition pattern selection and song runtime on Stop.

## Status response

The response echoes the token and includes firmware ID, screen and overlay, autosave, dirty flag, playback and REC, armed and audition flags, audition row and bar, completed loops, active pattern, existing song length, and transport epoch. HOME has view ID 0. The audition uses one virtual row per bar. The bar and row are zero while the audition is stopped. The loop count stays readable after Stop until a new audition starts.

After the header come ABI 1, token, and status. Success contains a count of 15 and 15 little-endian 7-bit-packed unsigned words. The CRC-32 covers the manufacturer byte through the last payload byte and is packed as five more 7-bit bytes before F7. [Node codec](midi-audition.mjs)

## Cue sheet

| Bars | Pattern | Length |
| --- | --- | ---: |
| 1–8 | P1 | 8 |
| 9–16 | P2 | 8 |
| 17–23 | P2 hold | 7 |
| 24–27 | P3 | 4 |
| 28–31 | P4 | 4 |
| 32–43 | P5 | 12 |
| 44–47 | P6 | 4 |
| 48–59 | P7 | 12 |
| 60–62 | P8 | 3 |
| 63 | P9 pickup | 1 |
| 64–75 | P10 | 12 |
| 76–79 | P11 | 4 |
| 80–91 | P12 | 12 |
| 92–95 | P13 | 4 |
| 96–107 | P14 | 12 |
| 108–111 | P15 | 4 |
| 112–123 | P16 | 12 |
| 124–127 | P17 | 4 |
| 128 | P18 turnaround | 1 |

The cue sheet uses one-based bars. Holding P2 through bar 23 preserves the P3 cue at 24. Giving P9 one bar takes one bar from P8 and preserves the P10 cue at 64. P18 is a one-bar turnaround back to P1.
