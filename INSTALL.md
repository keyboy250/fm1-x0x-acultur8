# 3loomin8 0.2.56-patternv01 for Windows

For the M-VAVE FM-1. External-clock **Follow remains experimental**. For standalone playback, stop the FM-1 and set **GLO → MIDI → CLOCK IN → Off**.

## Find your starting version

| Installed version | Next step |
| --- | --- |
| 0.1.94 | Install [0.2.45-clockinv01](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.45-clockinv01). |
| 0.2.45-clockinv01 | Install [0.2.46-stripfrontv01 Windows bundle r03](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.46-stripfrontv01/3loomin8-0.2.46-stripfrontv01-download-r03.zip). |
| 0.2.46-stripfrontv01 or 0.2.48-songtemplatev01 | Follow the [0.2.49 Windows instructions](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.49-songauditionv01). That bundle supplies the 0.2.48 bridge. |
| 0.2.49-songauditionv01 | Install [0.2.53-nextv04](https://github.com/keyboy250/fm1-x0x-acultur8/releases/tag/v0.2.53-nextv04). |
| 0.2.53-nextv04 | Start with the 0.2.54 bridge below. |
| 0.2.54-copyv01 | Start with the 0.2.55 bridge below. |
| 0.2.55-blockviewv01 | Start with the 0.2.56 installer below. |
| 0.2.56-patternv01 | The target firmware is already installed. |

The supported path is **0.1.94 → 0.2.45 → 0.2.46 r03 → 0.2.48 → 0.2.49 → 0.2.53 → 0.2.54 → 0.2.55 → 0.2.56**. Start at your installed version. Contact support for a version outside the table.

## Prepare

Use 64-bit Windows, Node.js 22 or newer, and Python 3 with `python-rtmidi`. Back up your projects and settings and keep the backup with that unit. Compare the ZIP's `Get-FileHash -Algorithm SHA256` output with the accompanying `.sha256` file, then extract it.

Connect one FM-1 directly to USB and use the same cable and port throughout. Leave the unit on HOME, stop playback, turn MASTER fully down, and switch REC off. Close your DAW, MIDI relay, and browser sessions using the FM-1 MIDI ports.

## Inspect and install

Run the applicable commands in PowerShell from the extracted ZIP root. If Python is outside PATH, append `--python "C:\path\to\python.exe"` to each command.

### 0.2.53 → 0.2.54

```powershell
node .\upgrade-0.2.54\fm1-updater.mjs inspect .\firmware\x0x-0.2.54-copyv01.fwsc
node .\upgrade-0.2.54\fm1-updater.mjs install .\firmware\x0x-0.2.54-copyv01.fwsc
```

### 0.2.54 → 0.2.55

```powershell
node .\upgrade-0.2.55\fm1-updater.mjs inspect .\firmware\x0x-0.2.55-blockviewv01.fwsc
node .\upgrade-0.2.55\fm1-updater.mjs install .\firmware\x0x-0.2.55-blockviewv01.fwsc
```

### 0.2.55 → 0.2.56

```powershell
node .\windows\fm1-updater.mjs inspect .\firmware\x0x-0.2.56-patternv01.fwsc
node .\windows\fm1-updater.mjs install .\firmware\x0x-0.2.56-patternv01.fwsc
```

Inspect must report the expected source and target firmware identities for the step (`9000253 → 9000254`, `9000254 → 9000255`, or `9000255 → 9000256`). Check those identities and the USB route before typing `INSTALL`. Keep power and USB stable while the unit reboots. At each step, wait for `FIRMWARE_IDENTITY_VERIFIED`, confirm HOME, and check your saved phrases before continuing.

## Projects and recovery

Keep a pre-upgrade copy of your projects. Extended steps require a build that understands their format. See the [feature guide](FEATURE-GUIDE.md).

If an installer stops, keep the cable in place and retain its message, the FM-1 screen state, and the files in `%LOCALAPPDATA%\3loomin8\firmware-updates`. An incomplete update can hold subsequent attempts for recovery. Keep the journal files and obtain recovery instructions for your build and unit backup. See the [0.2.45 recovery reference](https://keyboy250.github.io/fm1-x0x-acultur8/release/0.2.45-clockinv01/preview/docs/recovery.html) for the earlier procedure.

See the [release notes](RELEASE-NOTES.md), [MIDI audition guide](MIDI-AUDITION.md), and [corresponding source](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.56-patternv01/3loomin8-0.2.56-patternv01-download-r02.zip). Corresponding source for the [0.2.54](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.56-patternv01/3loomin8-0.2.56-patternv01-download-r02.zip) and [0.2.55](https://github.com/keyboy250/fm1-x0x-acultur8/releases/download/v0.2.56-patternv01/3loomin8-0.2.56-patternv01-download-r02.zip) bridges is included.
