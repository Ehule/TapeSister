# Realtime capture workflow

## KEEP OUT — retrospective stereo history

1. Open **F11** and click **HISTORY OFF** to start a fresh rolling history.
   The button and main window title count available minutes and seconds.
   Use **Ctrl+Shift+H** from any workspace to toggle it. Switching it off
   discards the unsaved history. History starts off at launch.
2. Click the length beside it or use **Ctrl+Shift+J** to cycle 30 s, 60 s
   and 5 min. This changes the next request without clearing earlier audio.
3. Play a chord, let the effects decay and leave a quiet gap. While holding
   another note, hit **Ctrl+Shift+K** or click **KEEP OUT**. Continue playing.
   The last published stereo frame when the command is handled is the end.
   A young history keeps only the frames available, including silence.
4. Read the page and tile in the title, then audition the highlighted Sample.
   Drag it into Mosaic. Open the card and switch **EVENT LOOP** to **EVENT
   ONCE** above the keyboard. Extend the card and listen for a single pass.

The tap is CAP OUT before additional speaker feeds, including effects, output
gain and audible monitoring. A disconnected or unmonitored return is absent.
REC FILE and CAP keep their own settings. No notes, controls or project state
are reconstructed. New project, project replacement and device resets clear
history. Enable it again after changing the rate.

One background save runs at a time. A second press while busy is refused.
A successful save creates a unique KEEP timestamped stereo float32 WAV under
`Captures/` or `TAPESISTER_CAPTURES`. The editable Sample uses separate
storage. On a recording reservation, REC bank, active card edit, project save,
session change or placement failure, look for **WAV ONLY** and the path in
the main title and session log. Import that file when ready. Closing the
app finishes an accepted write but cannot add a tile to the closed session.

### Verification

Run `ctest --test-dir build-pr -V -R 'history_tests|quick_capture_tests|counterweight_performance_tests'`.
The history test reports ring bytes, push time and stereo callback wall time
as a percentage of the buffer duration at each rate. It runs one generated
Mosaic card in 256-frame blocks with history off, on, on and off. Shared
runner timings include scheduling delays and cannot predict device latency.
Set `TS_KEEP_TEST_TAKE=1` to retain the generated comparison take. With a
scratch capture directory run `tapesister --diagnostic-performance 6 loop-keep`
to save a sine loop through the running application. Compare its Audio Health
report with the same run using `loop`. Repeat on each target audio driver,
checking live monitoring and listening for dropouts while saving.

The preallocated ring uses 310 seconds × 8 bytes × sample rate, about
104.3 / 113.5 / 227.1 MiB at 44.1 / 48 / 96 kHz. Higher rates are refused.
The extra ten seconds protect the worker while copying up to 300 seconds.
An overrun rejects the copy instead of saving mixed time ranges. The worker
uses at most one additional raw snapshot (up to 219.7 MiB), plus editable
tile storage and temporary PCM cache space. A detached ring lives until its
worker finishes. Kept Samples use normal project memory and disk space.

## Quick Capture to a new tile

**CAP OUT** is available beside the Sample tiles and beside REC FILE in the
note keyboard, and in the FM footer. Click to start immediately; click **STOP TILE** to keep the take.
The footer also provides STOP TILE, destination page/tile and elapsed time, with
a flashing pink border. Capture reserves the next free, unprotected tile and
adds a Sample page when needed. It does not select the destination, stop the
ARP, clear held notes, restart TrackSister/Mosaic or change the playing group.
A completed tile is highlighted for eight seconds; it is not played or added
to the group automatically. Escape cancels a take without stopping playback.

Right-click the Capture button to cycle sources. Its caption identifies the
current choice. The choices use the same taps as Mosaic recording:

| Source | Recorded sound |
| --- | --- |
| OUT (default) | Final audible output, including backing arrangements, enabled effects, limiter, output fader and any audible external monitor |
| DRY | Live sample/FM keyboard and MIDI notes, playing groups and ARP, before the shared effects; excludes Mosaic/TrackSister backing and monitored input |
| EXT | Configured physical input and channel selection, independently of output monitoring |
| FM | Internal FM performance bus only, including FM ARP |

Internal Quick Capture defaults to stereo. The main **M/S** button changes its
format: M folds `0.5 × (L + R)`; S retains both channels. External input follows
its configured channel mode. Sister head Capture retains its own existing M/S
setting; Overdub always follows the target tile's channel shape.

Shift-right-click Capture cycles **until stopped → 10s → 30s → 60s → 5min**.
The status line shows the chosen duration. `[Quick Capture]` in the INI saves
`quick_capture_source` (0 EXT, 1 FM, 2 OUT, 3 DRY), `quick_capture_channels` (1/2)
and `quick_capture_seconds` (0 until stopped, otherwise 1..3600). Gaps and leading
silence are retained; Quick Capture does not use Record Bank's threshold or
silence splitting. The native 536,870,907-frame tile limit is the upper bound.

The shared streaming recorder writes a 32-bit float WAV through a background
writer and a bounded queue. OUT uses `OUTPUT_...wav`, EXT uses `INPUT_...wav`,
and DRY/FM quick takes use `CAPTURE_...wav` in `Captures/` (or
`TAPESISTER_CAPTURES`). Publication prepares the editable tile outside the audio
lock. If its reserved slot became unavailable, it finds another empty slot;
existing audio is never overwritten. A WAV remains available if tile creation
fails. Disk/queue errors stop recording and report a partial take when recoverable.
Canceled and zero-frame takes are discarded. Edits and project deletion never
own or remove a completed archive.

## Playing groups and specialized recording

Shift-click an occupied tile to add/remove it from the current Sample page's
playing group. QWERTY, MIDI and ARP play the group with Sister Machine on or off,
without arming Capture. The existing per-page marks, colors and project state
are reused. Plain selection leaves the group intact. Shift-click an empty tile
still copies Current and leaves the copy unmarked. Group voices preserve the
existing linked `1/sqrt(member count)` gain and immutable source generations.
In matrix mode, tile routes control where these voices go; Sister's TILES switch
controls routing only in legacy mode. OUT capture records the matrix's OUT 1/2
program, not all physical sends. See [Routing Matrix](ROUTING_MATRIX.md).

**REC FILE** saves the final performance without making a tile. **OVERDUB**
retains the explicit existing-tile workflow. **REC BANK** remains a separate
collection for threshold/pre-roll/tail/Chain sampling with KEEP; its source
button cycles EXT/FM/OUT/DRY. EXT/FM use threshold triggering, while OUT/DRY
start immediately. Opening that collection and its legacy recording controls
still stop the live Sample performance; use Quick Capture for uninterrupted
recording. Sister MIX/head capture and Mosaic REC TILE retain their specialized
destinations. A busy tile recorder cannot be stolen by another capture mode.

## Sample pages and project compatibility

Each page is a complete existing 16-tile `TsInstrument`, preserving its established
tile-local history and render caches. Page switches park the current object and swap in
another complete object while playback, CAPTURE, and Transform previews are stopped.
The REC BANK uses the same parking mechanism and is not a Sample page.

KEEP deep-copies occupied REC tiles in ascending order into ascending empty Sample
slots, then clears the REC BANK only after every copy succeeds. Allocation/copy failure
rolls back all new destinations and any pages created by that KEEP operation.

The primary `.tsr` is page 1 and remains a normal single-page project. A save creates
one named project folder containing that TSR, `manifest.txt`, `sister-state.ini`, later
page/REC BANK TSR29 members under `project-data/`, and extractable 16-bit PCM copies of
every occupied tile under `samples/`. Opening remains transactional: all required TSR
members load into temporary instruments before current state is replaced. Saving stages
and validates the complete folder before replacement, so a shortened project cannot
retain stale pages or WAVs. Legacy `.tsr` plus `.tsr.samples/` pairs remain loadable.

## Audio and rendering boundaries

Sister PR9 head Capture includes that head's PR8 weave and targeted fixed-chain
effects because the insertion precedes the established tap. Unselected head taps
remain unchanged. MIX Capture includes MIX-target post effects after OUT and
retains the existing linked safety and explicit mono `0.5 × (L + R)` fold. MIX
effects never leak into raw head taps; legacy blank-canvas Capture remains at its
established pre-monitor source point. Quick Capture uses the selected tap above.

PR10 duration changes never stop or re-arm Capture. The selected H1/H2/H3/MIX tap is
published at the same stage while rolling history is resized by age; Capture recorder
capacity and destination transaction remain independent of Sister buffer seconds.

The input callback accepts the negotiated float capture layout from one through eight
channels. MIX (Mono Sum) averages every channel to mono and sends it equally to EXT L/R;
LEFT/RIGHT select hardware channel 1/2 as dual mono (RIGHT uses 1 on a mono device);
STEREO averages hardware channels 1/3/5/7 to left and 2/4/6/8 to right, preserving
ordinary stereo at unity gain and paired multichannel layouts with deterministic
headroom. It performs only that conversion, channel-aware external-source recorder
writes, one block peak publication, one atomic activity-mask publication, and an
optional lock-free SPSC monitor-ring write. It does no
drawing, file I/O, allocation, or project mutation. The output callback consumes the
dry monitor ring after producing and feeding the legacy blank-canvas capture mix, so
that legacy tap excludes monitored input. Quick Capture OUT includes the final audible
monitor return; DRY excludes it.
When REC BANK source is SYNTH, the output callback feeds the synth-only `TsNoteBank`
submix to the same recorder before dry monitoring. This path does not open or round-trip
through a physical input device.

The UI periodically consumes only newly recorded external frames into a fixed 576
column min/max envelope representing roughly the latest ten seconds. Work and memory
therefore stay bounded for long takes. The meter uses the maximum magnitude of the
selected frame pair and the same `threshold_amplitude` used by the recorder; its display covers the recorder's
full -90 to 0 dBFS threshold range.

The main header always shows eight compact `IN` positions. Positions beyond the
negotiated channel count are dim, available-but-silent positions use the inactive
button color, and channels crossing 0.001 linear amplitude (-60 dBFS) light in the
waveform color. Detection happens during the existing capture scan; the UI provides a
140 ms visual hold without locks or callback-side timing work.

For a MOTU M6 performance setup, connect Terra L/R to hardware inputs 1/2 and the
second computer's L/R to 3/4 with phantom power off and hardware gains set first. In
the Linux audio control, select the M6 multichannel or Pro Audio capture profile rather
than a stereo-only profile, then start TapeSister. Select the M6 as INPUT, select
STEREO (`record_input_channel=3`), and save the configuration. At least `IN` positions
1-4 must appear available; the exact additional available positions depend on the
profile/backend's M6 channel exposure. Play each source separately and confirm only
1/2 or 3/4 lights, then play both and confirm 1-4. If only two positions are available,
fix the Linux device profile before troubleshooting Sister. No JACK graph is required.

Playback and capture share the saved 256/512/1024-frame request selected beside
OUTPUT in Configuration; 512 frames is the conservative default. SDL may still
negotiate a different capture size when required by the device. The EXT monitor
ring primes four actual capture buffers (bounded to 128–8192 frames). At the
default 512-frame device size this is a 2048-frame/42.7 ms reserve. A smoothed
proportional-integral occupancy controller corrects independent device clocks and
bursty capture delivery by at most +/-1.25%. Fractional reads use linked-stereo
linear interpolation instead of raw frame skips/repeats; a starved return still fades
over 32 frames rather than dropping abruptly to silence. Optional audio diagnostics report
ring occupancy, prime target, underruns, dropped incoming frames, reset generation,
capture callback/frame counts, largest capture block, and the live correction in
parts per million.

## Manual hardware checks

Automated tests cover page/KEEP ordering and preservation, legacy and multi-page
project loading, REC state round trips, archive uniqueness/immutability, meter
publication, rate conversion, and bounded live envelopes. Release validation still
requires real SDL devices on Linux and Windows: arm/threshold/pre-roll/tail, long-take
display cost, device/channel selection, dry-monitor stability and latency, headphone
feedback safety, early stop/cancel, and recording with MONITOR both off and on.

## Record the output directly from the canvas

![Canvas with direct file recording active](images/canvas-file-recording.png)

![Keyboard view with its recording button beside Bank](images/keyboard-file-recording.png)

**REC FILE**, beside the sample-bank capture controls or beside **BANK** when
the keyboard is visible, starts recording the final
stereo output immediately. **Ctrl+Shift+F** is the main-window shortcut. Click
**STOP FILE** or press the shortcut again to finish the WAV without stopping
playback. Files are saved automatically as `TAPESISTER-OUT_...wav` in `Captures`
(or the directory specified by `TAPESISTER_CAPTURES`). Nothing is placed on a tile.

This works with Sister Machine off. Loop a canvas range, play up to five QWERTY
notes, and record the performance as you hear it. Earlier notes keep playing when
another key is pressed; the playhead follows the newest voice. C4 plays at the
sample's root tuning, and the normal octave keys and note-release behavior apply.

Recording captures the final output after the master fader and limiter. It does
not enable Sister Machine, Fallout, or the pedalboard. Leave those off for a dry
canvas performance; effects you deliberately enable are part of the audible take.

A recording timer, large capture-colored border, moving bar, and flashing stop
control remain visible throughout the main window, including Portal and file
preview. The footer's Stop File control works over those panels too. The moving
bar indicates activity, not a fixed recording limit. Recording continues until
stopped; the existing background writer supports long WAV/RF64 recordings without
keeping the complete take in memory. While finishing, the display says WAIT.

The main and Sister FILE controls share one recorder. Starting from the main
canvas always chooses final stereo OUT, while leaving Sister's selected tap and
destination unchanged. Either interface can stop the active file. Tile capture
must finish before starting a file recording. Missing output devices and file
creation errors are reported without interrupting playback or changing a tile.
