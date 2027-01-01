# 3loomin8 0.2.62-drumlevelv01 for Windows · r01

For the M-VAVE FM-1. This bundle upgrades **0.2.61-freezeundov01 (FM-1_9000261)** to **0.2.62-drumlevelv01 (FM-1_9000262)**. If your unit runs another version, use the documented upgrade path for that version before using this installer.

## Prepare

Use 64-bit Windows, Node.js 22 or newer, and Python 3 with `python-rtmidi` installed. Back up the unit's projects and settings using the procedure for its current firmware. Compare the ZIP's SHA-256 with the companion file before extracting it.

```powershell
Get-FileHash -Algorithm SHA256 .\3loomin8-0.2.62-drumlevelv01-download-r01.zip
```

Connect one FM-1 directly to USB. Stop playback, return to HOME, turn MASTER fully down, and turn REC off. Resolve any unsaved edits before the upgrade. Close the DAW, MIDI relay, and browser sessions that use the FM-1 ports.

## Inspect and install

Run these commands in PowerShell from the extracted folder. Append `--python "C:\path\to\python.exe"` to either command if needed.

```powershell
node .\windows\fm1-updater.mjs inspect .\firmware\x0x-0.2.62-drumlevelv01.fwsc
node .\windows\fm1-updater.mjs install .\firmware\x0x-0.2.62-drumlevelv01.fwsc
```

Check that Inspect shows **9000261 → 9000262** and the expected USB port before running Install and typing `INSTALL`. Keep the device powered and the same cable connected through reboot. After `FIRMWARE_IDENTITY_VERIFIED`, confirm HOME and check your saved phrases.

If the installer reports an interruption, keep the device connected and retain the message and logs in `%LOCALAPPDATA%\3loomin8\firmware-updates`. Leave the journal intact and use the recovery instructions for your firmware and unit backup.

**External-clock Follow remains experimental.** For standalone playback, stop the FM-1 and set **GLO → MIDI → CLOCK IN → Off**.

See the [drum Level tutorial](FEATURE-GUIDE.md), [release notes](RELEASE-NOTES.md), and [corresponding source](https://github.com/keyboy250/fm1-x0x-acultur8/tree/v0.2.62-drumlevelv01).
