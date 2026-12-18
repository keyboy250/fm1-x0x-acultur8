# 3loomin8 0.2.45-clockinv01 · standalone release

This release focuses on drum and synth playback using the FM-1’s own tempo.
External-clock Follow is experimental. Windows rollback and UBOOT application recovery were verified on the test FM-1. Use the backup made for your own unit.

## Play standalone while Reason sends clock

With the FM-1 stopped, open **GLO → MIDI → CLOCK IN** and choose **Off**.
This setting applies until reboot, when it defaults to On. **CLOCK OUT** is separate.

## Reason settings for experimental Follow

Set **CLOCK IN** to **On**. In Reason, turn on **Send Clock** in the transport and enable
all three **Settings → Sync** options.

- Send MIDI Clock while Sequencer is Stopped
- Send Song Position Pointer
- Send Stop/Continue when Repositioning

The FM-1 uses clock and transport messages. USB Song Position Pointer does not move its playhead.
