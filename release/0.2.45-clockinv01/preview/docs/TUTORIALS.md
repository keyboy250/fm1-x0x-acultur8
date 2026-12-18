> 0.1.95 release review. The browser release uses the matching 0.1.95 browser core. See [0.1.95 release notes](release-notes.html).

# Dedicated tutorial draft: independent voices and live Euclidean rhythm

Current-release lesson scaffold, not a completed physical tutorial. Final qualified screens and exact navigation remain pending. Do not load or edit a device from these instructions during offline preparation.

1. **Read the scope.** Identify pattern, PS-808/PS-909 and voice. Show whether the displayed sequence LENGTH belongs to the kit or an independent voice. Explain that EXPAND is a format/storage upgrade; use a protected approved test copy.
2. **Demonstrate independence.** On the approved independent-voice copy, set BD sequence LENGTH 32 and CP LENGTH 5. Revisit both values, change CP only and verify BD stays 32. Do not select an existing phrase slot on the assumption it is empty. At equal step rates, explain the repeating 32-versus-5 cycle relationship.
3. **Check linked rate controls.** The selected voice's SEQ and EDIT rate policy should agree in both directions, including GLOBAL inheritance. Visit another voice to verify isolation. Capture the actual final labels rather than proposed control names.
4. **Compare the base pattern and overlay.** Select Euclidean PLAY MODE and show HITS/LENGTH/ROTATE/RATE separately from the base sequence. Change hits while playing only in a separately guided low-volume step. Return to PATTERN and verify the original notes/gates are intact.
5. **Demonstrate independent LFOs.** Start with all off; vary hits only, then length, rotation and rate separately. Show distinct periods/phases/ranges and the waveform's OFF/HELD/RUN state. Demonstrate that equal endpoints hold a value and that rounding changes the Rounded square shape without changing other voices.
6. **Prove recall under separate approval.** Read all settings, approve the disposable Save/reboot test, then verify exact expected fields after normal boot. Keep original source phrases and P5 protected. Undo/Redo and migration/recovery are separate cases, not implied by recall.

## Evidence to attach before marking this lesson complete

- Final-version screen captures with correct kit/voice names and page navigation.
- Exact BD32/CP5 and linked-rate readbacks plus observed cycle behavior.
- Byte comparison proving original steps/locks and unrelated patterns unchanged.
- Per-pattern/per-voice independent-LFO recall receipt and scoped recovery result.
- Current CC/NRPN reference links; identify tested versus source-only claims.



## Live Euclidean overlay
1. Identify pattern and voice; read PLAY MODE and original steps before changing anything.
2. On a protected copy in a separately approved trial, compare PATTERN and EUCLIDEAN.
3. Vary HITS, LENGTH, ROTATE and RATE one at a time; distinguish overlay LENGTH from stored sequence LENGTH.
4. Return to PATTERN and verify the original notes/gates remain. A changed rhythm is not proof that steps were overwritten.
Checkpoint: exact current-page screenshots and physical restore/recall evidence remain pending.

## Independent LFOs and rounded shapes

In a disposable browser project, change one live Euclidean or LFO field and read it back. Use Undo project edit, read again and verify the previous value; use Redo project edit and verify the new value. Select another voice to check isolation. A new edit after Undo discards the old Redo branch. Do not Save or restart as part of this history check. Physical trials need their own approval, preserved live settings and backups.

In 0.1.91, live Euclidean and independent LFO parameter edits use shared project Undo/Redo. Stop playback and turn REC off before using the history controls. Each admitted field update is one entry; coarse and fine NRPN data messages can create separate updates. History spans voices and panels, so it acts on the last project edit rather than only the selected voice. It is bounded and temporary, and does not survive loading or rebooting. Undo/Redo does not save. Returning PLAY MODE to PATTERN restores the stored rhythm without undoing the LFO settings. Older 0.1.89 firmware lacks this live-field history support.

For a disposable browser trial, commit each edited number and press Read settings before Save. Verify the engine readback rather than only the number visible while typing. Confirm any Save prompt, wait for browser storage acknowledgement, then reload and compare. This is a browser-only procedure; do not apply it to a connected FM-1 without separate approval.

1. Observe all four LFO enable states before editing.
2. On a protected copy, enable Hits only; vary its period/range while confirming Length/Rotation/Rate settings stay unchanged.
3. Compare Square and Rounded square, then rounding2 and16. Compare equal endpoints against a varying range.
4. Observe OFF/HELD/RUN waveform/cursor status separately from audible and MIDI output.
5. Verify the same voice in another pattern retains distinct settings. Save/reboot recall requires separate approval.
Checkpoint: do not promote a source/UI demonstration into persistent-device acceptance.

## HOME filter fine adjustment
1. Read the existing filter value and GLO FINE CLICKS before a reversible trial.
2. On HOME, hold SEL and adjust KNOB3; confirm FINE without opening a menu.
3. At1/2/5/10 clicks per value, compare slower movement through existing values.
4. Release SEL and verify HOME remains. Restore the original setting without Save.
Checkpoint: no extra audible resolution is claimed; preserve REC and source-pattern state.

## Staggered rhythm/note mutation
1. Use a protected synth phrase and identify the pattern and Synth1/Synth2.
2. In a scoped trial, choose mutation enable, cadence, rhythm amount, notes amount and order.
3. Listen across enough cadence boundaries to distinguish rhythm changes from note changes.
4. Stop and compare original phrase data; generated playback is not a committed rewritten sequence.
Checkpoint: MIDI mapping and physical automation coverage are separately labelled; RESET is transient, not a stored phrase replacement.

## Read-only imported checkpoint comparison

An autosave that needs format-upgrade confirmation can refuse without writing and mark the saved checkpoint unverified. The complete live dump remains available, but saved-checkpoint comparison refuses. This is not proof that the saved phrases changed. Preserve live edits and diagnostics; do not automatically Save or restart to clear the warning. Any device Save, conversion or recovery needs its own approved plan.

1. Import a complete verified checkpoint and a complete live dump from the same supported identity/schema.
2. Check named differences and raw validity. Static imports never become live physical-device telemetry.
3. Verify the corrected PS-808 cowbell/cymbal/open-hat/closed-hat order.
4. Refuse wrong versions, incomplete captures and nonmatching checkpoints rather than assuming no changes.
Checkpoint: reading/importing comparison files need not start the emulator, audio or MIDI and does not Save a project.

## Reason clock and protected testing
1. Use an empty test song, one clock destination and recorded original Sync options.
2. Begin stopped, MASTER down and with other clock generators off; refresh physical readiness.
3. In a separately agreed test, distinguish Start, Stop, Continue, clock loss, clock-only return and explicit recovery.
4. Restore original Reason settings and firmware clock role; finish stopped and compare settings.
Checkpoint: the inherited clock-return burst/overflow and reconnect cases remain open. Do not repeat failed trials or change hardware based only on this lesson.