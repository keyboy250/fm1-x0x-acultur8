# 3loomin8 0.2.53-nextv04 for Windows

This firmware is for the M-VAVE FM-1. External-clock **Follow remains experimental**. For standalone playback, stop the FM-1 and set **GLO → MIDI → CLOCK IN → Off**.

## 1. Find your starting version

| Installed version | Next step |
| --- | --- |
| 0.1.94 | Install [0.2.45-clockinv01](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.45-clockinv01). |
| 0.2.45-clockinv01 | Install [0.2.46-stripfrontv01 Windows bundle r03](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.46-stripfrontv01/3loomin8-0.2.46-stripfrontv01-download-r03.zip). |
| 0.2.46-stripfrontv01 or 0.2.48-songtemplatev01 | Follow the [0.2.49 Windows instructions](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.49-songauditionv01). The 0.2.49 bundle supplies the 0.2.48 bridge for units on 0.2.46. |
| 0.2.49-songauditionv01 | Use this r01 bundle. |
| 0.2.53-nextv04 | The target firmware is already installed. |

The full supported path is **0.1.94 → 0.2.45 → 0.2.46 r03 → 0.2.48 → 0.2.49 → 0.2.53**. Start at your installed version. Contact support for a version outside the table.

## 2. Prepare

Use 64-bit Windows, Node.js 22 or newer, and Python 3 with `python-rtmidi`. Back up your projects and settings using the instructions for your installed version and keep the backup with that unit. Verify the ZIP with `Get-FileHash -Algorithm SHA256` and its accompanying `.sha256` file, then extract it.

Connect one FM-1 directly to USB. Keep the same cable and port throughout. Leave the unit on HOME, stop playback, turn MASTER fully down, and switch REC off. Close your DAW, MIDI relay, and browser sessions using the FM-1 MIDI ports.

## 3. Inspect and install

Run these commands in PowerShell from the root of the extracted ZIP. If Python is outside PATH, append `--python "C:\path\to\python.exe"` to each command.

```powershell
node .\windows\fm1-updater.mjs inspect .\firmware\x0x-0.2.53-nextv04.fwsc
node .\windows\fm1-updater.mjs install .\firmware\x0x-0.2.53-nextv04.fwsc
```

Inspect should report `FM-1_9000249` → `FM-1_9000253`. Check this and the USB route before typing `INSTALL`. Keep power and USB stable while the FM-1 reboots. Wait for `FIRMWARE_IDENTITY_VERIFIED`, then confirm HOME and check your saved phrases before you resume playback.

## 4. Projects and recovery

Open older projects normally and keep a pre-upgrade copy before saving a long pattern. A project saved with extended steps requires a build that understands the new format. See the [feature guide](FEATURE-GUIDE.md) for the eight-pattern limit on stored events after step 64.

If an installer stops, keep the cable in place and retain the installer message, FM-1 screen state, and `%LOCALAPPDATA%\3loomin8\firmware-updates`. An incomplete update can hold a subsequent attempt for recovery. Preserve the journal and obtain recovery instructions for your build and your unit’s backup. The [0.2.45 recovery reference](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.45-clockinv01/preview/docs/recovery.html) documents the earlier procedure.

See [Release notes](RELEASE-NOTES.md), [Feature guide](FEATURE-GUIDE.md), [MIDI audition](MIDI-AUDITION.md), and [Corresponding source](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.53-nextv04).
