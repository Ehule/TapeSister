# Tessa Duet • IP link

## Internal audio from FX Canvas

In F9 enable Canvas routing. Click Add and select TESSA SEND in the right
column, or search for it with Ctrl+K. Connect a track, TrackSister Bus, a
Mosaic card, a tile, another audio source or the output of an effects chain.
The send is a listening destination. It needs no interface input or patch
cable. Multiple sends and cables sum into the same stereo listening bus.
A tap on an inherited track leaves its audible tile route alone. Use Sources
and Fit to find individual tracks. For a private guide, explicitly route the
track to the send alone. For an audible guide, also keep a route to Main.

Link over IP as below. Skip Pair + and Direct while the send is present.
Changing between physical and internal input disarms and stops duet recording.
Re-arm with Ctrl+Alt+A. Ctrl+Alt+H also shares the selected audio for design.
The Terra WAV now records the listening bus when the card is present.
Muting the send keeps the physical input out. Removing all sends returns to
physical input mode. Tessa Live on the other computer needs no update.

### Listening to her own return

Feedback OFF blocks a Tessa Return path into Tessa Send, including paths
through Main, effects and sidechains. To try a loop, keep a separate return
path to Main. In Routing switch FEEDBACK ON, then patch a return through an
effect to Tessa Send. Select the cable and use Shift + wheel to reduce its
level. Start quietly. While a loop exists the combined listening signal is
soft-limited to 25% peak before analysis and optional audio sharing. Responses
arrive in a later block. The limit does not control the level of effects
feeding your speakers. CUT FEEDBACK breaks the final loop cables into the
send and turns feedback off. Ctrl+Alt+M immediately mutes and disarms Tessa.

## Physical input

Use the Windows ASIO build, stereo outputs 1/2 and a physical input pair
1/2, 3/4 or 5/6. Open the selected pair in the CFG input range. Route that
pair to Main in F9, or enable dry monitoring on the same pair, so capture
is running. Check the actual device in F12. Keep hardware loopback and the
return mix out of the listening pair. Monitor the instrument once.

1. Start Tessa Live on the private wired link. In Session enter the
   TapeSister PC's wired IPv4 address and click Connect. Tessa shows
   the local IP selected by the route to that PC.
2. Press Ctrl+Alt+T in TapeSister. Enter that Tessa IP and click Connect.
   Either side can start first. TapeSister also shows its own IP after
   Connect. Use that IP in Session if you didn't know it. Both apps
   remember the peer. Use Disconnect to forget it. Use Pair + to select
   the physical input. Controls opens the monitor and recorder menu.
   Confirm input on the Linux meter. Leave Direct off if already monitoring.
3. Ctrl+Alt+A arms after a handshake. Ctrl+Alt+L listens without playing.
   Ctrl+Alt+M mutes Tessa and disarms. Shift+Backspace also disarms.
   Cap cycles through three limits on the combined Tessa bus.
4. Ctrl+Alt+R starts or stops seven synchronized stereo float WAVs under
   %APPDATA%/TapeSister/Duets. The dialog shows the actual folder. Recordings
   contain the physical input, Tessa, final ASIO output pair 1/2 and each individual part. Stop
   recording before changing the device or pair. These are separate from
   project recordings. With no return cables the legacy mix joins after master.
5. Loss of signed replies for half a second disarms and releases Tessa.
   The local instrument continues. Re-arm explicitly when connected.
   Linked with no input means the network is up. Check ASIO capture.
   If still looking, verify the addresses, matching versions and UDP
   48722 inbound on Tessa. Use the default port for automatic setup.

Automatic pairing uses private IPv4 unicast and a return cookie, then
RSA-2048 OAEP with SHA-256 to deliver session secrets to a temporary
worker key (Windows CNG or Linux OpenSSL). This protects against passive
capture. IP matching does not authenticate first contact against an active
attacker. Use only a trusted LAN or direct cable. For older builds or
manual key transfer, disconnect IP mode first, then drop the current
private .tessaduet file on the main window.

The audio callback uses bounded single-producer rings. A worker analyzes
20 ms blocks and exchanges HMAC-authenticated UDP messages with Tessa.
Stage 02–08 pairing sends only features and note parameters. Those messages are not encrypted.
Keep the link on a trusted LAN. Do not expose the port on a router. Pairing
data stays in memory and is never serialized into a project.

The standalone test uses SDL2, a local C compiler and libcrypto 3 on Linux.

    cc -std=c11 -O2 tests/test_duet.c $(sdl2-config --cflags --libs) -lm -o /tmp/duet
    /tmp/duet

With a running loopback peer, pass a pairing path and number of seconds
to feed a synthetic lead to the same worker and renderer. The test writes
stems to the SDL preferences folder. An optional third argument requires
a disconnect before the end.

## Tessa Return in FX Canvas

Open F9 with Duet connected, or switch on SOURCES to prepare a patch
offline. Use Fit if needed. Drag from the three right-hand sockets on
TESSA RETURN to separate chains. Route the end of each chain to Main.

- Percussion carries rhythmic attacks.
- Bass carries low-register material.
- Melodic combines sustained Play Together, replies and pitched ensemble material.

The first return cable in an enabled Canvas replaces the entire post-master
duet mix. Unpatched sockets are silent. Removing the last cable or disabling
Canvas restores the direct mix. Mute before repatching on stage. Direct in
Duet controls only monitors the dry physical input. Tessa still listens
to that physical input, never to the processed return. The Tessa and part
recordings are pre-FX. For compatibility the two Melodic components are
recorded separately as Reply and Melodic. Mix records the result on 1/2.

## Ensemble monitoring and stems

Ctrl+Alt+1, 2 or 3 toggles Percussion, Bass or Melodic respectively.
The local keys silence queued and sounding notes without waiting for
a network round trip. Use the Linux mute controls to also tell the other
players someone has stepped out. Ctrl+Alt+M releases and disarms everyone.

Record writes seven synchronized stereo float WAVs, including the four
individual voices after shared gain limiting. Their sum is the Tessa bus.
The Mix includes TapeSister and its direct path, if selected. External
hardware monitoring cannot appear on that track. Allow about 8 GB per
45 minutes at 48 kHz. Stop recording before closing. The callback test
also varies lead lengths and runs past the 32-bit millisecond multiply
boundary in the five-minute paired trial.

## Stage 08 tests

Build the test-only bridge in a Linux development checkout. The C code
uses the same listening tap, score validator, synthesizer and WAV writer
as the application. It drives 20 ms hops, splitting the last 256-frame
block at the observation boundary. It bypasses physical ASIO and sockets.

    cc -std=c11 -O3 -fPIC -shared tests/duet_study.c $(sdl2-config --cflags --libs) -lm -o /tmp/study.so

From the corresponding Tessa Stage 08 rehearsal directory, run

    python3 interventions.py /tmp/study.so Pairs
    python3 study.py /tmp/study.so Show --minutes 45 --discard-after-first

Use fresh output folders. The latter checks and removes each completed
one-minute set of stems after the first while retaining the full journal.
Omit the flag to retain all the stems. The separate live test is necessary
for device timing, socket jitter, disk performance and long single files.

## Stage 09 • optional live listening

Connect to a dual-GPU Tessa session. Ctrl+Alt+A arms
after the link is online. Press Ctrl+Alt+H to share the physical
input with the Z840. Ctrl+Alt+T shows the current state. Press H with
the modifiers again to stop. Disarm, mute, device loss and link timeout
turn off sharing. Re-arm, then explicitly turn it back on. Earlier
pairing files cannot enable this stream.

The LAN worker sends 20 ms frames of 16 kHz mono signed PCM via
AES-256-GCM alongside the existing signed features. The second secret
in the pairing is used only for audio. Never share a pairing file
publicly. Keep the LAN private. This stream never includes the master,
monitor or agent bus. It does not require recording. Control messages
retain their Stage 02 format. An audio send failure has no effect on
the existing duet. No neural inference runs in the audio callback.

Windows uses CNG. The optional Linux sender test uses OpenSSL.

    cc -std=c11 -O2 -DDU_OPENSSL tests/test_duet.c $(sdl2-config --cflags --libs) -lm -lcrypto -o /tmp/duet9
    /tmp/duet9

## Stage 10 • Play together

Connect the current pair, arm, and choose Play together on the Z840.
No pulse or phrase ending is required. Share dry input separately to enable
new designs. The sustained sound uses the Reply stem and the Melodic mute.
Reply mode retains the interruption fade. Both modes use the same bus cap,
recording and local panic controls. Keep direct monitoring off if routing
Terra IN 5/6 (mono, centered) to Main on the canvas.

For S2 role zero only, shapes 6/7 are the sustained FM/air voice and 8/9
its quieter companion. Renewals change the running voice with continuous
phase and smoothed parameters. No renewal means a fade to silence in at
most 750 ms. Loss of the authenticated link still disarms the entire player.
