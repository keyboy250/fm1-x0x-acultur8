# 3loomin8 0.2.53-nextv04

[Felucca](https://github.com/hugelton/Felucca) › [FM-1 X0X](https://github.com/charlesvestal/fm1-x0x) › [3loomin8 source](https://github.com/keyboy250/fm1-x0x-acultur8/tree/v0.2.53-nextv04)

[Windows ZIP r01](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.53-nextv04/3loomin8-0.2.53-nextv04-download-r01.zip) · [SHA-256](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.53-nextv04/3loomin8-0.2.53-nextv04-download-r01.zip.sha256) · [Release guide and emulator](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.53-nextv04/) · [Acultur8 promo](https://acultur8.com/3loomin8.html)

This release adds longer phrases, loop-aware variation, and note-named pitch LFO limits to the standalone firmware for the M-VAVE FM-1.

- **128-step patterns.** Edit and play drum and synth lanes through step 128. HOME copy and clear include the extended steps. Up to eight patterns in a project can store events above step 64. Older project files still open. Save a backup before using extended steps, which require the new project format.
- **NATRL loop variation.** Introduce changes on a repeating cycle and restrict them to the end of the pattern. On the FM-1 test, P32 kept the saved kick on step 128 for three passes. The fourth pass added hits at 122, 123, and 126 while keeping step 128.
- **Fixed Notes and Follow Key.** Set absolute pitch LFO limits or choose scale degrees and an octave that move with the project key. Fixed Notes held A♯3–A♯5 through a D minor to E minor change, while Follow Key shifted D3–D5 to E3–E5.
- **909 audio under load.** The second FM-1 recorded USB audio through 1,760 note attacks across 11 voices with zero missing frames or discontinuities in the captured run.

The second FM-1 verified HOME and all 62,492 settings bytes after the upgrade from 0.2.49. The saved P32 kick on step 128 survived reboot and playback wrapped to step 1. The pitch hardware check covered limits and settings with transport stopped.

External-clock **Follow remains experimental**. For internal transport, use **GLO → MIDI → CLOCK IN → Off**. Pitch LFO **Follow Key** uses the project key and scale.

Start with the [Windows upgrade guide](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.53-nextv04/README.md) and the [feature guide](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.53-nextv04/preview/docs/). The 128-bar song template and [MIDI audition controls](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.53-nextv04/MIDI-AUDITION.md) remain available.

The Windows bundle upgrades 0.2.49 to 0.2.53. For 0.1.94, follow **0.1.94 → 0.2.45 → 0.2.46 r03 → 0.2.48 → 0.2.49 → 0.2.53**. The 0.2.49 bundle supplies the 0.2.48 bridge.
