# 3loomin8 0.2.49-songauditionv01

[Windows ZIP r01](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.49-songauditionv01/3loomin8-0.2.49-songauditionv01-download-r01.zip) · [SHA-256](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.49-songauditionv01/3loomin8-0.2.49-songauditionv01-download-r01.zip.sha256) · [Release guide and emulator](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.49-songauditionv01/) · [Acultur8 promo](https://acultur8.com/3loomin8.html)

3loomin8 for the M-VAVE FM-1 adds a 128-bar arrangement template and a USB MIDI audition that runs entirely in RAM. The audition plays the project's existing patterns, with staged changes from P1 through P18. At the end of bar 128 it loops to P1. Use it to hear how the arrangement develops before committing a song.

- **128-BAR INTRO** is available in the empty SONG menu for creating a song that you intend to edit or keep.
- **RAM audition** uses the same arrangement with the project's saved song left intact. Autosave may remain enabled for the audition. On Stop, the prior song runtime and pattern selection are restored.
- **USB MIDI visibility** reports screen, transport, autosave, audition bar, active pattern and completed loops. Guarded controls on USB MIDI channel 16 arm, start and stop the audition.

On the second FM-1 the upgrade booted to HOME, all 128 bars matched the cue table, and bar 1 returned on P1 with autosave enabled. All 62,492 saved settings bytes and the saved checkpoint matched after the audition.

### Windows upgrade

Back up first. The supported chain is **0.1.94 → 0.2.45 → 0.2.46 r03 → 0.2.48 → 0.2.49**. Start from your installed version and follow the README. The 0.2.49 download supplies both the 0.2.48 bridge and the final installer. Stock firmware migration requires separate qualification.

External-clock **Follow remains experimental**. Use **GLO → MIDI → CLOCK IN → Off** for standalone playback. The RAM audition is qualified with internal transport.
