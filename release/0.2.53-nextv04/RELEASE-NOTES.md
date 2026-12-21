# 3loomin8 0.2.53-nextv04

This release adds longer phrases, loop-aware variation, and note-named pitch LFO limits to the standalone firmware for the M-VAVE FM-1.

- **128-step patterns.** Edit and play drum and synth lanes through step 128. HOME copy and clear include the extended steps. Up to eight patterns in a project can store events above step 64. Older project files still open. Save a backup before using extended steps, which require the new project format.
- **NATRL loop variation.** Introduce changes on a repeating cycle and restrict them to the end of the pattern. On the FM-1 test, P32 kept the saved kick on step 128 for three passes. The fourth pass added hits at 122, 123, and 126 while keeping step 128.
- **Fixed Notes and Follow Key.** Set absolute pitch LFO limits or choose scale degrees and an octave that move with the project key. Fixed Notes held A♯3–A♯5 through a D minor to E minor change, while Follow Key shifted D3–D5 to E3–E5.
- **909 audio under load.** The second FM-1 recorded USB audio through 1,760 note attacks across 11 voices with zero missing frames or discontinuities in the captured run.

The second FM-1 verified HOME and all 62,492 settings bytes after the upgrade from 0.2.49. The saved P32 kick on step 128 survived reboot and playback wrapped to step 1. The pitch hardware check covered limits and settings with transport stopped.

External-clock **Follow remains experimental**. For internal transport, use **GLO → MIDI → CLOCK IN → Off**. Pitch LFO **Follow Key** uses the project key and scale.

Start with the [Windows upgrade guide](README.md) and the [feature guide](FEATURE-GUIDE.md). The 128-bar song template and [MIDI audition controls](MIDI-AUDITION.md) remain available.
