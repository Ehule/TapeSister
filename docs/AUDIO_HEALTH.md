# Audio Health

Press **F12** or click **CFG → AUDIO HEALTH** to open a separate, resizable
monitor. It stays on top while you adjust controls in the instrument, so the
readings remain visible. F12, Escape or the window close button hides it;
playback continues. Counters continue while it is hidden.

### Reading the gain meters

Choose **Reset** before playing a loud passage. The bottom line holds the
highest sample peaks in dBFS since reset. Silence reads **-INF**.

- **OUT** is the stereo program that feeds KEEP and REC FILE OUT. Red warns
  if a sample exceeds full scale. A lower monitor setting downstream cannot
  repair an overloaded recording.
- **HW** is the peak across all active device channels after routing, spatial
  processing, guard and channel masks. A separate send can be louder than OUT.
- **CUT** is the largest reduction requested by the FX Canvas device guard,
  in dB. Amber means the 0.98 guard threshold was crossed. Its release can
  continue after the peak. This excludes the musical master limiter.

**Copy Report** adds the limiter input peak and counts of stereo frames above
full scale and device frames over the guard threshold. Each frame counts once
even when several channels peak together. Maxima may occur at different times.
The session timeline records the held readings in **gain_peaks** with linear
magnitudes and cut in dB. These are sample peaks. Use a separate loudness or
true-peak meter for mastering. See the [gain audit and rehearsal](LIVE_GAIN_AUDIT.md).

### CPU and session logs

The **CPU** readout in the main/Mosaic footer and the FX Canvas footer shows
recent audio callback processing as a percentage of the available buffer time.
It refreshes four times per second using the existing timing counters, including
while the transport is idle. Amber starts at 90%; red starts at 100%. Values can
exceed 100%. **CPU --** means timing/output is unavailable, callbacks are stale,
or a fresh measurement window has not arrived. This is audio processing load,
not the operating system's whole-computer CPU percentage.

Click **CPU** to open Audio Health directly at **MATRIX FX** and start sampled
module profiling. The busiest recent effects appear first. Closing/hiding Health
stops profiling if that click started it; an already running manual or diagnostic
profile keeps running and retains its counters. The small CPU readout remains
active with profiling off. F12 and CFG → AUDIO HEALTH retain their existing behavior.

Normal sessions are now recorded automatically, including while this window is
closed. Use **SAVE SESSION** and **LOG FOLDER** to share the timeline; optionally
mark something you heard with **HEARD A CLICK** or **Ctrl+Shift+F12**. See
[Session recording](audio-session-log.md) for contents, storage limits and controls.

For a controlled comparison, get the notes, ARP and effects running, press **RESET**,
then repeat the parameter edit or keyboard drag. **COPY REPORT** puts the current
measurements on the clipboard. Include that report, which control you moved,
and whether you heard a click. Compare a run with controls stationary against
one with the same controls moving.

For a repeatable Mosaic pattern-card comparison on your own computer:

1. Use the same saved project, routing, effects, device, actual sample rate and
   actual buffer size for both builds. Copy the initial F12 report so the
   negotiated setup is recorded. Keep PROFILE off for the main comparison;
   measure profiling separately if needed.
2. RESET, play the same passage for 30 seconds with controls stationary, then
   COPY REPORT and SAVE SESSION. Repeat after RESET while playing and releasing
   QWERTY notes, including a held chord. Check that released notes stop.
3. Repeat after RESET while editing card gain, pan and fades, then while editing
   a TrackSister pattern. Include any **UPDATE CARDS** action available in your
   build as a separate phase. Record the exact gesture and whether audio or
   note response changed.
4. Test cue seeks near the start and late in the same pattern, including a seek
   into overlapping cards and a repeat-range wrap. RESET between cases; the
   retained maximum helps catch the first callback after the seek. Include the
   cue position and overlap/note counts with the report.
5. If testing density, add overlapping pattern cards in small steps (for example
   1, 4, 8, then 16) while keeping their notes, lanes, effects and routing the
   same. Stop increasing the load when the sound or controls become unreliable.
   These are test steps, not supported card-count limits. A large sparse
   arrangement and many cards crossing the playhead are different workloads.

Mark anything you hear immediately with **Ctrl+Shift+F12**, and save the session
afterward. Compare callback over-budget counts and maxima, ASIO control-lock
skips, short-lock recoveries, driver reports, maximum control hold and its call
site separately. A long UI wait is not a long control hold. ASIO retry time is
outside the application's callback render timing, so low rendering load can
coexist with lock skips. Start gaps and counters alone do not establish what
caused a click. Repeat the comparison on each X220/X230 or HP A8: timings from
a development host cannot establish their usable buffer size or pattern count.

The callback benchmark and its limits are documented in
[the pattern audio investigation](validation/realtime-pattern-audio.md).

Action buttons highlight for about a second and show their result: **COPIED**,
**RESET DONE**, **CLICK MARKED**, or **FOLDER OPENED**. Failed actions show an
error border and a failure label. **SAVE SESSION** first confirms **SAVE QUEUED**,
then highlights again as **SESSION SAVED** or **SAVE FAILED** when the background
export finishes. The profile button stays highlighted while profiling is running.
These indicators use the Health theme colors and do no audio-thread work.

### Timing individual Matrix effects

Choose **START PROFILE**, then **MATRIX FX** near the top right to see a row
for each measured effect instance. **SUBSYSTEMS** returns to the overview.
Both views are included in **COPY REPORT** and the session log's
`profile_snapshot` records, regardless of which view is visible. The copied
report includes SunVox preset names and processing block sizes; long names are
shortened only in the window.

Each row uses the effect's saved ID (the same number as the FX Canvas), plus
an engine generation in the report. Replacing an engine (for example, choosing
a different SunVox preset or processing block size), or reloading a
project/device creates a new generation and restarts that slot's row.
Old peaks are never relabeled as the new preset.
Parameter changes that keep the same engine retain its measurements. Rows
show the **last measured instance** in each slot, even after deletion or when
the Matrix stops processing; the report includes time since last observation.
RESET or starting a new profile clears all rows.

| Matrix FX reading | Meaning |
| --- | --- |
| AVG/BLOCK | Average total work for this effect within a sampled output callback that processed it, in milliseconds. This sums individual frame calls, including buffered SunVox render bursts. |
| PEAK/BLOCK | Largest observed sum for one sampled callback, in milliseconds. The displayed effects' peaks may come from different callbacks. |
| CPU% | Estimated effect processing time as a percentage of the most recent approximately one-second wall-time interval. Rows sort by this value. `--` means the first interval is still being collected or the instance was replaced. An idle row falls to zero after a fresh interval. |
| AUDIO% | Estimated effect time as a percentage of measured callback time since profile start/reset. A replaced row covers only its new generation, while the denominator still covers the whole profile. The report also retains full-profile MS/S. |
| SAMPLES | Actual sampled callbacks in this row, not an extrapolated count. |
| Crossfade samples (report) | Sampled callbacks that included a slot lifecycle crossfade or warm-up. Their cost includes both the old and new engines when both are present. |

These are children of **Matrix effects DSP**, which is itself inside **Router**
and **Sister runtime**; do not add nested percentages. CPU% is a sampled estimate
and parallel effects can overlap in wall time, so module percentages need not
sum to the footer's callback load. The profiler samples one callback per 32,
with rotating phase. It can miss a rare spike, and the observed
peak is not a worst-case bound or proof of a click's cause. Reset before comparing
the same passage with a fixed patch, device, rate and buffer size. For the main
listening comparison, leave profiling off; turn it on for a separate diagnostic
pass and mark clicks with **Ctrl+Shift+F12**.

The per-effect measurements reuse the existing Matrix DSP performance-counter
pair rather than adding another pair for each frame. Accumulation is bounded
and uses preallocated storage. Only changed sampled results are published;
report formatting and preset-name lookup run on the UI thread. Profiling off
does not read the performance clock in effect processing. DSP equations,
buffering, tails and lifecycle fades are unchanged.

### Reading the setup snapshot

The report's **Active setup** section lists keyboard HOLD and active/held voice
instances, ARP and outer ARP transport, Sister power/transport/monitor/source
switches, Fallout, Prism and its Matrix/lens sequence, all configured pedalboard slots
with their types/mixes/placements, Insert availability, and Router order/bypass.
Enabled switches and effective routing are shown separately: an enabled Prism
can still be bypassed, and Fallout also depends on the FX master. These are
transport/settings observations, not proof of audible output; fades and tails
can continue. Voice counts are instances across playback routes, not distinct
pitches. Prism's base mode/lens count are configured values; Matrix morphs can
use different values.

Mosaic reports total arrangement cards, cards crossing the running playhead, and
the notes assigned to those cards. Muted/solo-excluded cards and finished one-shots
still count while their card duration crosses the playhead. These are workload
counts, not detected sound; stopped Mosaic reports zero at the playhead. This
distinguishes a large sparse arrangement from many simultaneous cards/chords.
The report also includes the exact Mosaic position, repeat/range settings, and
total muted/solo cards, so repeated reports can distinguish an unmoving clock
from cards that remain muted.

For silence with a frozen playhead, copy the report **while the problem is
present**, before Reset or reopening the project. Callback progress uses the
last measured completion time, even if Health was closed when playback stalled.
`NO RECENT COMPLETION` means no timed application callback has completed for at
least one second; it does not identify the cause. Compare it with ASIO control-lock
skips and the current UI audio lock. A held UI lock includes its nesting depth,
elapsed hold and original call site. The session timeline records this progress
once per second while its UI service is running.

With **Unified routing matrix: ON**, the report lists active connections with
levels and row pan, names the hardware pairs, and labels legacy order/source
switches/Insert assignments as inactive. Processor power remains relevant. For
actual signal activity, use the softly fading indicators in [F9](ROUTING_MATRIX.md);
the setup snapshot reports controls, not measured sound.

The Matrix setup also reports **MAIN MIX headroom: FLOAT** or **LEGACY CLIP
before downstream effects**. This applies only to signals routed through Main
Mix and describes the configured law, not whether the current audio is clipping.
Use F9's Main Mix **EARLY CLIP ON/OFF** buttons for a direct comparison; see the
[headroom investigation](validation/program-bus-headroom.md). Clipping distortion
and a missed audio deadline are different measurements.

The Pedalboard report includes its Matrix **SEND/INSERT** mode, actual master
fade level, target and remaining seconds. Its master switch still applies in
the Matrix: **SEND** returns only effects, so master OFF silences that return;
**INSERT** passes the dry signal when bypassed. If Mosaic's only connection is
to a SEND Pedalboard, master OFF can silence every card despite zero card mutes
and healthy callbacks. Select the Pedalboard row in F9 and choose **MODE: INSERT**
for a full-signal chain that remains audible when bypassed. Save the project to
retain the mode. Deliberate live master transitions can delay the silence;
engine changes do not change the saved routing. Project Open restores the saved
Pedalboard state immediately, without starting the live transition clock.
Session logs sample the actual master fade once per second.

Setup is copied at most four times per second while the monitor is visible,
PROFILE is enabled, or the session recorder is running,
during the UI's existing locked state read. Formatting happens after that lock
is released; this adds no audio-callback work or additional lock acquisition.
The report includes snapshot age. Setup describes the recent state, **not the
state at the time of a retained maximum**; reset before the gesture you want to
investigate. Before the first UI snapshot it reports that setup is unavailable.

| Reading | Meaning |
| --- | --- |
| Actual output / buffer duration | The opened device's rate and buffer size, which can differ from CFG. Buffer duration is not measured round-trip latency. |
| Processing load | Callback processing time divided by the duration of audio rendered, over the last completed quarter-second of audio. This is not system-wide CPU utilization. |
| Recent average / peak | Callback execution time in that recent window. |
| Callback progress | Age of the last timed callback completion. Recent load figures may be retained from before a stall. |
| Current UI audio lock | Whether the reporting UI thread still holds the measured output lock. This does not report locks held by other threads. |
| Maximum / over budget / near | Retained since startup or Reset. Over means execution reached the callback's own buffer duration; near means 90–100%. |
| Long start gaps | Callback arrival exceeded the previous block's duration by more than the larger of 1 ms and 25% of that duration. The maximum includes smaller excess gaps too. |
| Maximum hold / over buffer | Time an instrument control held the existing output-device lock after acquiring it. Nested locks count as one outer hold. Holds reaching one buffer duration are counted. |
| Maximum UI wait | Time a control spent waiting to acquire that lock. It is distinct from the period during which that control excluded playback. |
| ASIO driver reports | Native stream status reported by RtAudio; it may cover input or output. |
| ASIO control-lock skips | The callback could not acquire the shared control mutex within its bounded retry budget, so the buffer was silent. |
| ASIO short-lock recoveries | An initially busy control mutex became available within the smaller of 0.5 ms and one eighth of the buffer period; the callback rendered rather than skipping that buffer. |
| JACK worker queue gaps | Native JACK worker deadline/queue failures. These do not identify which operation caused them. |

Other SDL backends show that dropout counters are unavailable. A zero timing
counter does not certify clean hardware output. Start gaps can include operating
system scheduling, backend buffering and callback batching; they do not by
themselves prove a dropout or identify a control as its cause. Callback processing
time excludes native capture processing, driver work and time spent waiting
outside the application callback, including the ASIO short-lock retry. The monitor does not measure external Insert
latency, acoustic latency or waveform discontinuities.

The report includes the longest control-hold call site to help locate expensive
edits. TSR loading prepares files and decodes samples before the locked publication
step, and retires old sample storage after unlocking. Runtime/effect setup still
contributes to `load_instrument` holds. Mosaic group placement plans outside the
audio lock; its checkpoint/copies/final coordinates publish together. Compare a
freshly reset measurement while repeating these operations, since an earlier
maximum remains in the report until Reset.

Raw backend/device lifecycle operations are not all covered by these
control-lock measurements. Pause, resume and output replacement restart callback
cadence and the recent window. Session maxima persist until Reset. Native counts
restart when their stream is recreated; the report names that scope explicitly.
Briefly stale recent readings are dimmed when callbacks stop; the report retains
the last completed window. Individual session counters are approximate snapshots
while audio runs; the recent load window is published consistently.

## Implementation and validation

Timing uses two performance-counter reads per output callback and per outer
control hold (plus one before acquisition to separate wait). Counter updates are
bounded, with no allocation, file writing, extra lock or retry loop added by the
telemetry. The session recorder adds a bounded packet enqueue; its background
thread handles logging and system counters. The ASIO adapter separately uses the bounded retry described above.
Instrumentation is enabled only when its atomics are lock-free. Rendering,
formatting and clipboard work stay on the UI thread. The visible panel updates
at most four times per second, uses no vsync wait, and does no drawing when hidden
or minimized. Reading telemetry never acquires the audio lock. Reset briefly
uses the existing device lock to exclude writers; use it before the test gesture.

No DSP, sample-rate, buffering, oversampling, interpolation, voice-count or
effect-quality settings are changed. Tests cover deterministic load/deadline
calculations at 44.1/48/96 kHz, block-size changes, lifecycle gaps, wait versus
hold, reset, nested control locks, concurrent snapshots, the actual output
format, clipboard controls and window input isolation. The native ASIO fixture
separately checks a driver report and a forced lock miss.

The actual-callback benchmark can compare instrumentation off/on:

```sh
build/tapesister_realtime_controller_tests --benchmark 2 2000 0
build/tapesister_realtime_controller_tests --benchmark 2 2000 1
```

Scenarios 0/1/2 are dry, pedalboard, and pedalboard plus monitored Sister, each
with two held notes and inner/outer ARP sequencing. Compare several alternating
runs on the same machine; the printed audio hash must match. Physical Windows
driver/buffer limits and listening checks still require the actual interface.

Local validation after PR 120: 25 focused audio/controller regressions pass;
the new core/window tests also pass AddressSanitizer and UndefinedBehaviorSanitizer
(LeakSanitizer is unavailable in this environment). Three alternating on/off
runs of 2,000 actual callbacks produce the same audio hash in each scenario:
`58c15db6455c314d` dry, `cb66fd0304634970` board, `00a4cbc82359a24d` Sister.
Those whole-callback timings vary enough that they do not establish a reliable
overhead percentage. An isolated Release timing loop, including both clock reads
and the counter/window updates, measured 0.076–0.085 microseconds per callback
over five runs of one million calls on this Linux host. This excludes display
rendering and native backend processing and is not a Windows hardware guarantee.

## Loaded-project Gallery diagnostic

For full playback and pathological crossfade coverage, use
`[Audio] diagnostic_live_test=4`. The adaptive plan discovers the loaded Gallery,
plays through its movements, exercises genuine overlapping scenes and dense
passages, compares Canvas visibility at the same positions, and checks transport
recovery. Full-play measurements and profiled stress stages remain separate.
The estimated duration appears before Play; long projects take correspondingly
longer. Completion and audio deadline results are reported separately.

Set `[Audio] diagnostic_live_test=1` in the active `tapesister.ini` and restart.
Open any project and press Mosaic Play when **GALLERY TEST ARMED** appears.
The test discovers all movements, samples playback and idle states, profiles
available effects, and exports its log to that project's `logs` folder.
It shows the movement count and estimated duration before starting. Empty
canvases and absent markers are handled automatically. Escape aborts.
Set the option to `0` and restart for normal editing. See
[the run instructions](audits/live-test.md) for coverage and interpretation.
