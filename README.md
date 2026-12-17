# TapeSister

TapeSister is a standalone sound-making, sample-sculpting, and performance instrument
for Windows and Linux. It combines independent sample tiles, generative six-voice FM,
Mosaic event sequencing, waveform editing, native DSP and curated CDP8 processes, real-time recording, Sister
Machine's rolling tape memory, real-time Prism refraction, Fallout deterioration, and a four-slot effects pedalboard.

Its basic creative loop is simple:

> Create or load → sculpt → vary → perform → capture → repeat.

![TapeSister main sample workflow](docs/images/manual/main-sample-workflow.png)

## Documentation

- [Spectral Return](docs/SPECTRAL_RETURN.md) — play and lock twelve spectral pads, hold a chord or filter live audio with a photograph.

- [FX Canvas](docs/FX_CANVAS.md) — spatial effects routing, parallel branches,
  Meta FX chain navigation, and texture processor gain calibration (Shift+F9).
- [Complete User Manual](docs/USER_MANUAL.md) — workflows, every major instrument,
  recording, routing, saving, and performance techniques.
- [Ambisonics output](docs/AMBISONICS.md) — optional 3–16-speaker output, field
  transformations, slow modulation, and stereo playback from any adjacent pair.
- [Audio Health](docs/AUDIO_HEALTH.md) — live callback load, timing gaps, control stalls,
  and a copyable diagnostic report (F12 or CFG → AUDIO HEALTH).
  [Automatic session logs](docs/audio-session-log.md) capture ordinary work for later analysis.
- [Quick Reference](docs/QUICK_REFERENCE.md) — keys, mouse gestures, control ranges,
  capture modes, signal placement, and file types.
- [Mosaic](docs/MOSAIC.md) — free event placement, independent pitched loops,
  event editing, shared effects routing and REC FILE.
- [CDP Portal](docs/CDP_PORTAL.md) — explore processes with source/result waveforms,
  save reusable chains, shape named macros, explore eleven starter chains, and
  build a personal process-pin bank. Fifty-three raw processes support stereo.
- [Prism](docs/PRISM.md) — live 2–12-lens Supersaw/Ensemble, DSP-driven optics,
  MIDI learn, REC FILE, and measured performance.
- [Supersaw prototype](docs/SUPERSAW.md) — three centered unison chain presets,
  a reproducible FM saw source and a playable Mosaic audition project.
- [Design Charter](DESIGN_CHARTER.md) — the principles behind the instrument.
- [Technical documentation](#technical-documentation) — architecture, exchange,
  packaging, and certification notes.

## What TapeSister contains

### Independent sample tiles

Every Sample page holds 16 complete sound objects. Each tile owns its audio, mono/stereo
shape, tuning, loop, selection, viewport, processing, protection state, and private
20-step Undo/Redo history. Add Sample pages as the collection grows.

Click an occupied tile to select and audition it. Click an empty tile to select a
destination. Double-click an empty tile to create editable silent tape.

**LOAD** accepts WAV, FLAC, MP3, and Ogg Vorbis, then opens an immutable waveform
preview before changing the destination tile. Any other file can be interpreted as
raw sample data with live controls for encoding, byte order, channels, sample rate,
offset, and normalization. That makes arbitrary bytes available as sound material and
lets the same source be auditioned through several interpretations before import.

**LOAD → IMPORT FOLDER** (or `Ctrl+Shift+O`) imports a folder of WAV, FLAC,
MP3 and Ogg sounds into empty unlocked tiles, adding Sample pages as needed.
Each file becomes one tile; existing sounds stay in place. Decoding runs in the
background and Escape cancels before any tiles are added.

### Create and Variation

Left-click CREATE to render a fresh deterministic six-voice FM sound. Right-click
to explore CDP variations of the retained clean waveform; middle-click cancels the
variation and restores that clean sound. Successive CDP rolls use the same source.
VARY answers the material that
actually exists now: after drawing, tape gestures, tuning, pasting, or other destructive
shaping, the audible waveform becomes the source of the next variation.

For a precisely timed sound:

1. Double-click an empty tile.
2. Select the desired duration in the silent canvas.
3. Press CREATE.
4. Explore VARY and its Range.
5. Press CROP when the sound is ready.

CHAIN can place successive relatives in empty tiles or advance variation stamps through
a selected timeline.

![A bank developing through related variations](docs/images/manual/create-and-variation.png)

The **NEW** direction buttons combine **DRONE**, **PERC**, **MELODIC**, and
**EXPERIMENTAL**. All off keeps unrestricted Create. Directed drones have loop
points; Perc + Drone makes pulsing loops and Perc + Melodic makes tuned strikes.
[Sound directions and counted banks](docs/CREATE_DIRECTIONS.md).

### FM Logic

FM Logic exposes the six-voice genome behind Create: pitch ratios and scales, ten
routing structures, waveform families, per-voice LFOs, filtering, interaction modes,
feedback, transient behavior, mutation permissions, Drone, and Extreme ranges.

The live preview can be played from QWERTY or MIDI before it is applied. MAKE BANK
creates 1–16 sounds (the original plus relatives) in one atomic operation.

![Six-voice FM Logic](docs/images/manual/fm-logic.png)

### Mosaic

Mosaic places sample events freely on a top-to-bottom timeline. Drag sources into
place, extend either edge to allow more loop repetitions, and overlap cards freely.
Each event has its own loop/one-shot setting and up to five pitched notes with
independent playback speeds. A chord can turn one fragment into an evolving texture
as its different loop lengths move in and out of alignment.

**GALLERY** holds up to 16 named canvases in one project. Turn pages manually
with an adjustable crossfade and Start, Resume or At Marker entry.
See [Mosaic Gallery](docs/MOSAIC_GALLERY.md).

![Mosaic's free canvas with independent pitched events](docs/images/mosaic.png)

Double-click an event to use the familiar waveform editor; existing keyboard
notes and HOLD chords keep playing. Audio edits accumulate until you return to
Mosaic. **CREATE TILE** preserves the original and adds a card and Sample-bank
source; **UPDATE INSTANCE** changes one card; **UPDATE ALL** changes every card
sharing that sound and the matching Sample-bank tiles. **CANCEL EDIT** discards
the pending audio result and returns to Mosaic, while **KEEP EDITING** leaves it
open. Copies share source audio until an edit creates a new version. Sources
browses all Sample banks and the event audio versions.

The AUDIO browser and Canvas share overall sound numbers (page 2 is 17–32).
Check **KEYS** beside the source heading to play selected audio sources together
from QWERTY or MIDI with the looper closed; Shift/Ctrl-click selects layers
across source pages. **REC SRC** records that performance into a new card while
the arrangement continues. See [source keyboard and recording](docs/MOSAIC_SOURCE_KEYS.md).

The **PATTERN** source tab also exposes TrackSister patterns, including XM imports.
Audition and drag them into Mosaic alongside audio cards. Each card plays an
immutable pattern snapshot with independent clocks, effects, and voices; copies
can overlap and transpose without changing the source notes. Pattern cards share
the fade handles, pan centerline, routing, and arrangement controls. Double-click
opens the original pattern editor; edits affect new drags. See
[pattern-card ownership, timing, and validation](docs/mosaic-pattern-cards.md).

A auditions the selected card at its assigned notes. Z fits the selection; Ctrl+A
selects all cards and Shift+A selects all instances of the current source. Ctrl+R
opens Scatter with preview, reroll and one-step undo. Its **Fades / Pan** page can
assign matching values or random ranges across selected audio and pattern cards,
keeping their positions and pitches. AUTO-SPACE optionally separates
intersecting cards horizontally; new arrangements default to free placement.

Shift-drag a box to select a group; drag to move it or Shift-drag a selected tile to
copy the group. **S** scales selected card durations: **T** anchors each top
(default), **B** each bottom, and **C** each center. Click/Enter confirms;
Escape/right-click cancels. Cyan edge grips also expose mouse resizing.
M / Alt+S mutes or solos selected cards; Shift+M / Alt+Shift+S affects all
cards sharing those sources. **Alt+M** places one of 16 timeline markers; the bottom
numbered buttons jump immediately without changing play/pause. Drag ruler flags
to move them and right-click to name, retime, or delete. **VIEWS** retains the
original five canvas views in a popup. **LOOP** repeats a cue up to the next marker;
turning it off continues from the current playhead. The 16 cues and LOOP support
MIDI Learn (Ctrl+Shift+M). Markers save with the project and support
Undo/Redo. Middle-click seeks, and FOLLOW scrolls with the
playhead. **grave** visits Mosaic and returns to the previous main or FM
workspace. The floating **CFG → PALETTE** editor covers all workspaces with
eight presets, overall/readability controls and component overrides. See the
[palette guide](docs/UNIVERSAL_PALETTE.md).

The footer controls level, stereo balance and fade-in/out for an event or selection.
A centered global SPEED slider covers 0.5×–2×, changing pitch and arrangement timing
together with smooth live movement. These settings save with the project. CLEAR SOLO
remains visible while any card is soloed, including cards outside the view.

Mosaic has its own Matrix bus and optional per-card routes into shared effects
or hardware. [Performance Transport](docs/PERFORMANCE_TRANSPORT.md) groups ARP,
SisterTracker and Mosaic under Shift+Space. [Canvas EQ](docs/CANVAS_EQ.md) adds an
editable five-band overlay to tiles and Mosaic instances, with cached playback.
**REC FILE** records the final stereo output while you arrange or edit. Saving
preserves the arrangement and shared audio versions in the project folder. See the
[illustrated Mosaic chapter](docs/USER_MANUAL.md#mosaic) and
[controls reference](docs/QUICK_REFERENCE.md#mosaic).

### Waveform and transform tools

The editor includes selection-aware Copy, Cut, Paste, Fit, Crop, Reverse, Normalize,
gain, fades, canvas resizing, Draw, Drone Maker, loops, tuning, Warp, Smear, Tear,
Body, Edge, Drift, native DSP, and curated offline CDP8 processes.

Transforms render outside the audio callback and remain previews until accepted. Failed
or canceled work leaves the tile untouched.

### Performance and recording

**CAP OUT** immediately records the audible performance into a new tile while
the selected instrument, held notes, ARP and arrangements continue. STOP TILE keeps
the take without selecting or playing it. Right-click CAP chooses OUT/DRY/EXT/FM;
Shift-right-click selects a fixed duration. Shift-clicked playing groups fan notes
across several tiles, including when Sister Machine is off. Plain-clicked one-shots and loops form a separate live
performance layer. **Shift+S / SUSTAIN** selects whether QWERTY and MIDI notes
release with the key or continue to their end (or keep looping). This setting is
shared with FM, Portal, import preview, and Sister Machine; Portal and file previews
now accept MIDI notes. See [Keyboard Sustain](docs/KEYBOARD_SUSTAIN.md).

The note keyboard spans 33 semitones with extended SunVox-style key rows and
click-drag playing. Shift-click/HOLD retain chord selection; ARP EDIT retains
sequence editing. See the [key map](docs/QUICK_REFERENCE.md#qwerty-note-keyboard).

**ARP** adds keyboard arpeggios and custom note order, with 24 selected pitches,
live step/gate controls, an independent volume fader with optional sine LFO,
16 numbered sequence slots saved with the project, and separate
selected/current-note colors. Playing into an empty slot copies the current
pattern without restarting it, ready for live variation. The outer SLOT SEQ
cycles populated slots by Up/Down/Bounce/Order/Random, with independent Slot Time
and Loop. An optional INI guard holds each slot for a complete inner pattern;
short holds can otherwise truncate it. Projects reopen with ARP stopped. It plays
tile, FM, or ensemble sources alongside manual chords and MIDI, and enters the
existing recording and effects paths. **Shift+Space** starts/stops ARP with its
controls hidden, and tile selection changes the sound without restarting the
sequence. See [Keyboard sequencing](docs/KEYBOARD_SEQUENCE.md).

Quick Capture defaults to stereo; its main **M/S** button selects:

- **M** stores `0.5 × (L + R)` mono.
- **S** preserves stereo.

![Capturing a stereo performance into a tile](docs/images/manual/capture-to-tile.png)

The separate REC BANK collects successive takes with external/FM threshold, pre-roll,
tail and optional Chain recording; OUT/DRY sources start immediately.
KEEP moves completed REC tiles into the Sample collection.

Every completed real-time take is also preserved as a timestamped 32-bit float WAV in
`Captures/`.

## Sister Machine

[Dark Matter](docs/DARK_MATTER.md) adds an optional COSMOS-inspired four-memory
mode with cross-feedback Blur, drifting stereo, input-driven Replace and reverse.
Use the Tape / Dark Matter switch on Sister's main page.
The blend fader parks between the two memories; MODE FADE sets endpoint
transitions from 20 ms to 120 seconds.

Sister Machine is a live 5–60 second rolling stereo tape memory with one moving write
head and three playback heads. It accepts selected tiles, FM, external input,
audition/preview audio, tracks and Tapehead's direct Live Link. In F9, patch sources
to Sister and send its tape/head output onward. Dry sound needs its own connection.
Legacy projects retain the earlier source-switch and DRY/WET monitoring path.

Its controls include:

- Roll, Hold, Clear, and live buffer resizing;
- H1 anchored time/feedback;
- H2 and H3 movable reverse/forward-rate heads;
- Wow, Drop, Duck, decorrelation, width, and filtering;
- Input, Dry, Wet, internal Out, Erase, and Ghost Tone;
- Soak/Bleed stereo tape weave;
- source and effects-return mixers;
- isolated H1/H2/H3 or complete MIX capture;
- tile, Overdub, or long-form WAV/RF64 file destinations;
- parameter locks and named presets.

Closing the Sister window does not stop the machine. POWER is the explicit audio-engine
boundary.

![Sister Machine during a routed capture](docs/images/manual/sister-machine.png)

## Routing matrix

**F9**, tile right-click and TrackSister track-header right-click open one modeless
matrix. Read from a source row to checked destinations: tracks, tiles, FM, Live
Link, external inputs and shared processors can feed processors or physical outputs.
New configurations use **Main Mix → EQ → limiter → OUT 1/2**; inputs/effect sends
start disconnected. Track routes take precedence; **Use Tile** enables inheritance.

**Add Effect +** creates independent Reverb, Delay, Distortion, Grain, Transient,
Compressor or Filter instances. The first 16 use numbered Matrix ports. This
experimental build adds subsequent audio effects to the [dynamic FX Rack](docs/DYNAMIC_FX.md).
Use a copy of your project when testing extra cards.
Patch their input columns and output rows into chains or parallel paths. Each
compressor has its own sidechain column. Click an instance row for its controls;
**Back to Routes** returns to connection editing. Removal clears its connections
and can be undone. Shift+arrows reorder rows and columns without changing audio.
[Instance controls and headless stress tests](docs/ROUTING_MATRIX.md#independent-effect-instances).

Subtle activity marks show source, destination and connection signals with a gentle
fade. Wheel over Level or Row Pan to adjust; Shift makes finer changes. Right-click
resets Level to 0 dB and Pan to center. Middle-click IN/OUT names to label hardware;
the text field has a blinking caret. **Clear All** removes the whole patch;
**Reset to Default** restores normal stereo. Both preserve hardware names. Ctrl/Shift-select rows for bulk routing; Undo/Redo
retains grouped edits. Original/Edited provides A/B and Restore confirms returning
to the initial routing.

![Native matrix responding to a test signal](docs/screenshots/routing-matrix/matrix-signal-activity.png)

**MATRIX LIVE** is status only. Use Original / Edited for A/B listening; Restore
replaces your changes with the starting routing and can be undone. It is not a state sequencer.
Each processor column sums its incoming sources. WET rows need
an explicit dry route; imported MIX rows keep their saved dry/wet balance. Whole-mix hardware processing uses Main → output pair → hardware
→ input pair → EQ/limiter, without legacy Insert assignment. The matrix addresses
pairs on the active device, not aggregated independent output devices.

Routing, levels, pan/mono, inheritance and aliases save with the TSR project.
Keep the complete project folder. Existing projects retain their legacy path
until **Use Matrix** imports their existing ordinary serial chain. Unsupported
conversions leave the routing unchanged and show a reason. The legacy serial Router, its Performance states/timers, Insert
assignments and Sister source switches do not control an active matrix.

**CFG → SPEAKER SETUP** configures up to 16 named speakers and their hardware outputs;
inactive speaker columns are hidden, with their routes retained. **F9 → AMBISONICS**
(or Ctrl+F9) opens Field / Speakers / Motion. Route selected sounds to the
Ambisonics destination and choose a 3–16-speaker array. Direct SPK connections
can play on the same speakers alongside the decoded field.
[Speaker setup and layering](docs/AMBISONICS.md).

[Routing guide, default path, Terra and Vulture examples](docs/ROUTING_MATRIX.md) ·
[Manual](docs/USER_MANUAL.md#global-router) ·
[Legacy routing reference](docs/LEGACY_ROUTING.md).

CFG applies backend/device/buffer changes without closing the app. ASIO lets you
select the backend, duplex driver and buffer before saving once. See
[ASIO setup](docs/ASIO_AUDIO.md) and [JACK setup](docs/JACK_AUDIO.md).

## Expandable FX pedalboard

The pedalboard holds **5–20 independent slots**, starting at 10. Choose Reverb, Delay,
Distortion, Grain, Transient, Filter, or Empty in any slot. Effects can be duplicated and
reordered. Every slot chooses exactly one placement:

- PRE — newly arriving material before the tape write;
- H1, H2, or H3 — one playback head and its recurrence;
- POST — the matrix Pedalboard node (or the Pedalboard stage in legacy serial routing).

Five rows remain visible at their original size. Use the right-hand arrows (click or
hold), scrollbar, or Up/Down keys in the FX window to navigate. The mouse wheel
continues adjusting parameters and never scrolls the board. **+** appends an empty
slot; **−** removes the last slot, with confirmation if it contains an effect.
Projects and Sister presets retain their slot count. `pedalboard_slots=10` in
`tapesister.ini` sets only the startup/New-project default (clamped to 5–20).
Opening a 20-slot project keeps all 20 even with an INI default of 5.

Each slot has Mix and ±12 dB Gain. Reverb reaches approximately two-minute decay,
Delay spans about 8–2000 ms, and Grain ranges from isolated fragments to dense clouds.

[Stereo character filters](docs/STEREO_FILTERS.md) add MS-20- and Polivoks-inspired
models with linked, spread and dual mono operation. **EDIT FILTER** opens the
native editor with LFO/envelope modulation, seven presets and five A–E captures.

Effect and Master transitions span 10 ms to 60 minutes. Live type, placement, and order
changes morph without stopping audio. FX Feedback returns the effect contribution into
the rolling write and reaches 135% for deliberately self-building structures.

**MASTER FX** bypasses both the pedalboard and Fallout, including Fallout feedback,
over its selected transition. Individual settings are preserved. With Sister off,
ordinary playback and Mosaic still use Fallout and POST slots; PRE and head slots
require Sister. Turning Sister on preserves the shared effect setup.

![Four reorderable and independently placed FX slots](docs/images/manual/fx-pedalboard.png)

## Fallout

Fallout is a stereo deterioration instrument. Patch sources into its matrix node
and route its processed return onward; it works with Sister POWER off. Drop, Pan,
Skip, Bit, Pitch and colored Noise can be combined or modulated. Matrix feedback
uses explicit delayed connections; legacy projects retain the serial return path.

Its three independent transition clocks—Preset, Parts, and Master—each span 10 ms to
60 minutes. A shared sine LFO spans one cycle per hour through 10 Hz. Rise can repeat
as a saw or run once over 1 second to 4 hours. A target matrix assigns either modulator
to Mix, Feedback, Noise, and the event parameters of each deterioration process.

Those extremes are performance tools: effects can emerge across a movement, Fallout
can deteriorate an hour-long set almost imperceptibly, or a one-shot Rise can coordinate
Mix, Feedback, and Noise toward a formal climax.

![Fallout deterioration and long transition controls](docs/images/manual/fallout.png)

![Fallout LFO and Rise routing](docs/images/manual/fallout-modulation.png)

## Master performance EQ and limiter

The linked-stereo limiter, final OUT fader, L/R meter, and gain-reduction readout remain
visible across the main and Sister windows. Final order is:

> TapeSister mix → Master EQ → limiter → OUT fader → meter and FILE OUT.

Click **EQ** in either window to open the native **Master / Room EQ** page.
Five bands offer Bell, Low/High Shelf, High/Low Pass, and Notch, with frequency,
±12 dB gain, Q, band bypass, global bypass, and a confirmed flat reset. Drag the
numbered nodes on the combined response curve; wheel a node for Q. The five buttons
toggle individual band bypass; Ctrl-click solos one band's EQ, and repeating restores
the previous bypass states. The selected
band has exact values below the graph. Frequency, gain, Q, and EQ bypass support
existing MIDI learn. Room EQ stays in projects and session settings, separate
from sound presets. The live master EQ also offers [whole-EQ A/B capture and timed
transitions](docs/EQ_AB_MORPH.md): one timer for all five bands, optional A → B → A
looping, a four-minute default maximum, and an INI range up to four hours per leg.
See [Master Performance EQ](docs/MASTER_EQ.md).

![Master / Room EQ and limiter](docs/images/master-performance-eq.png)

The limiter is a safety boundary for extreme synthesis and feedback. Gain should still
be managed at Sister INPUT/internal OUT, the source mixer, effect slots, and feedback
controls.

## Starting a new project

**NEW** in the canvas toolbar starts a blank session without closing TapeSister.
The confirmation offers **SAVE & NEW**, **DISCARD & NEW**, and **CANCEL**; Cancel
is selected initially. Saving must finish successfully as a complete TSR project
before the session clears. Cancelling or failing the save keeps the session.

New clears Sample pages and the Record bank, TrackSister, Mosaic, routing, Matrix
instances, pedalboard settings, playback buffers, and undo history. Audio-device,
MIDI, palette, and user-preset settings remain available. Finish or cancel an active
recording/edit gesture first. Saved projects and recording archives stay on disk.

![New project confirmation](docs/screenshots/new-project-confirmation.png)

## Portable project folders

Saving `Terra Night.tsr` creates one movable `Terra Night/` folder containing:

```text
Terra Night/
├── Terra Night.tsr
├── manifest.txt
├── sister-state.ini
├── project-data/
└── samples/
```

The TSR and project data preserve complete editable state. `samples/` contains an
ordinary 16-bit PCM WAV for every occupied Sample and REC tile, with standard tuning
and loop metadata for extraction or interchange.

Mosaic's layout is stored in `project-data/mosaic.tsm`; its shared source versions
are lossless 32-bit float `mosaic-000.wav`, etc., in the same directory.
Pattern snapshots additionally store `pattern-*.score`, `.cells`, `.assets`, and
lossless float WAV assets there.

Move, share, or back up the complete named folder. The persistent `Captures/` archive
remains outside projects by design.

![Project overwrite confirmation](docs/images/manual/project-save.png)

## MIDI Learn and TapeHead status

Current MIDI support includes Note On/Off, 7-bit CC, channel-specific 14-bit pitch
bend, velocity, channels 1–16 or Omni, All Notes Off, a 64-voice sample pool, and the
shared QWERTY/FM performance path. `Ctrl+Shift+M` opens Ableton-style MIDI Learn across
both windows; safe controls are highlighted, mappings use Pickup takeover by default,
and assignments are stored globally in `tapesister.ini`. Ice-cyan controls are
available, pale ice is armed, and electric blue is already mapped. Button targets
accept Note or CC while continuous targets accept CC or pitch bend, so high-resolution
fader jitter cannot steal a pending tile assignment.

![MIDI Learn across the active tile positions](docs/images/midi-learn-main.png)

The sixteen tile targets always address positions 1–16 on the active Sample page.
Sister Machine exposes its live tape, mixer, Fallout, pedalboard, transition, timer,
LFO, and Rise controls while excluding destructive editing and file operations. See
the [MIDI Learn chapter](docs/USER_MANUAL.md#midi-learn-and-performance-controllers)
for controller setup and unmapping behavior.

FT2 LINK provides atomic folder-based exchange with Tapehead. For real-time audio,
Tapehead can select **TapeSister Live Link** as its output and appear as TapeSister's
fifth musical source without opening another hardware device. See the
[Live Link guide](docs/LIVE_LINK.md).

`Ctrl+Tab` moves directly between running TapeSister and Tapehead instances without
changing either workspace. It remains available when Live Link audio is off.

## Build on Linux

Install dependencies once:

```bash
sudo apt install build-essential cmake git libsdl2-dev libasound2-dev
```

Build the application and bundled CDP8 runtime:

```bash
bash build.sh
./build-linux/tapesister
```

Plain `make` delegates to the same complete release build. Development checks remain:

```bash
make test
make stress-sister
make benchmark-sister
```

Use `--diagnostic-audio` for optional callback, device, buffer, and external-input
diagnostics.

### Windows audio coexistence

TapeSister defaults to `audio_backend=Auto`. On Windows, CONFIG can also select
ASIO, WASAPI or DirectSound; SAVE CONFIG applies changes without closing the app. The
CFG `ON:` label identifies the backend actually running. Native ASIO puts Master,
ordinary input and Insert Send/Return on one multichannel duplex driver clock,
without the independent Insert queues. See [ASIO setup](docs/ASIO_AUDIO.md) for
MOTU and VB-Audio Matrix routing. Finish or cancel recording before changing audio setup.
Auto/WASAPI shared mode remains available for TapeHead, REAPER or VB-CABLE;
hardware-driver sharing and exclusivity rules still apply.

CONFIG has **INPUT RANGE** and **OUTPUT RANGE**, each with **FIRST** and **LAST**.
For a ten-output interface, choose output FIRST 1 / LAST 10, then SAVE CONFIG.
ALL follows the device's channel count. This works on Linux and Windows: JACK
creates only the selected numbered ports; ASIO opens the selected physical ranges;
WASAPI/DirectSound and other SDL backends silence channels outside the range.
Channel numbers stay fixed (3–10 remains OUT 3–10). **REC** chooses the recording
input mode independently. **SPEAKER SETUP** names and maps up to 16 speakers;
the routing matrix hides speakers and output pairs outside the available range,
retaining their routes. JACK's input/master labels refer to application ports;
connect them to hardware in the JACK graph. See [channel setup](docs/AUDIO_CHANNEL_RANGES.md).

Configured and active devices are tracked separately. A named output or input is
never silently replaced with the system default. If a named output fails at startup,
TapeSister offers Retry, a temporary explicitly approved system-default output,
continued operation without physical output, or Exit. Capture hardware is opened only
while matrix input routes, EXT, external recording, or input monitoring need it; capture loss does not stop
tiles, FM, audition, or Sister's internal sources. CONFIG shows connection state, while
stderr and `tapesister-diagnostic.log` record the active backend, real SDL device IDs,
negotiated format, rate, channels, buffer, fallback state, and last error.

See the [Windows audio validation checklist](docs/WINDOWS_AUDIO_VALIDATION.md) before a
release build is signed off on physical Windows hardware.

## Build on Windows

From an MSYS2 **UCRT64** terminal with CMake, Ninja, SDL2, and the UCRT64 toolchain:

```bash
powershell.exe -ExecutionPolicy Bypass -File scripts/build-windows-portable.ps1
```

That single command builds TapeSister and the pinned native CDP8 runtime, stages the
Windows DLLs and assets, and creates the friend-ready archive at
`dist/TapeSister-Windows-x64.zip`. Its `TapeSister.exe` includes the application icon
and Windows product/version metadata. Extract the whole archive before running it; do
not separate the executable from its DLLs, `assets`, `cdp`, or `licenses` directories.

For an ordinary developer build without creating the ZIP, continue to use
`bash build.sh`. It stages the same runtime under `build-windows/`. Set
`TAPESISTER_BUILD_JOBS` to change the default two-job build.

## Technical documentation

- [SisterTracker playback](docs/SISTERTRACKER_PLAYBACK.md) — F10 embeds the original
  TapeHead editor and replayer, with tile bindings, original editing/undo,
  XM/MOD import, approximate IT conversion, optional raw-file import, XM export,
  instrument tiles, a TRK control for 2–32 tracks, Song and FastTracks
  transport, live pan/balance markers on the scopes, Sister TRACK and final Main recording.
- [SisterTracker foundation](docs/SISTERTRACKER_FOUNDATION.md) — stage 1 song model,
  stable tile identity, native persistence, and migration.
- [Realtime Capture](docs/CAPTURE_WORKFLOW.md)
- [FM Source Model](docs/FM_SOURCE_PLAN.md)
- [Native DSP Transform](docs/DSP_TRANSFORM.md)
- [Curated CDP Transform](docs/CDP_TRANSFORM.md)
- [Bundled CDP8 Runtime](docs/CDP8_RUNTIME.md)
- [FT2 Exchange](docs/FT2_EXCHANGE.md)
- [Tapehead Live Link](docs/LIVE_LINK.md)
- [Sister Audio Buses](docs/SISTER_MACHINE_AUDIO_BUSES.md)
- [Sister Headless Engine](docs/SISTER_MACHINE_HEADLESS_ENGINE.md)
- [Sister Live Routing](docs/SISTER_MACHINE_LIVE_ROUTING.md)
- [Sister Performance State](docs/SISTER_MACHINE_PERFORMANCE_STATE.md)
- [Sister Live Buffer](docs/SISTER_MACHINE_LIVE_BUFFER_CANVAS.md)
- [Sister Soak/Bleed](docs/SISTER_MACHINE_SOAK_BLEED.md)
- [Sister Fallout](docs/SISTER_MACHINE_FALLOUT.md)
- [Sister Realtime Audit](docs/SISTER_MACHINE_PR11_REALTIME_AUDIT.md)
- [Universal TapeSister/TapeHead Palette](docs/UNIVERSAL_PALETTE.md)
- [Routing Matrix](docs/ROUTING_MATRIX.md)
- [ASIO Audio](docs/ASIO_AUDIO.md)
- [Audio Health](docs/AUDIO_HEALTH.md)
- [Windows Audio Validation](docs/WINDOWS_AUDIO_VALIDATION.md)
- [Third-party notices](THIRD_PARTY_NOTICES.md)

FM Logic also has a [twelve-voice Unison toggle](docs/FM_UNISON.md): set voice 1,
make a detuned ensemble with three lower voices, and toggle back to the original.
**Grave** opens Mosaic; **Shift+grave** opens FM.

Mosaic has a [drawable arrangement volume envelope](docs/MOSAIC.md#arrangement-volume-envelope)
that stretches with the timeline and links its endpoints during Repeat.

### Routable compressor

F9 → **COMP** opens the stereo compressor: separate **COMP IN** and **COMP SC** inputs, five controls, bypass, and gain reduction. Route a TrackSister kick to COMP SC to duck Mosaic, Prism, or selected sources. See [routing, controls, and project compatibility](docs/ROUTER_COMPRESSOR.md).
