# Score Sync

Use the matching Hostile Recall build with **Follow TapeSister**. Load the performance score for the same arrangement. Keep live audio connected separately. Set the Hostile Recall input to **Both** for audio modulation plus position, or **TapeSister** for network only.

1. Open HR Network with Ctrl+Alt+N. Choose Local for one computer or enter the receiver's IPv4 address and matching UDP port (default 9011). Apply. For LAN use, enable Network Link on the receiver and allow the sender address.
2. Click **SCORE** to cycle from **OFF** to **GALLERY** for a sequence or **MOSAIC** for one canvas. The selection is saved with the network settings. No HR Send card is required.
3. Press Play in TapeSister. Check the source and position on the receiver, pause across a passage boundary, then resume. Test a stop and a restart. If the position stream stops, Follow holds until fresh snapshots arrive. Choose Free / Cue for manual navigation.

Gallery uses arrangement time including repeats, fades and speed. Mosaic reports the canvas playhead. Match the score to the current running order. A duration warning can indicate that the set changed.

The UI sends OSC `/hr/v1/transport` with six big-endian 32-bit integers (session, sequence, source, playing, position in ms, duration in ms). Source 1 means Gallery and 2 means Mosaic. Zero duration means unknown. Paused snapshots continue. Numbered hit and level messages remain independent.
