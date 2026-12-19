# Standalone release FAQ

**How do I run the FM-1 by itself?** Stop playback and set **GLO → MIDI → CLOCK IN → Off**.
The FM-1 uses its own tempo and PLAY button. Reason can keep sending MIDI clock.
The setting starts On at boot. **CLOCK OUT** controls the FM-1’s outgoing clock.

**Can I use Reason to control the FM-1?** External-clock Follow remains experimental.
For experimental Reason testing, enable all three Sync options and turn on **Send Clock**
in Reason’s transport. Set the FM-1’s **CLOCK IN** to On.

**Does the emulator qualify physical sync?** The emulator runs the matching standalone core
with simulated timing. Physical clock reception and device recovery are tested separately.

**What can I update from?** The Windows installer targets 0.2.45-clockinv01. Back up
your FM-1 before an update and keep the backup with that unit.

**Where is Strip On/Off?** Press **EDIT** once from HOME. Use the first encoder. Enabling too many strips can cause glitchy audio.
