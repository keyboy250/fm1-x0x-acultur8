> 0.1.95 release review. The browser release uses the matching 0.1.95 browser core. See [0.1.95 release notes](release-notes.html).

# Current-release manual

## Scope and first session

Start with a supported unit, protected project and MASTER fully down. Check HOME, selected pattern, REC and transport before playback. Isolate external clocks for an internal test; incoming clock/Stop messages can change transport. Raise volume slowly only after confirming the intended pattern is running. Reading these offline documents never communicates with the FM-1.

## Controls and navigation
HOME identifies pattern and sound context. SELECT navigates pages; KNOB1–4 edit the displayed values. EDIT is sound editing, SEQ is stored sequencing, and ARP includes live Euclidean/LFO pages. Use the actual title and voice on screen rather than a page number from an older version. A selected voice is not proof that the displayed length belongs only to that voice.

## Drum and synth parts
PS-909 and PS-808 each have eleven tracks; Synth 1 and Synth 2 are separate melodic parts. PS-808 combines tom/conga, rim/claves and clap/maracas variants. Cowbell, cymbal, open hat and closed hat retain their canonical order. Legacy MIDI/storage names can retain upstream identifiers for compatibility. Use sound controls and strips for the selected part. RAT is an inherited X0X drive name, not a new branded effect. Do not assume every drum accepts a custom sample because USER1 kick audio is retained.

## Patterns and stored steps
Patterns contain original rhythm and melodic phrases. Playback overlays differ from rewriting steps. Identify the pattern before editing and read it back. Copying, generation, randomization and mutation are distinct scopes; explore them on a disposable copy. Never assume a high-numbered slot is empty. Protect all source phrases, not only a favourite pattern.

## Shared and independent voice timing
In shared-kit timing, changing CP LENGTH can change the kit length also displayed for BD. Independent lane timing provides separate per-pattern/per-voice lengths and rates. EXPAND includes lane-storage/expanded-rate upgrade behavior: it is not an audition toggle. Conversion needs a protected copy and recovery plan. Stored sequence LENGTH differs from Euclidean LENGTH. Equal step rates and different lengths create polymeter. The dedicated tutorial includes BD32/CP5; physical recall remains a separate gate.

## Rate policy and playback mode
RATE MODE governs allowed divisions and inheritance; PLAY MODE chooses PATTERN versus EUCLIDEAN overlay. SEQ and EDIT should agree for the same voice. GLOBAL means inheritance. Straight divisions can generate uneven inter-hit gaps because hits are distributed around a cycle; uneven rhythm alone is not proof of a triplet-rate defect.

## Live Euclidean rhythm
Select voice and pattern, then PLAY MODE, HITS, LENGTH, ROTATE and RATE. The overlay distributes hits and rotates their position. Turning it off returns to the original stored pattern. Changes are adopted at voice boundaries. Recipe/generation controls are distinct from the live playback overlay.

## Four independent parameter LFOs

In 0.1.91, live Euclidean and independent LFO parameter edits use shared project Undo/Redo. Stop playback and turn REC off before using the history controls. Each admitted field update is one entry; coarse and fine NRPN data messages can create separate updates. History spans voices and panels, so it acts on the last project edit rather than only the selected voice. It is bounded and temporary, and does not survive loading or rebooting. Undo/Redo does not save. Returning PLAY MODE to PATTERN restores the stored rhythm without undoing the LFO settings. Older 0.1.89 firmware lacks this live-field history support.

Hits, length, rotation and rate each have enable, shape, period, phase, low/high and levels/rounding settings per pattern and voice. Period indices1–64 mean bars;65–68 mean half/quarter/eighth/sixteenth bar. Phase is0–255. Equal endpoints hold a parameter target, subject to valid range/rate policy. Shapes are Square, Saw, Stepped, Sine, Triangle and Rounded square. Rounding2 is sharp,16 fully rounded; the same field stores stepped levels in Stepped shape. OFF/HELD/RUN cursor status is not external MIDI-delivery proof.

## Synth variation and staggered mutation
Automatic mutation follows playback while retaining original source phrases. Staggered mode alternates rhythm and note changes in its chosen order and cadence. Distinguish generated playback from stored notes and a deliberate commit/copy. Playback-only mutation Follow is separate from external-clock Follow. Source-derived controls are in the MIDI reference; physical coverage is labelled separately.

## Motion, step locks and probability
Knob motion and step locks differ from Euclidean LFOs. Probability can suppress an eligible hit;30 percent does not guarantee exactly three hits in every ten passes. Conditions, accents and slides are distinct contexts. MIDI automation uses explicit pattern/voice/step ownership, not open-page focus. Inherited concepts remain available in the full historical manual, with current scope taking precedence.

## Song and arrangement
Pattern and song/block arrangement are different scopes. Generation, hierarchy and performance views must identify their selected scope. Do not assume requested time-signature or launch-quantization features are shipping. Source support, saved data and observed playback are separate evidence.

## Mixer, effects and HOME filter
Use selected strips and mixer deliberately. For HOME KNOB3 fine movement, hold SEL while adjusting. GLO FINE CLICKS chooses1,2,5 or10 clicks per existing value; this adds slower control, not more audible values. FINE should show during adjustment; releasing SEL afterwards should leave HOME without opening a menu. Exact final navigation must use actual installed labels.

## MIDI, clocks and transport
MIDI input, outgoing notes, clock and observability are separate paths. Use one clock master and explicit destinations; record and restore Reason settings in tests. Start, Stop and Continue are distinct. Ordinary Play/Stop acceptance does not establish Follow clock-loss recovery. Reason clock-return burst/overflow and physical reconnect remain release gates. The browser emulator is not a physical screen mirror.

## Saving, compatibility and recovery

An autosave that needs format-upgrade confirmation can refuse without writing and mark the saved checkpoint unverified. The complete live dump remains available, but saved-checkpoint comparison refuses. This is not proof that the saved phrases changed. Preserve live edits and diagnostics; do not automatically Save or restart to clear the warning. Any device Save, conversion or recovery needs its own approved plan.

Offline tests of the exact packaged engine retained all four independent LFOs across all 24 voices in two patterns after virtual Save and reopen; all 62,492 settings bytes matched. A separate Chrome test verified a limited browser Save/reload case. These results do not establish physical flash persistence, power-loss recovery or target performance.

A clean read-only checkpoint does not prove newly edited data was saved. Save, reboot recall, restore, migration and firmware install are separate operations. Ordinary export may flush unsaved state; it is not assumed read-only. Use exact identity, known-chip checks, two complete current backups and exact rollback before approved persistent trials. Stop on timeout/mismatch rather than saving or rebooting blindly. This manual authorizes none of those operations during the current protected session.

## Browser and imported comparisons
The emulator runs independently. Browser Save is local project storage, not device Save. Imported-dump comparison can use host files without starting the engine, audio or MIDI. Version/schema/checkpoint checks must pass; incomplete data is not an empty project. The corrected client names all24 voices consistently; this label-only fix requires no stored-data migration. A static imported dump is not live hardware state.

## Performance and troubleshooting
Keep audible faults, device counters, retained blocks, stack markers and host timing separate. Private189 owner-reported ten-minute P8 listening was clean with0 dropouts/0 Perf X and unchanged62492 settings bytes. The PC monitor did not complete its ten-minute capture; its cause remains unknown. This is not worst-case headroom proof. Preserve state before changes. On faults/refusals, stop the trial and retain counters/diagnostics.

## Credits and full reference
Based on X0X and Felucca; LICENSE, LICENSING and contributor credits remain. The complete upstream manual, original FAQ versions and diagrams are included as historical reference. No endorsement is implied. Pending hardware, DAW, storage and recovery checks remain explicit in release notes.
