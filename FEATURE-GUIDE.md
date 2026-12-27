# 3loomin8 0.2.56 feature guide

## Edit a 128-step pattern

Stop playback, select the active pattern and part, and open **SEQ**. Use the lane’s length control to extend it to 128. Use **OCT+** and **OCT−** to page through the steps. For drums, select a voice and use the white keys to toggle steps. At **STEPS 113–128**, the last white key controls step 128. Use a scratch pattern or a backup for your first save and reopen test.

Up to eight patterns in a project can hold events above step 64, shared across the drum and synth lanes of each pattern. Patterns that use extended settings require a compatible firmware to reopen them. Preserve your original copies if you use an earlier build as well.

## Add variation to the end of every fourth loop

From the selected drum voice, press **ARP** to reach **VARIATION**. For a starting point use **EVERY 4**, **CHANGE 8**, **LOCK BOTH**, and **SEED 1**. Press **ARP** to reach **VAR OPTIONS** and choose **MODE ADD**, **SHAPE NATRL**, and **RANGE LAST16**. Press **OCT+**, then confirm with **SEL**. Start the pattern and listen through at least four full loops. Existing steps and the seed influence the result. To disarm the runtime variation, use **OCT−** and confirm with **SEL**.

## Choose how pitch limits follow the project

Select **303 A** or **303 B** with **ALGORITHM**, press **EDIT**, then use **SEL** to open **MORE → MODULATION**. Use **SELECT** to reach **PITCH LFO**. Choose the mode and LFO source, then move to the next page, **PITCH LIMIT**, to set the bounds. Enable modulation for playback and adjust the LFO for the part you are using.

| Mode | What the limits represent |
| --- | --- |
| **LEGACY** | The original pitch modulation behavior. |
| **FIXED** | Absolute notes such as A♯3–A♯5. The bounds stay fixed when the song key changes. |
| **KEY** | Scale degrees and an octave referenced to the song key. Degrees 1–15 at octave 3 span D3–D5 in D Aeolian and E3–E5 in E Aeolian. |

To change the project key and scale, open **SONG** from HOME, press **SEL**, and find **KEY** and **SCALE**. For minor, choose **AEOLIAN**. External-clock Follow remains experimental and has its own controls under GLO.

## Audition a pattern or play the arrangement

Stop before switching between SEQ and SONG. Press PLAY in SEQ or EDIT to loop the selected pattern. From SONG, select a block and press PLAY to run the arrangement. On SONG, turn SELECT between the Block page and the four pattern assignments. Active Block follows playback.

## Browser emulator

Open the versioned preview through a local HTTP server or a hosted release page. It starts silent with physical MIDI unavailable. Use the emulated FM-1 front panel for the new pattern and modulation controls. The separate browser lane editor continues to cover the original 64 steps. The emulator uses simulated timing.

```powershell
python -m http.server 8765 --bind 127.0.0.1
```

Run that command from `outputs/fm1-0.2.56-release-review-r02` and open `http://127.0.0.1:8765/pages/`.
