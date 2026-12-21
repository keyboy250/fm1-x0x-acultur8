# 3loomin8 0.2.49-songauditionv01 for Windows

Use this download with the M-VAVE FM-1. External-clock **Follow remains experimental**. For internal playback, set **GLO → MIDI → CLOCK IN → Off** while stopped.

## 1. Find your starting version

| Installed version | Next step |
| --- | --- |
| 0.1.94 | Install [0.2.45-clockinv01](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.45-clockinv01), then 0.2.46 r03. |
| 0.2.45-clockinv01 | Install [0.2.46-stripfrontv01 using Windows bundle r03](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.46-stripfrontv01/3loomin8-0.2.46-stripfrontv01-download-r03.zip). |
| 0.2.46-stripfrontv01 | Run the bundled 0.2.48 bridge below, then 0.2.49. |
| 0.2.48-songtemplatev01 | Go straight to the 0.2.49 step below. |
| 0.2.49-songauditionv01 | You're already on this version. |

This bundle supports the listed upgrade path. A starting version outside the table needs its own verified path.

## 2. Prepare

Use 64-bit Windows, Node.js 22 or newer, and a Python 3 installation with `python-rtmidi`. The commands assume that Python is on PATH. If needed, append `--python "C:\path\to\python.exe"` to each command. Back up projects and settings using the instructions for your current build. Keep all upgrade journals and check HOME and saved phrases after each step.

Connect one FM-1 directly on the same USB port throughout. Keep it on HOME with playback stopped, MASTER down and REC off. Close apps using the MIDI ports. Extract the ZIP before running the installers. Verify the ZIP against the accompanying SHA-256 file using `Get-FileHash -Algorithm SHA256`.

## 3. Upgrade from 0.2.46 to the 0.2.48 bridge

Run from the root of the extracted bundle in PowerShell.

```powershell
node .\upgrade-0.2.48\fm1-updater.mjs inspect .\firmware\x0x-0.2.48-songtemplatev01.fwsc
node .\upgrade-0.2.48\fm1-updater.mjs install .\firmware\x0x-0.2.48-songtemplatev01.fwsc
```

Inspect should report `FM-1_9000246` → `FM-1_9000248`. Type `INSTALL` after confirming the versions and USB route. Wait for `FIRMWARE_IDENTITY_VERIFIED`, confirm HOME and saved phrases, then proceed to 0.2.49.

## 4. Upgrade from 0.2.48 to 0.2.49

```powershell
node .\windows\fm1-updater.mjs inspect .\firmware\x0x-0.2.49-songauditionv01.fwsc
node .\windows\fm1-updater.mjs install .\firmware\x0x-0.2.49-songauditionv01.fwsc
```

Inspect should report `FM-1_9000248` → `FM-1_9000249`. Confirm the same route and wait for `FIRMWARE_IDENTITY_VERIFIED`. Confirm HOME and saved phrases before playing. Keep power and USB stable while either installer runs.

If an installer stops, keep the device and cable in place, record what the screen and installer say, and preserve `%LOCALAPPDATA%\3loomin8\firmware-updates`. An incomplete transaction holds subsequent attempts for recovery. Keep each backup with its original unit. See the [0.2.45 recovery reference](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.45-clockinv01/preview/docs/recovery.html) for the earlier qualified procedure and match any recovery plan to the device's actual build and backup.

See [MIDI-AUDITION.md](MIDI-AUDITION.md) for status, CC controls and the cue sheet. Corresponding source and license notices are included.
