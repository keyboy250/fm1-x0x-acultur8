# 3loomin8 0.2.56-patternv01 · Windows bundle r02

## Pattern and song playback

- **Loop the pattern you are editing.** Stop the song, select your pattern on HOME, open SEQ or EDIT, and press PLAY. The current pattern selections loop with the song arrangement inactive.
- **Play the arrangement from SONG.** Open SONG, select the starting block, and press PLAY. Active Block follows playback and shows a dash after STOP. Pattern audition leaves the saved arrangement intact.
- **Find block controls on two pages.** Page 1 shows Block, Bars × repeats, and Active Block. Turn SELECT to Page 2 for the 808, 909, Synth 1, and Synth 2 pattern assignments. Active Block is a playback readout.
- **Confirm before overwriting a long pattern.** HOME copy recognizes destination patterns with events after step 64, including a destination containing only step 128. Hold SAVE and tap the destination key, then use SEL to confirm an overwrite or HOME to cancel.

## Upgrade and emulator

The Windows ZIP includes the two bridge installers for **0.2.53 → 0.2.54 → 0.2.55 → 0.2.56**. Follow the [Windows guide](README.md) for older firmware and verify HOME and your saved phrases after each reboot.

The browser emulator starts silent, uses simulated timing, and keeps physical MIDI unavailable. Its FM-1 panel exposes 128-step editing, NATRL, and the Fixed Notes and Follow Key pitch-LFO modes.

External-clock **Follow remains experimental**. For standalone playback, set **GLO → MIDI → CLOCK IN → Off** while the unit is stopped.
