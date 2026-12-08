# TapeSister User Manual

**F9**, tile right-click, and TrackSister track-header right-click open the
[routing matrix](ROUTING_MATRIX.md). Read from a source row to its checked
destination columns. New tracks own their routes; **Use Tile** explicitly enables
inheritance. Middle-click a tile to rename it; middle-click an IN row or OUT
column in the matrix to name hardware.

TapeSister is a standalone sound-making, sample-sculpting, and performance instrument.
It can generate material, reshape imported recordings, build related sound families,
arrange events in Mosaic, capture live performances into new tiles, and send sound through Sister Machine,
Fallout, and a four-slot effects pedalboard. It is designed to make playable audio,
not to hide sound behind a project format: saved projects include ordinary WAV copies
of every occupied tile.

This manual describes the current instrument. MIDI notes and global MIDI Learn are
supported, along with Tapehead's direct [Live Link](LIVE_LINK.md). FT2 Link folder exchange is described
in [TapeSister and TapeHead exchange](#tapesister-and-tapehead-exchange).

For a compact list of keys, gestures, ranges, and file types, see the
[Quick Reference](QUICK_REFERENCE.md).

## TrackSister pattern and song playback

**F10** opens embedded TapeHead inside TapeSister. Choose a tile in the mini canvas,
enter notes, and use **Play ptn.**, **Play sng.**, **Rec. ptn.** or **Rec. sng.**.
The default is eight tracks; **TRK nn** click/right-click or wheel adds/removes
pairs within 2–32 tracks. Removed tracks retain their data in the project.

TrackSister supports song orders, effects/tuning, LEN/FasTrax, block editing and
live capture. FOLLOW controls how playback moves the view; Space behavior depends
on Follow/live-edit state. F10 or Escape returns to the canvas without stopping
the score. F9 opens routing, and Ctrl+S/Ctrl+O save/open the host project.

Incoming MIDI note-on velocity controls playback and is recorded in the tracker
volume column, scaled from 1–127 to 1–64 (displayed as hexadecimal volume commands).
For example, velocities 32/64/100/127 record levels 16/32/50/64. Enable note editing
or Rec. ptn./Rec. sng. to write notes; merely auditioning does not record them.
This records the initial strike, not continuous pressure/aftertouch. With a Terra,
select the appropriate MIDI input/channel (OMNI for multiple channels) and enable
velocity transmission on the instrument. See the [complete TrackSister guide](SISTERTRACKER_PLAYBACK.md).

## Mouse wheel behavior

Wheel input supports fractional/high-resolution scrolling. Discrete controls
(such as keyboard range, lists and mode choices) use the whole increments
already accumulated by SDL. TapeSister preserves those increments while batching
input, including during slow scrolling or small pointer movements. Canvas zoom (current, parent and import-preview waveforms), ARP, EQ and
Mosaic continuous controls use the fractional amount directly. Canvas zoom
responds to each movement packet while keeping the pointer position anchored.

**Shift+wheel over the QWERTY keyboard** moves its range in semitones in both the
main and FM views while preserving held chords. Existing modifier meanings for
other controls remain unchanged. Compatible queued wheel packets are combined
without crossing pointer, key or button events. On current SDL builds, controls
use the pointer position recorded with the wheel event. Moving to another
parameter has a brief 120 ms handoff protection, without requiring an indefinite
pause; leaving a window retains the existing quiet-period protection.

## Contents

- [The instrument at a glance](#the-instrument-at-a-glance)
- [First run](#first-run)
- [The main window](#the-main-window)
- [Tiles, pages, and projects](#tiles-pages-and-projects)
- [Creating a new sound](#creating-a-new-sound)
- [Variation and sound families](#variation-and-sound-families)
- [FM Logic](#fm-logic)
- [Editing and sculpting audio](#editing-and-sculpting-audio)
- [Mosaic](#mosaic)
- [Recording and capture](#recording-and-capture)
- [TrackSister](#tracksister-pattern-and-song-playback)
- [Sister Machine](#sister-machine)
- [Routing matrix](#global-router)
- [External hardware](#external-insert)
- [The four-slot FX pedalboard](#the-four-slot-fx-pedalboard)
- [Fallout](#fallout)
- [Long transitions, LFOs, and compositional time](#long-transitions-lfos-and-compositional-time)
- [Master output, meter, and limiter](#master-output-meter-and-limiter)
- [Presets and parameter locks](#presets-and-parameter-locks)
- [Saving, moving, and extracting a project](#saving-moving-and-extracting-a-project)
- [Exporting and exchanging sounds](#exporting-and-exchanging-sounds)
- [Configuration](#configuration)
- [Performance safety and troubleshooting](#performance-safety-and-troubleshooting)
- [MIDI Learn and performance controllers](#midi-learn-and-performance-controllers)
- [Current boundaries](#current-boundaries)

## The instrument at a glance

TapeSister has four closely connected working areas.

1. **The main sample laboratory** holds independent sound tiles. This is where sounds
   are generated, imported, selected, edited, varied, looped, transformed, played,
   recorded, and saved.
2. **Mosaic** arranges freely placed events on a downward timeline. Each event plays
   its own pitched notes and loops through the shared effects and recording path.
3. **Sister Machine** is a live rolling-tape instrument with one moving write head,
   three playback heads, feedback, filtering, stereo weave, source routing, capture,
   and long-form recording.
4. **Fallout and the FX pedalboard** process the shared sound, with Sister powered on or off.
   Fallout produces unstable deterioration and generative change. The pedalboard holds
   four independently placed effects: Reverb, Delay, Distortion, or Grain.

The normal creative cycle is:

> Create or load material → shape it → make variations → perform it → capture the
> performance → use the capture as new material.

Nothing requires that exact order. Imported audio or raw data can be loaded and
immediately sent through Sister Machine; a blank tile can become a precisely timed
sound; a captured Sister performance can be cropped, varied, looped, and used as a new
Sister source.

## First run

1. Open **CONFIG** and choose the audio backend and output device. On Windows
   ASIO, choosing a driver in INPUT or OUTPUT links both to one duplex driver.
2. If you will record external sound, choose the input device and channel mode.
3. If you will play from MIDI, choose **AUTO FIRST**, a named MIDI input, or **OFF**,
   and choose **OMNI** or MIDI channel 1–16.
4. Save the configuration to apply audio changes in place. No app restart is
   needed; finish/cancel recording before changing audio setup.
5. Confirm the global **OUT** fader is raised and the meter responds when a tile plays.
6. Leave the **limiter** on while learning the instrument. The limiter protects the output
   before the final OUT fader.

TapeSister opens with usable defaults. Sister Machine is intentionally powered off at
startup; opening its window does not turn its audio engine on.

## The main window

![Main sample workflow with waveform, editor, and independent tiles](images/manual/main-sample-workflow.png)

### Header

The top row remains available across the main workspaces.

- **TAPESISTER / SISTER MACHINE** opens Sister Machine. `Tab` also opens it and moves
  keyboard focus between the two windows.
- `Ctrl+Tab` crosses to a running Tapehead and returns to whichever TapeSister window
  was last active. It leaves open panels, playback, routing, and recording untouched
  and works whether or not Live Link audio is enabled.
- **CONFIG** selects audio, input, MIDI, paths, palette, and performance defaults.
- **FT2 LINK** opens the current folder-based TapeSister/TapeHead exchange.
- **MOSAIC** or `grave` opens the arrangement; the shortcut returns to the
  main canvas when Mosaic is already open. `Ctrl+M` is an alternative. See
  [Mosaic workspace navigation](#mosaic-workspace-navigation).
- **CDP** or `Ctrl+Shift+P` opens the CDP Portal, also reachable from Mosaic, FM,
  and Sister Machine. Portal retains its own `Tab` source/result audition shortcut.
- **SAVE** saves the complete active project.
- **EXPORT** exports the selected tile or the complete sound collection.
- **EQ** opens the Master / Room EQ page, including the limiter toggle.
- **OUT** is the final speaker/file-output fader.
- The two meter lanes show the final left and right output.

### Waveform and editor

The large waveform is the active tile's editable audio. Its header reports tile number,
name, sample rate, duration, selection length, and other current state. The `S/L/R/M`
button cycles the display between Stereo, Left, Right, and Mono Sum without changing
the stored audio or the capture format.

Drag across the waveform to select. Click to move the edit playhead. Right-click to
play from the pointer. The wheel zooms around the pointer; `Shift+wheel` pans. The
selection and viewport belong to the tile and return when that tile is selected again.

The editor buttons beneath the waveform provide loading, creation, variation, looping,
Drone Maker, tuning, native DSP, CDP transforms, clipboard editing, gain, fades, crop,
selection, and playback operations. Most operations affect the selection when one is
present and the whole tile otherwise.

### Import preview and raw data

![File preview with QWERTY auditioning and updated shortcuts](images/import-preview-keyboard.png)

Click **LOAD** or press `Ctrl+O`, choose a file, and TapeSister opens an import preview
before it changes a tile. WAV, FLAC, MP3, and Ogg Vorbis are recognized from their file
contents and decoded automatically. The import dialog has **FILE BROWSER** and
**PREVIEW** tabs, and the preview shows the decoded waveform, format, sample rate,
channel count, duration, and frame count. Recorder-oriented extensible, RF64, and
multichannel WAV files use the general decoder when the sampler-metadata reader cannot
open them; multichannel material is downmixed to stereo.

In **FILE BROWSER**, highlight a recognized audio file and play it with
TapeSister's QWERTY keys. C4 plays the original pitch. Hold a key to hear the
note and release it to stop. Press `Space` to hear the whole file at its original
pitch, or press it again to stop. Changing selection or leaving the browser
stops the audition. Auditioning leaves the current tile untouched.
During loading or playback, `Escape` stops the audition first; another Escape
closes the browser. Double-click or **OPEN** still opens the full import preview.
Raw data needs that preview to choose its decoding settings. Spaces typed into
a filename or folder-name field remain normal text.

Filenames, paths, and filename entry fields display their actual uppercase and
lowercase letters, so `Drone-Mix.wav` remains visibly different from `DRONE-MIX.WAV`.

![Space auditions the highlighted file without importing it](images/file-browser-audition.png)

QWERTY or MIDI plays the preview at different pitches, with up to five simultaneous
notes. C4 plays at the file's original pitch; `F1`–`F8` choose the keyboard octave.
With Sustain off, release a key to stop its note. With Sustain on, released
notes finish or keep looping. Use `Shift+S` or the **SUSTAIN** button; turning it
off releases notes whose keys are up. Held notes follow live loop-selection changes;
changing octave keeps their pitches and key releases working. `Space` stops all
preview voices. Going back to files, changing decoding mode, or importing clears
held preview notes before replacing their audio. File-list typing remains normal.

The preview behaves like TapeSister's canvas. Click the waveform to position its
playhead, or drag across it to select part of the file and return the playhead to the
selection start. Both selection edges snap to nearby zero crossings to avoid a
discontinuity at the imported boundaries. Use the wheel for pointer-anchored zoom,
Shift+wheel or `Left`/`Right` to pan, and `0` to restore the complete-file view.
Middle-click clears the selection and returns the playhead to the beginning.

Hold `Alt` and wheel over a selection to expand it (up) or contract it (down).
Hover its left half to move the left edge, or its right half to move the right
edge, using the same zero-crossing steps as the canvas. While LOOP is playing,
both wheel resizing and selection dragging change the audible range without
stopping playback. The playhead stays in place if it still lies inside the new
range; otherwise it moves to the new start. Clearing the selection while looping
continues through the whole file. Editing a stopped preview does not start it.

`Space` or **PLAY PREVIEW** starts at the playhead and stays inside the selection when
one exists. After playback reaches the end, the playhead returns to the beginning of
that range so Space immediately replays it. `L` or **LOOP** continuously repeats the
selection—or the complete file when there is no selection—with a short boundary
crossfade. `Enter` or **IMPORT ALL** commits the complete file; `Shift+Enter` or **IMPORT
SELECTION** commits only the selected range. A contained sampler loop is retained and
translated into the range; a loop cut by the selection is omitted.

Decoding happens in the background, so the window continues updating during a long
MP3. `Escape` or **CANCEL** stops the decode and returns to the browser. When no preview
or raw-data adjustment is needed, Shift-click a file (or use Shift+Enter/Shift+Open) to
decode recognized audio and install it directly into the selected tile. Unknown files
still open in Preview as raw data so their interpretation can be checked.

`Escape`, **BACK TO FILES**, or the
**FILE BROWSER** tab returns to the same directory and highlighted file without changing
the destination; the cached preview remains available in the **PREVIEW** tab. Use
**CANCEL** from the file browser to leave LOAD completely, or `Escape` after
stopping any browser audition.

Any non-project file can also become sound as **RAW DATA**. This mode interprets its
bytes directly instead of requiring an audio container. Adjust the following while
watching and auditioning the preview:

- unsigned or signed 8-bit, signed 16/24/32-bit integer, or 32-bit float encoding;
- little- or big-endian byte order for multi-byte encodings;
- mono or interleaved stereo;
- sample rate from 8 kHz through 192 kHz;
- byte offset, with `Shift` selecting a larger step;
- optional peak normalization.

The source file and destination tile remain untouched while settings change. Different
interpretations can sound radically different: sample rate changes speed and pitch,
channel and offset choices change byte alignment, and encoding or byte order changes
the waveform itself. Click **AUTO** / **RAW DATA** or press `Ctrl+R` to switch modes when an
ordinary audio file should be deliberately reinterpreted as bytes. If a waveform
selection is active, accepting an import proceeds to the existing **PASTE / FIT /
CANCEL** choice instead of replacing the whole tile.

### Import a folder of sounds

Open **LOAD → IMPORT FOLDER**, or press `Ctrl+Shift+O` from the main workspace
or LOAD browser. Navigate into the desired folder, then click **IMPORT FOLDER**.
Double-clicking a directory enters it; **UP DIR** goes back. Cancel returns to
the ordinary file browser. Dropping a folder on the main sample workspace also
starts a folder import.

Each WAV, FLAC, MP3 or `.ogg` file directly in that folder becomes a separate
tile, in case-insensitive filename order. Empty, unlocked destinations are filled
in Sample page/slot order, and more pages are added when needed. Occupied and
locked tiles, existing audio buffers, edit histories and routing are preserved.
Imported files use the same C4-unity playback and loop/stereo handling as LOAD.
Subfolders, links, unrelated files and unreadable audio are skipped; the status
bar reports the imported count, destination pages and skipped counts. Raw-data
and song/project imports continue to use single-file LOAD.

The decoder works in the background while existing playback continues. **Escape**
or **CANCEL** stops it before any tiles are added. A cancelled import, a folder
with no readable audio, a capacity failure, or changed destinations leaves the
collection unchanged. Finish any active tile capture or Mosaic audio edit first.
While the REC bank is selected, imports still go into the Sample collection.
Save the project normally to retain all imported tiles and added pages.

### Lower workspaces

In the main canvas, the number keys choose the lower area:

- `1` — Sample Tiles. Press `1` again to cycle through Sample pages.
- `Shift+1` — external REC BANK.
- `2` — performance keyboard.
- `3` — CDP processes. Press again to change CDP page.
- `4` — native DSP processes. Press again to change DSP page.

The bottom status line explains the most recent action. Undo depth and limiter gain
reduction appear at the right side of that line.

## Tiles, pages, and projects

Each Sample page contains 16 independent tiles. A tile owns all of the following:

- mono or stereo audio;
- name, tuning, loop, selection, playhead, and viewport;
- its FM genome when the current material still corresponds to it;
- processing state and edit timeline;
- a private 20-step Undo/Redo history;
- protection state and capture provenance.

**PLAY ON SEL** above the sample bank controls click audition. It starts on;
turn it off to select an occupied tile for editing without launching or releasing
its playback. Existing tile layers continue, and explicit Play/QWERTY/MIDI still
work. The toggle lasts for the current session and stays set while changing views.
With it on, clicking an occupied tile selects and auditions it. Clicking an empty tile selects the
destination without playing. Double-clicking an empty tile creates editable silent tape.

![PLAY ON SEL above the sample bank, with REC FILE in the footer](images/main-play-on-select.png)
Clearing a tile leaves that empty destination selected.

Use **+ PAGE** when more than 16 sounds are needed. Pressing `1` while Sample Tiles is
already visible cycles through the existing pages. The REC BANK is separate from this
page cycle.

These Sample banks also supply Mosaic's Sources browser. A placed Mosaic event owns
its playback settings and shares the source audio until an audio edit is accepted.
Changing one event never changes every use of that bank tile. See [Mosaic](#mosaic).

### Tile borders and marks

- The active editing tile has the main active outline.
- A tile being previewed receives its separate preview mark.
- Sister source membership uses its own split-color perimeter.
- A live Capture destination flashes with a recording outline.
- A loop marker appears on tiles that contain a loop.

### Protected tiles

Protection prevents an accidental overwrite or destructive family replacement. A
protected tile can still be played and can still participate as a Sister source. Unlock
it deliberately before replacing or clearing it.

## Creating a new sound

### Immediate Create

1. Click an empty tile.
2. Click **CREATE**.
3. TapeSister rolls a fresh sound from its FM palette into that tile.
4. Audition it with Space, the tile, the onscreen keyboard, QWERTY, or MIDI.

The **NEW** row above CREATE has four independent directions: **DRONE**, **PERC**,
**MELODIC**, and **EXPERIMENTAL**. Combine any of them. They guide the next Create;
changing these buttons does not alter an existing tile. With all four off, ordinary
left-clicking **CREATE** starts independently on every click, whether the
tile is empty or already occupied. It draws from simple tones, layered drones,
evolving drones, percussive sounds, softer filter openings, and wild FM. Drone and
Extreme may therefore appear as part of a new roll. Each family has randomized
settings; no family is held between clicks.

The previous tile's waveform, Unison state, internal Drone/Extreme switches, pitch locks,
mutation permissions, and render duration do not constrain a new Create. Use
**VARY** to develop the current material and **VARY with CHAIN** to put a related
child in another tile. **Shift-CREATE** is the direct route to basic waveforms.
The same fresh palette applies when Create stamps into a waveform selection;
the surrounding audio is preserved.

Drone creates a continuous loop and stores its loop points. Perc generates kicks,
snares, hats, cymbals, toms, wood-like hits, bells, and digital percussion with
individual attack/decay profiles. Melodic favors a stable pitch center. Experimental
favors unusual modulation, noise, and interactions; it is separate from Extreme's
wider parameter limits. Perc + Drone repeats articulated events across the loop;
Perc + Melodic favors tuned strikes. All combinations are valid.

The same four buttons in FM Logic shape the preview immediately and also update the
next Create choice. FM opens a selected tile's saved patch; simply opening an old
tile does not change the independent NEW choice. APPLY saves the preview; RANDOMIZE
and VARY develop its stored directions while honoring their mutation permissions.
Explicitly adding Perc or Melodic revoices the preview for that direction. Removing
a direction releases its constraint without restoring previously replaced parameters.
**Shift-CREATE** retains its explicit basic-waveform cycle. Right-click CDP rolls
remain subsequent transformations and may change the sound's original character.
See [Create sound directions](CREATE_DIRECTIONS.md) for combinations and examples.

### Simple oscillator sources

**Shift-click CREATE** to cycle **Sine → Square → Saw → Triangle**, then back to
Sine. The status line names the sound and the next choice. The cycle advances only
when creation succeeds. Each preset starts with one steady C4 oscillator, eight
seconds long, with the other voices off, no LFO, no attack noise, and no modulation.
The FM Filter page shows **CLEAN**, which bypasses the filter and fixed output
coloration. Select LOW, HIGH, or BAND to add that processing again. Clean sums use
constant peak attenuation when needed, so stacking voices does not hard-clip them.

These are editable FM sounds: open FM LOGIC to change the oscillator, add voices,
or enable Unison. Disabling Unison restores the original single-oscillator patch.
A waveform selection receives a stamp while the surrounding audio remains intact;
Undo removes that stamp. The same Create gesture works inside a Mosaic event editor.

An existing silent tile with no saved FM patch opens as a blank synth: all voices
off and no hidden transient or modulation. Enable V1 for a clean sine. Disabling
every voice in any FM patch silences its attack exciter too. This applies to the FM
preview; Create/Apply still reject renders with no usable signal.

### CREATE and CDP variations

CREATE has two independent dice rolls and a way back to the clean sound:

| Gesture on CREATE | Result |
| --- | --- |
| Left-click | Generate a fresh FM sound |
| Shift-left-click | Cycle clean Sine → Square → Saw → Triangle sources |
| Right-click | Render a random CDP variation of the retained clean waveform |
| Middle-click | Cancel the pending CDP variation and restore the retained clean waveform |

Left-click until the FM sound interests you, then right-click to explore CDP versions.
Successive right-clicks start from the same clean waveform; they do not stack the last
CDP result. A right-click during a render queues one more roll. Middle-click restores
the clean version without rolling a new FM sound. A later manual edit or a different
source cannot be overwritten by an old restore operation.

Selection-based creation retains the surrounding audio. When working on a Mosaic
event, these audio edits join that event's working changes and use the destination
choice when you return to Mosaic. See [Editing a Mosaic event](#editing-a-mosaic-event)
and the [CREATE palette notes](CDP_EXPANSION.md).

### Create a sound at a precise length

This is one of TapeSister's most useful workflows.

1. Double-click an empty tile to create silent tape.
2. Resize the canvas if necessary.
3. Drag a selection whose readout matches the desired duration.
4. Click **CREATE**. The generated sound is fitted into that exact selected interval.
5. Click **VARY** as many times as desired; each variation answers the sound currently
   inside the selection and retains its duration.
6. When the result is ready, click **CROP** to remove the surrounding silence.

The crop is immediately written back to the selected tile, so re-clicking it cannot
restore the discarded silence or an old selection. Undo returns to the pre-crop canvas;
Redo restores the precise cropped sound.

### Silent tape and pasted timelines

With no clipboard timeline, a double-clicked empty tile starts as one second at
44.1 kHz. When the clipboard contains material copied from another timeline, the blank
canvas adopts that source duration and sample rate so **PASTE** can return the material
to its original position.

## Variation and sound families

![Related sounds generated from a current tile](images/manual/create-and-variation.png)

**VARY** responds to the audible material that exists now.

- If a freshly created tile still exactly matches its FM genome, Vary can alter that
  structure directly.
- After Draw, Tune, Warp, Smear, Tear, Body, Edge, Drift, Paste, or another destructive
  edit, Vary derives its response from the resulting waveform.
- With a selection, Vary replaces only that interval with a duration-matched response.
- With no selection and **CHAIN OFF**, Vary replaces the active tile as one Undo step.
- With no selection and **CHAIN ON**, Vary places the response in the next empty tile
  and makes that new sound the next handoff.

**RANGE** controls how far a relative can move. Low values preserve recognizable family
traits. High values permit larger changes in spectrum, envelope, motion, pitch relations,
and structure. Zero produces an exact copy.

Family locks preserve duration, loop, pitch, or envelope while related sounds are made.
Trajectory/Path mode uses each new relative as the source for the next, allowing a bank
to drift over generations rather than repeatedly orbiting one original.

Selection Chain stamping is a different but related performance tool: a Vary stamp
advances the same-width selection to the right with a small crossfade, and the preceding
stamp becomes the next source.

## FM Logic

![The six-voice FM Logic workspace](images/manual/fm-logic.png)

Press **Shift+grave** (Shift plus the backtick key) or open **FM LOGIC** from the Family area.
The workspace has six-operator FM routings plus a twelve-voice Unison toggle. Its preview is
temporary until **APPLY** is pressed.

`grave` selects Mosaic; pressing it in Mosaic returns to the main canvas.
`Shift+grave` selects FM; pressing it in FM returns to the main canvas (or active
event editor). Switching between FM and Mosaic keeps the parked FM patch available
for the next explicit `Shift+grave` on the same unchanged tile. Selecting a different
tile or changing/deleting its source opens the newly selected sound; an empty
destination starts a fresh FM patch. Visiting Sister with `Tab` preserves the
current workspace and edited event. Workspaces open maximized with native window
controls. Alt+Enter (or Alt+F11) toggles fullscreen in the focused window. Audio
Health and the FX Canvas F2 name/color editor open as smaller draggable windows.

### Pages

FM Logic provides seven pages through the same compact control area:

- Pitch
- Wave
- LFO Rate
- LFO Depth
- LFO Type
- Filter
- Structure

Six **VOICE** buttons enable or disable voices. Permission buttons determine which
domains Randomize and later variations may change. The visible page is protected during
Randomize, which makes it possible to hold one aspect steady while exploring the rest.

### Twelve-voice Unison

Shape voice 1, then press **UNISON**. The compact button highlights while nine
voices at 0, ±7, ±12, ±19 and ±26 cents play alongside three voices an octave
below, at 0 and ±7 cents. **VOICES 1–6 / 7–12** switches the voice controls.
Each oscillator remains editable; **Shift+wheel** adjusts its pitch by one cent.

Press **UNISON** again to restore the complete original patch. Edit that source
and activate Unison again to build a new stack. **APPLY** stores both the active
sound and original source, preserving the toggle after save/reopen. Switching
off replaces edits made to the stack; the source is the next activation's basis.

This remains reversible after editing voices 7–12 or restoring a quiet source.
Sound edits update the full preview in the background; **UPDATING** appears while
it catches up. Rapid edits coalesce, and only the newest result reaches the
waveform and held notes. Quiet settings replace the previous preview with their
actual output. Applying a tile still requires a usable signal.

Unison enables Drone and Pitch Lock, protects Structure from randomization, and
copies voice 1's waveform/LFO settings. Your global filter remains. For a saw
ensemble, start with SAW, LFO OFF, a 6000 Hz low-pass and 20% resonance.
[FM Unison](FM_UNISON.md) shows both banks and explains older-tile compatibility.

### Pitch behavior

The Pitch page provides a pitch lock, pitch-class root, and scale. Available scales are
Chromatic, Major, Minor, Pentatonic, and Whole Tone. Pitch Lock preserves the six ratios.
With pitch open, varied ratios are snapped into the chosen tonal set. **APPLY PITCHES**
deliberately snaps enabled voices even when Pitch Lock is on.

MIDI note 60/C4 is the universal unity key for newly rendered FM material.

### Randomize, Apply, and Make Bank

- **RANDOMIZE** creates a new permitted genome and immediately updates the preview.
- **APPLY** prints the preview into the active tile. With Chain on, it uses the next
  empty tile.
- **COUNT** selects 1–16 total sounds, including the original. Wheel to adjust, click
  to advance, or Shift-click to go backward. The default is 16.
- **MAKE BANK** places the exact patch in tile 01 and creates Count minus one relatives
  at the current Range. Chain off derives them from tile 01; Chain on makes a trajectory.
  Replacing a page affects only the first Count tiles. Tiles beyond Count are preserved.

If the page is full, TapeSister asks whether to replace the page, create a new Sample
page, or cancel. A protected tile within the destination count prevents replacement.

### Drone and Extreme

**DRONE** is now one of the combinable sound directions above the FM preview controls.
New directed drones use a continuation crossfade and keep their full loop duration.
**DRONE + PERC** retains attack transients and repeats each component's decay inside
the continuous loop. Pulse rates close on a whole number of events at the boundary.
Stored older patches retain the previous renderer, including its zero-boundary trim,
until an explicit direction is applied. Extreme remains a separate bottom-row button.

**EXTREME** opens much wider ratios, depth, feedback, resonance, filter motion, and
per-voice LFO ranges. It does not disable safety: finite checks, DC rejection,
saturation, and bounded output remain active. Extreme is most useful when treated as
an invitation to find unstable material and then sculpt it into something playable.

The visible piano now spans 33 semitones with extended SunVox-style physical
note rows. Hold the mouse button and drag across it to play successive notes;
Shift-click/HOLD and ARP EDIT keep their chord/selection behavior. See the
[full key map](QUICK_REFERENCE.md#qwerty-note-keyboard) and
[dragging guide](KEYBOARD_SUSTAIN.md#extended-keyboard-and-dragging).

QWERTY and MIDI can play the live FM preview. With the piano visible, Enter plays
a note; use **APPLY**, `A`, or keypad Enter to print the preview. **HOLD** latches or releases the current
synth chord. FM can also be recorded directly through REC BANK **SRC SYNTH** without an
external input or operating-system loopback.

## Editing and sculpting audio

### Selection and playback

- Drag in the waveform to make a selection.
- Click to place the edit playhead.
- Right-click to play from the pointer.
- Space plays the selection when one exists; otherwise it plays from the edit playhead.
  Press Space again for an immediate stop.
- **PLAY ALL** and **PLAY SEL** audition the whole tile or selection once.
- **PLAY VIEW** toggles visible-range playback for QWERTY, MIDI and onscreen
  keyboard notes. Its highlighted state makes zoom/pan affect those notes;
  when off, zoom/pan only changes the display. LOOP/HOLD still controls repeat.
  With PLAY VIEW on, Space auditions the visible range once at its current bounds.
- **SEL VIEW** captures the visible region as a fixed selection and turns PLAY
  VIEW off. Subsequent zoom/pan leaves that selection in place. Saved loop points
  retain their normal priority for played notes.
- **ZOOM SEL** fills the display with the selection. **SHOW ALL** or `0` restores the
  complete tile.

All normal audition follows the tile's current tuning without rewriting its audio.
Changing ROOT/PITCH updates an audition that is already running.

### Core edits

The Edit page provides Copy, Cut, Paste, Fit, Reverse, Normalize, ±3 dB, Fade In,
Fade Out, selection tools, and Crop.

- **PASTE** keeps the copied sound's duration. Into a selected destination it replaces
  that range and may change the tile length. With no destination selection it returns
  to the clipboard's original timeline position and extends the canvas only if needed.
- **FIT** stretches or compresses the clipboard into the destination selection and
  keeps the canvas length fixed. Its pitch changes with its playback rate.
- **CUT** performs a ripple removal, smooths the join, and normally adds silence at the
  right so the canvas duration remains fixed.
- **CROP** keeps the selection as the complete tile.
- **NORM**, gain, and fades affect the selection when present.

Undo/Redo is tile-local and holds 20 steps. Switching tiles does not exchange histories.

### Canvas duration and grid

The `/2` and `X2` controls change the complete tape length. The left and right canvas
handles can also be dragged. Grid snapping cycles through Off, Zero-Crossing, and Time
Grid modes. Canvas resizing is one Undo step; Escape during the drag restores the
starting state.

### Draw

**DRAW** turns a left-drag into a mirrored amplitude-profile pencil:

- center line: silence/0×;
- half height: unchanged/1×;
- outer edge: 2× amplitude.

Tap Shift during a stroke to lock a point and continue as a straight polyline segment.
Release commits the complete stroke as one edit. Escape during drawing restores the
untouched audio; Escape while idle turns Draw off.

### Body, Edge, and Drift

These material macros reinterpret the current waveform rather than layering a hidden
effect over it. They are useful for quickly changing weight, transient character, and
motion before asking Vary to respond. `Ctrl+wheel` over a macro gives fine preview;
releasing Ctrl commits the full gesture as one edit.

### Warp, Smear, and Tear

Warp, Smear, and Tear are spring-loaded destructive gestures. They operate on the
selection when present and the tile otherwise. Their stereo implementation uses one
linked mapping or packet decision for both channels, preserving left/right identity.
Escape cancels a live gesture.

### Tape-length and zero-crossing gestures

While the pointer is over a selection:

- `Alt+wheel` expands or contracts the endpoint on that side of the selection center.
- `Shift+Alt+wheel` changes tape length by semitone steps around the playhead.
- `Ctrl+Shift+Alt+wheel` makes the same change in cent steps.
- `Ctrl+wheel` rotates the waveform through zero-crossing candidates.

The gesture remains a live preview until the modifiers are released, then becomes one
Undo step. Escape restores the original.

### Drone Maker

Select material and press **DRONE FX** to construct a purpose-built seamless loop. Drone
Maker finds a quiet overlap-safe crossing, rotates the selected halves, and crossfades
the internal seam. Preview Loop repeats the temporary result without changing the tile.

- **COPY NEW TILE** creates an independent loop tile.
- **REPLACE SELECTION** splices the drone into the source and selects the exact result.

The crossfade can be adjusted in the dialog with its handles or wheel. Both commit modes
support Undo/Redo.

### Native DSP and CDP

Press `4` for native DSP and `3` for CDP. Left-clicking a process tile applies its saved
settings immediately. Middle-click opens the detailed Transform workspace.

The Transform workspace keeps the source untouched while rendering. Audition the
temporary result, adjust controls and scope, then press **APPLY** to make one Undoable
edit. A canceled or failed render never alters the tile.

Native DSP is always available. CDP uses the bundled pinned CDP8 runtime in standard
release builds. The visible CDP catalog can be selected in `tapesister.ini`.

**CDP Portal** is a separate exploratory workbench: open it with **Ctrl+Shift+P**
or the CDP panel's **PORTAL** button. It has source/result waveforms, audition
loops, render history, and 64 processes across searchable waveset, spectral, time/tape, filter, grains, lo-fi/modulation, level, and delay families. Spectral
analysis and resynthesis happen automatically around the selected CDP process.
The original 32 curated instruments remain available.

The QWERTY note rows also work inside the Portal: play its selected Source or
Result at different pitches, or hold up to five notes as a chord. C4 is the
original pitch; F1–F8 choose octaves. Notes follow the audition selection and Loop
setting, and release when you let go. Typing in a text field does not play notes.

Save discoveries as recipes or pin them as personal process tiles. **MANAGE
TOOLS** lets you rename, update, replace, and remove numbered saved slots.
Update copies current settings while retaining the destination's name; Replace
can change the process too. Collection changes require confirmation and persist
separately from audio projects. See the illustrated [CDP Portal guide](CDP_PORTAL.md)
for the complete workflow and process-family controls.

**CHAIN TOOLS → SUPERSAW TIGHT / SUPERSAW / WITCH SAW** renders nine centered
unison layers from a saw, FM sound or other tile. Choose a fixed detune voicing,
adjust COLOUR and OUTPUT, then Apply or New Tile. The resulting audio works
with normal Mosaic notes, loops, volume, pan and fades. See the
[supersaw source recipe and audition project](SUPERSAW.md).

The Filter family adds Notch, Band Pass, Low Pass, High Pass, Sweeping Band, and
Phasing. Wheel over parameter labels to reach additional controls, including the
explicit decay tail. Smaller acuity values give narrower, more resonant filters;
frequency limits depend on the source rate. Sweeping Band moves automatically
between two frequencies, while Phasing adds fixed-delay coloration.

The Grains family adds Granular Pitch, Granular Time, Grain Scramble, and Grain
Density. These cut grains from any mono source, including sustained audio.
Granular Time uses input velocity (0.5 roughly doubles duration); Granular Pitch
changes pitch without tape-style time scaling. Scramble searches backward for
grain material; Density below one leaves gaps. These modes include native random
scatter, so saved settings can give different textures on successive renders.

Some operations are intentionally unavailable for linked stereo material until their
channel relationship can be preserved exactly. TapeSister reports that boundary rather
than silently folding the tile to mono.

## Canvas and instance EQ

Click **EQ** beside the waveform's S/M/R/L display control to open a five-band
overlay for the selected tile. Drag curve points, wheel Frequency/Gain/Q, and
right-click to reset. Space auditions, Apply commits one undo step, and Cancel
keeps the original. Reopening EQ adjusts the same curve. Rendering happens in a
worker; ordinary committed playback uses cached audio. See [Canvas EQ](CANVAS_EQ.md)
for the rendering, pitch and external-transform behavior.

Double-clicking a Mosaic card opens the same editor for that instance. Returning
to the arrangement uses Update Instance / Update All / Create Tile. Its pre-EQ
audio and settings save with the project.

![Canvas EQ](screenshots/performance/canvas-eq.png)

## Performance Transport

Open **CFG → Transport**, **F11**, or **Ctrl+Shift+Space** for the floating
three-channel ARP, TrackSister, and Mosaic mixer. **Alt+F11** toggles fullscreen.
Each channel has group selection, independent Play/Pause/Home (ARP uses
Play/Stop/Home), and a smoothed Silent-to-+6 dB gain fader. Double-click or right-click a fader for 0 dB.
**Always on Top** keeps the window visible above the workspaces.

Play Group resumes checked players; Pause Group holds TrackSister at its current
row and Mosaic at its current time. Return to Start explicitly rewinds them.
Legacy Restart Together settings no longer change Play. **ARP Clock** links
ARP note intervals to TrackSister quarter/eighth/sixteenth notes, including tempo
changes; Local restores the saved slot timings. Mosaic shares transport while
keeping its own tape speed and pitch. These settings save with the project.
**Shift+Space** controls the checked group. Play Group highlights while any checked
player is running; Pause Group highlights when all checked players are stopped.
Buttons light while pressed, and momentary actions such as Return to Start flash
briefly. Individual players and visualizer toggles also show their active state.
See [Performance Transport](PERFORMANCE_TRANSPORT.md).

Double-click an occupied tile in TrackSister to open its editable canvas on the
correct Sample page without stopping the tracker. F10 returns.

## Mosaic

A project can hold up to 16 named canvases. Open **GALLERY** or press **Ctrl+G**
to create, rename and enter them. **Ctrl+Page Up/Down** turns pages manually,
crossfading into Start, Resume or a stored marker. Each canvas keeps its own
cards, loops, envelope and markers; sound banks and effects are shared.
[Gallery controls and saving](MOSAIC_GALLERY.md).

![Mosaic with freely placed events and a downward playhead](images/mosaic.png)

Mosaic turns the existing sample playback into an arrangement. Time runs from top
to bottom in seconds. Horizontal position and width provide visual space; neither
changes pan or pitch. Events playing at the same time sit side by side with a small
gap. Events may meet exactly end to end. There are no tracks or required beat grid.

### Your first arrangement

1. Open **MOSAIC** or press `grave` (the backtick key).
2. Drag an occupied source from the left-hand browser onto the canvas. Its top
   edge sets the start time; a waveform ghost shows the proposed placement.
3. Double-click the event to open its editor. Choose notes on the keyboard and
   **EVENT LOOP** or **EVENT ONCE**, then return with **MOSAIC** or Escape.
4. Extend a loop by dragging its bottom edge. Drag another source alongside it
   to hear overlapping events. Press Space to play or pause.
5. Enable **FOLLOW** to keep the moving playhead visible. Middle-click to seek.
6. Click **REC FILE** to record the final output; click the recording button again
   to finish the file. Recording continues while you edit or visit Sister Machine.

### Sources and bank pages

Sources browses every Sample bank, including pages made in FM Logic or the main
canvas. **BANK 01**, **BANK 02**, and later banks keep their original numbers and
16 slot positions, including empty slots. The arrows below Sources move through
these banks and then **EVENTS** pages containing audio versions used by placed events.
**CREATE TILE** adds a card beside the original and a reusable source in a free
Sample-bank slot. **UPDATE INSTANCE** replaces just the current card and adds its
edited source to a free Sample-bank slot. Both create a bank when needed.
**UPDATE ALL** changes every card sharing the source and replaces matching source
tiles across the Sample banks. It preserves each card's timing, notes and mix
settings; custom source regions scale when the audio length changes. The main
editor keeps its selected bank/slot. Arrangement Undo restores the cards; bank
publication remains in place.

Browsing Sources does not change the main editor's active bank or Sister's routing.
Returning from FM shows its active bank with the correct bank number; the original
bank remains accessible. Click a source to highlight it, then drag it into place.

### Pitch, repetition, and one-shots

An event has one to five notes, each with its own playback phase. C4 is the reference
speed; C5 traverses the same fragment twice as fast and C3 takes twice as long.
A chord therefore creates different loop lengths as well as different pitches.
Octaves line up regularly; other intervals produce shifting relationships between
repetitions. Try C4, E4, and C5 on a short sound inside one long looping event.

Dragging the bottom edge extends the event's playback window. A looping voice gets
more repetitions at its existing speed; the sample is not time-stretched. Each
one-shot voice stops after one traversal or at the event's bottom, whichever comes
first. Making a one-shot event longer does not retrigger it. The waveform repeats
visually at the C4 reference speed, while the chord voices follow their own rates.

### Selecting, moving, and copying

| Action | Control |
| --- | --- |
| Audition selected instance, otherwise selected source / stop preview | A |
| Open a source in the main canvas editor | Double-left-click source |
| Select every placed instance of a source | Right-click source |
| Fit selection / restore previous view | Z |
| Select all / select every instance of the current source | Ctrl+A / Shift+A |
| Nudge selection by 0.1 s / 1 s | Up/Down / Shift+Up/Down |
| Nudge selection horizontally by 1 / 10 units | Left/Right / Shift+Left/Right |
| Align starts / ends to primary | Alt+Up / Alt+Down (at least two cards) |
| Align every start / end to playhead | Alt+Left / Alt+Right |
| Add/remove a card in the selection | Shift-click |
| Cycle through overlapping cards | Alt-click |
| Enable or disable horizontal collision spacing | AUTO-SPACE; enabling requires confirmation |
| Tidy selected cards horizontally once | T |
| Scatter cards or copies with a preview | Ctrl+R |
| Select multiple sources | Shift-click; drag any selected source to add the row, or Ctrl+R for Scatter |
| Select an event | Click its body; the first selected card is primary (red by default) |
| Select a group | Shift-click cards or Shift+left-drag a box on empty canvas |
| Move the selection | Drag any selected event body |
| Copy an event or selected group | Hold Shift when starting a drag on a tile |
| Extend duration / change visual width | Drag the top or bottom / right edge |
| Scale selected durations without grabbing an edge | S; T top (default), B bottom, C center; click/Enter confirms, Escape/right-click cancels |
| Align starts, ends, or midpoints | Hold Alt during a move or duration resize |
| Mute / solo the selection | M / Alt+S |
| Add a timeline marker at the playhead | Alt+M |
| Jump to a marker / capture an empty numbered slot | Click bottom number / Shift-click an empty number |
| Select time between markers | Click the first marker, then Shift-click the second |
| Move / name / delete a marker | Drag ruler flag / right-click flag or number |
| Copy / paste the primary event at the playhead | Ctrl+C / Ctrl+V |
| Delete the selection | Delete |
| Undo / redo arrangement changes | Ctrl+Z / Ctrl+Y or Ctrl+Shift+Z |
| Cancel a move or copy drag | Escape |
| Play / pause with effect tails | Space or PLAY/PAUSE |
| Stop Mosaic at the current position | STOP |
| Stop and return to the start | Double-click STOP |
| DSP panic and reset Mosaic | Shift+Backspace outside text and modal editors |
| Seek / return to the beginning | Middle-click canvas or click time ruler / Home |
| Scroll time / scroll sideways / zoom | Wheel / Shift+wheel / Ctrl+wheel |
| Keep playhead visible / fit arrangement | F or FOLLOW / Shift+Z or FIT ALL |
| Repeat the time range, or whole arrangement if none | L or REPEAT |
| Select / resize a time range | Shift-drag ruler / drag either range handle |
| Set time range from selected cards | Shift+L |
| Exact start/end times / clear range | Double-click ruler / right-click highlighted ruler range |

**Z** fits the selected cards and returns to the previous view. **H** centers the
playhead in the view without seeking; **Page Up/Down** move by about one screen.
FIT ALL frames the occupied card bounds, excluding empty horizontal space before
the arrangement. Dragging selected cards at the left/right canvas edge scrolls
with the group, including Shift-drag copies; release stops and Escape cancels the
single undoable move. Ctrl+S and header SAVE keep Mosaic open behind the save dialog
and retain its zoom, scroll and selection after saving or cancelling.
Sixteen numbered transport markers sit above the bottom mix controls. They save with
the project, preserve the current playing/paused state when recalled, and support
Undo/Redo. The five saved canvas views remain under **VIEWS**. **LOOP** repeats
from the triggered cue to the next cue in time (the last cue uses the arrangement
end). Switching it off continues from the current position without restarting.
**Ctrl+Shift+M** opens MIDI Learn: click a number or LOOP, then press a MIDI note
or CC button. Mappings persist in config and work from other workspaces.
Middle-drag pans freely; a middle-click still seeks on release. Fit, page navigation,
panning, and recalling a view turn FOLLOW off; press **F** to resume it.

To loop a passage, Shift-drag the vertical ruler, then press **L** and **Space**.
**Shift+L** instead uses the selected cards' earliest start and latest end. The time
selection leaves card selection intact. Drag the handles to adjust; start, end and
duration appear in the status line. Double-click the ruler for exact seconds:
Tab switches fields, Ctrl+A clears a field, Enter applies, Escape cancels.

**REPEAT** and **L** share one toggle. Turning it off retains the range; right-clicking
the highlighted ruler range clears it and restores whole-arrangement repeating.
Range edits save with the project and support Undo/Redo. Escape or lost window focus
cancels an unfinished range drag. Crossing cards resume at their correct source
position, with short smoothing at wraps. The volume envelope still spans the whole
arrangement. A range can include silence after the last card; STOP rewinds to zero,
and the next Play with Repeat enabled starts inside the range.

Five numbered buttons beneath Sources save positions and zoom levels with the
project. Click an empty button to save; click a stored button to recall; Shift-click
to replace; middle-click to clear. Recalling a view leaves playback and selection
intact. View captures are independent of arrangement undo/redo.

The first selected card stays **primary**, with the normal selection color; other
selected cards have a lighter border. Shift-click adds/removes members. Removing
the primary promotes the earliest remaining selection. Dragging another selected
member, adding a selection box, or copying the group preserves the primary role.

**Left/Right** moves the selection horizontally by 1 unit; Shift uses 10.
**Alt+Up/Down** aligns starts/ends to the primary, preserving durations. With only
one selected card, a dialog says **SELECT MORE THAN ONE CARD** and nothing changes.
**Alt+Left/Right** aligns starts/ends to the playhead and works for a single card.
Alignments that would put any start before zero or beyond 24 hours leave all cards
unchanged. These operations support Undo/Redo.

Shift-click multiple **Sources**, then drag any selected source into the canvas.
They arrive as a row at the drop position, with aligned tops and ordered left to
right by selection. The first source becomes primary, and the whole row is selected
for alignment, parameter changes or Ctrl+R Scatter. One Undo removes the whole drop.
AUTO-SPACE may shift the row horizontally while preserving its order and timing.
If there is insufficient capacity, no cards are added. Ctrl-click source selection
also remains available. Time-range and Scatter input fields have a blinking cursor.

**Ctrl+R Scatter** can also assign notes while moving or copying cards. Keep Notes
preserves current notes; Chord per Card assigns a full chord (up to five notes);
Spread Chord and Spread Scale assign one note per card. Choose root, chord/scale,
low/high octave and Random, Shuffled, Ascending or Descending distribution. Shuffled
uses every available pitch before repeating. Ordered distribution follows selection
or copy order, independently of the generated start times. Primary Chord reuses the
primary card's voicing; source scattering uses the first selected source.

**Roll Notes** and **Roll Positions** are independent. Enable **Keep Positions** in
Edit Selection to change only notes. The preview shows initial notes/chord and total
assigned notes. Click/wheel pitch options; Shift-click steps backward. Apply is one
undo step, Cancel leaves cards untouched, and notes save with the project. Correct
source tuning is needed to match the chosen key; full chords require more playback
voices. See [Scatter pitch](MOSAIC.md#scatter-pitch) for ranges and examples.


Group moves and copies keep relative timing and spacing. AUTO-SPACE is off for new
arrangements. When enabled, collision handling shifts the group horizontally while
keeping start times fixed. Enabling it requires confirmation and can be undone. A Shift-click without a
drag creates no copies; one Undo removes a copied group. Ctrl+C/Ctrl+V handles the
primary event, so use Shift-drag for a whole group.
Rapid Shift-clicks and repeated Shift-drags keep selecting/copying; an unmodified
double-click opens the editor. Copies stay selected for another drag. A group copy
must fit within the 1,024-card arrangement limit; otherwise nothing changes and the
status line shows how many free slots are needed and how many remain.

Muted events and events excluded by solo become dim. Multiple events can be soloed;
mute takes precedence. These switches fade briefly while the voice clocks continue,
so unmuting resumes at the current phases. Clicking an unselected tile returns to
a single selection. FOLLOW suspends scrolling during a drag.

### Live mix, fades, and global speed

Use the two small handles near each card's right edge for visual fades: drag the
top **IN** handle down or the bottom **OUT** handle up. A diagonal line and darkened
wedge show the linear attenuation as you drag. The status bar shows seconds, and
the handles stop when the fades meet. Each gesture changes only that card and is
one undo step. Right-click or double-click a handle resets that fade; Escape cancels
the drag. Zoom in if a card is too small to show handles. Footer edits also update
the shading; the original sample remains unchanged.

Select an event or group and adjust the footer's **LEVEL**, **PAN**, **IN** and **OUT**.
For direct card panning, drag the diamond on the colored pan line left/right.
The dotted line marks true center; the status bar reports CENTER or L/R percentage.
Right-click or double-click the diamond centers it. Escape cancels the drag and
Undo/Redo restores it. Only the grabbed card changes; footer PAN still edits groups.
The waveform below the diamond remains a card-move target. Zoom in for small cards.
Level spans silence to +6 dB with 0 dB at center. Pan balances the original channels,
with both preserved at center. IN/OUT are linear fades in arrangement seconds.
Overlapping fades scale proportionally to fit the event. These controls do not change
the source recording; voice phases keep running while you adjust them.

The **SPEED** slider above the canvas spans **0.5× to 2×**. Its center is **1×**, the
normal C4 reference. The endpoints are an octave down and up. Pitch, event timing,
fades and playhead speed change together; note intervals stay intact. Movement is
smoothed for performance, and the shared effects retain their own time settings.

Drag or wheel over a control. **Shift+wheel** gives fine adjustment. **Right-click or
double-click** resets to 0 dB, center pan, zero fade or 1× speed. **Escape during a drag**
restores the starting value. Undo/Redo and project saving include these settings;
older projects load at 1× with neutral pan and fades.

When any card is soloed, the footer shows **CLEAR SOLO**, even when that card is
outside the view. Excluded cards say **SOLO OUT**. Clear Solo restores those events
without changing deliberate mute switches.

### Editing a Mosaic event

Double-click an event to use the familiar main waveform editor. Click the onscreen
keys to add or remove persistent chord notes, up to five; at least one remains.
**EVENT LOOP / EVENT ONCE** changes this event's playback behavior. Existing loop
handles set the source region, direction, and crossfade. Without a defined loop,
the selection or complete source provides the region.

Opening a card or returning to Mosaic preserves already-playing QWERTY/MIDI
notes, HOLD chords, and launched layers, even when the card uses another tile.
Those voices retain their original sound while you edit; their normal release
and stop controls still work.

Loop/one-shot and chord changes apply to this event immediately. Copies retain their
own settings. Sample audio is shared until you make an actual audio edit. Draw,
Warp, Smear, CREATE, and CDP changes accumulate in this event's working editor;
Mosaic continues playing its published sources while you can audition the edits.
The original Sample bank and sibling events keep their audio.

When you return to Mosaic after changing the audio, one destination question appears:

| Choice | Result |
| --- | --- |
| **CREATE TILE** — Enter or N | Keep the original; add a new card and a regular Sample-bank source |
| **UPDATE INSTANCE** — U | Replace this card; add a new source, leaving siblings and the original source alone |
| **UPDATE ALL** — A | Replace all cards sharing the sound and update matching Sample-bank source tiles |
| **CANCEL EDIT** — C | Discard the pending audio result and return to Mosaic without publishing it |
| **KEEP EDITING** — Escape | Keep the working edits open without publishing them |

![Choosing the scope of an audio edit](images/mosaic-edit-choice.png)

The question appears on leaving the editor, not after every processing operation.
Leaving an unchanged event, or undoing all audio changes, needs no question. Saving,
opening another project, or closing the main window also resolves pending edits first.
Cancel Edit keeps the card's published audio and creates no card or bank tile.
Immediate per-event changes already applied, such as chord notes, remain in place.

A CDP render remembers the event that requested it even after you select another
event or window. Results cannot overwrite the event that merely happens to be open.
If its source has changed or its owner has disappeared, the result remains available
for review instead of replacing unrelated audio. The [Mosaic guide](MOSAIC.md#cdp-ownership)
describes the full background-render behavior.

### Mosaic workspace navigation

| Where you are | Key | Destination |
| --- | --- | --- |
| Main canvas | grave or Ctrl+M | Mosaic; press again to return |
| FM Logic | grave | Mosaic; press grave again for the main canvas |
| Mosaic | Shift+grave | FM Logic; press Shift+grave again for the main canvas |
| Main, FM, Mosaic, or event editor | Tab | Visit Sister and return without changing the edited event |
| Sister Machine | grave / Shift+grave | Bring Mosaic / FM forward, even if already open behind Sister |
| Sister Machine | Escape | Close its active subpanel first, otherwise restore the main application window |
| Event editor | Escape or MOSAIC | Return to Mosaic, resolving changed audio if needed |
| Main, FM, Mosaic, or Sister | Ctrl+Shift+P | Reach the CDP Portal |

Opening Mosaic or parking FM with the workspace shortcuts preserves playing
keyboard notes, FM latches, and tile launches. Mosaic Play adds the arrangement to
those sources. Space pauses the arrangement while effect tails continue. STOP
stops Mosaic at the playhead. TrackSister and other sources keep playing. Physical key releases still
reach notes started in the previous view. Opening or closing an event's sample
editor can still stop its audition when the underlying sample document is replaced.

Active dialogs retain focus until resolved. Portal uses Tab for source/result A-B
audition. Workspace navigation leaves the arrangement playing; the MOSAIC toolbar
button stays highlighted during background playback. Stopping an editor audition
can report **AUDITION STOPPED - MOSAIC CONTINUES**. Double-click STOP returns
the Mosaic playhead to the start without suspending shared DSP. Shift+Backspace
suspends the whole audio engine and returns the Mosaic playhead to the start in
Mosaic, FX Canvas and the routing matrix, except during text or modal editing.
The engine ramps the output down over 5 ms and waits for Mosaic Play or Control Center Play. The device remains open, and running output
recorders receive silence. Effect histories remain in memory for resumption.

### Shared effects, recording, and saving

Live effects are global. Mosaic supplies the **TILES** source to Sister when Sister
is powered; enable that source to hear the arrangement through its rolling tape.
With Sister off, Mosaic feeds the ordinary Fallout and POST pedalboard path.
PRE and head placements require Sister. Sister power changes preserve the shared
effect settings and transitions.

**MASTER FX** bypasses the pedalboard and Fallout together, including Fallout's
feedback return, over the configured Master transition. It leaves the dry source
audible and preserves individual settings and modulation clocks. Material already
recorded into Sister's buffer retains its printed sound. See
[FX transitions](#effect-and-master-transitions) and [Fallout](#fallout).

Mosaic's header and footer **REC FILE** buttons, and `Ctrl+Shift+F`, operate the
shared final stereo output recorder. It includes the live processing, Master EQ, limiter, and
OUT fader, continues across windows, and saves completed takes in `Captures/`.
Stopping the file does not stop the arrangement. See [Direct output recording](#direct-output-recording).

Mosaic's recording button beside REPEAT defaults to **REC DRY**, capturing the
live QWERTY/MIDI instrument before Prism and effects, including both sample voices
and FM. Right-click while idle to choose **REC OUT** (the same final stereo signal
as REC FILE) or **REC EXT** (configured external input). All three start immediately
and keep silence between notes; click the flashing **STOP TILE** to keep the take.
A temporary card grows with a live waveform and elapsed time while recording.
FOLLOW tracks its growing edge even with playback stopped. Canceling removes the
preview; it contributes no audio to its own take. **LENGTH** selects 10 seconds
to 60 minutes, or **INF** (default). Wheel adjusts ten seconds, Shift-wheel one
second; right-click restores INF. Finite takes stop at the exact length. Unlimited
takes stop after two continuous minutes below −60 dBFS; adjust the threshold or
timeout under `[Mosaic Recording]` in the INI. Ordinary tile defaults stay at
20 seconds. Recording streams to disk with a bounded queue; finished editable
copies still require memory. Each completed take
becomes a one-shot card at the starting playhead position, with an archived WAV in
`Captures/`. Choose REC OUT to print Prism or bounce Mosaic's own playback into a
new card; the destination card is added only after recording ends. Existing cards
remain intact. Each finished take also appears on a normal Sample page for
waveform editing and WAV export; the status gives its page/tile number and a new
page is added when existing pages are full. See [Mosaic recording](MOSAIC.md#recording-and-projects).

SAVE preserves the events, notes, source regions, loop modes, positions, durations,
mute/solo states, level/pan/fades, global speed, repeat setting, and shared source versions in the project folder.
Transport position and arrangement/editor undo history are session state. Older
projects without Mosaic open with an empty arrangement. Capacity is 1,024 events,
with up to five voices each; practical processing capacity depends on the computer.

The waveform display uses smooth edges and detailed peak/energy previews at the
window's actual resolution. Scrolling moves the waveform, labels and borders
together in single physical-pixel steps, preserving the tile's height and waveform
shape as the view moves. The five source colors and separate selection highlight
are editable in [CFG → PALETTE](#palette-and-mosaic-colors).
See the [dedicated Mosaic guide](MOSAIC.md) for additional details and listening checks.

### Mosaic volume envelope

The narrow lane at the right of Mosaic controls the arrangement's volume.
**Shift+V** or its far-right **− / +** box hides/shows the editor and expands the
canvas; the envelope stays active. **SAVE CONFIG** remembers visibility.
**LOOPS > ADVANCED > MOSAIC ENVELOPE** sets all loop players to **BYPASS**
(default) or **FOLLOW**, saved per project. Follow tracks the main playhead,
holds its envelope level when paused, and smooths switches, seeks and edits. Left-drag
to draw: left is silence, right is full level. Its shape stretches with the total
arrangement length and follows scrolling/zooming. REPEAT links its endpoint levels.
**R** resets, **S** smooths, the top arrow makes the start match the end, **V** makes
the end match the start, and **/** draws a straight ramp between them. A stroke is
one undo step; Escape cancels the current stroke. The envelope is saved with the
project and heard through the normal Mosaic effects/recording route. See
[Mosaic](MOSAIC.md#arrangement-volume-envelope) for the full behavior.

## Recording and capture

TapeSister has several related recording paths. They share audio foundations but serve
different purposes.

| Path | Records | Destination | Archive prefix |
| --- | --- | --- | --- |
| Main **CAP OUT** | final audible mix; DRY, EXT and FM also available | automatically reserved new Sample tile | `OUTPUT_` / `CAPTURE_` / `INPUT_` |
| Main **OVERDUB** | final performance layered onto a tile | existing tile | `CAPTURE_` |
| REC BANK **SRC EXT** | configured physical input | REC tile | `INPUT_` |
| REC BANK **SRC FM** | internal live FM voices only | REC tile | `SYNTH_` |
| REC BANK **SRC OUT/DRY** | final output / live keyboard before shared effects | REC tile | `OUTPUT_` / `CAPTURE_` |
| Mosaic **REC DRY** | live keyboard instrument before Prism/FX | Mosaic card + Sample tile | `CAPTURE_` |
| Mosaic **REC OUT** | final audible stereo output, including Mosaic/Prism/FX | Mosaic card + Sample tile | `OUTPUT_` |
| Mosaic **REC EXT** | configured external recording input | Mosaic card + Sample tile | `INPUT_` |
| Sister **CAPTURE/OVERDUB** | selected H1/H2/H3/MIX tap | current or next tile | `CAPTURE_` |
| Sister destination **FILE** | selected tap or final OUT | long WAV/RF64 file | `SISTER-` |

Completed real-time takes are archived as 32-bit float WAV files in `Captures/` before
the editable copy is installed. Ordinary edits and generated sounds are not archived.

### Capture a performance to a tile

![Quick Capture recording a playing group into a new tile](images/quick-capture.png)

1. Start playing: use ARP, QWERTY, MIDI, tiles or an arrangement.
2. Click **CAP OUT** beside the Sample tiles, in the note keyboard, or in the FM footer.
3. Recording begins immediately into a new tile. The pink border flashes and the
   footer shows the destination and elapsed time. Your performance keeps running.
4. Click **STOP TILE** to keep the take, or press Escape to discard it.

No blank tile is needed. Capture finds a free, unprotected tile and adds a page if
necessary. The finished tile is highlighted without changing the selected instrument,
playing group or ARP source, and without automatically playing the recording.
Leading silence and pauses are retained. Space remains a global playback stop;
use **STOP TILE** to finish recording while leaving the performance running.

Right-click Capture to cycle **OUT → DRY → EXT → FM**. OUT records the final audible
mix including effects and backing arrangements. DRY records the live keyboard,
playing group and ARP before shared effects, without backing arrangements or external
monitoring. EXT records the configured physical input; FM records the internal FM bus.
Shift-right-click cycles **until stopped → 10s → 30s → 60s → 5min**. Settings persist
in the configuration. See [Capture workflow](CAPTURE_WORKFLOW.md) for limits and routing.

Use **OVERDUB** when you explicitly want to add audio to an existing tile instead.

### Mono and stereo capture

The main **M/S** button sets the format of internal Quick Capture. Stereo is the default;
Sister Machine's head-capture format is independent. EXT follows the configured input
channel mode.

- **M** stores `0.5 × (L + R)`.
- **S** stores independent left and right channels.

Overdub follows the target tile: mono is duplicated into a stereo target, while stereo
is folded into a mono target using the displayed mono sum.

### Keyboard Sustain

`Shift+S` toggles **SUSTAIN** across the canvas, FM, CDP Portal, import preview,
and Sister Machine. The main keyboard panel has a button; Portal uses the compact
**SUS** label. Active coloring shows when it is on. Typing in text fields does not
toggle it. The setting starts off each session and applies to QWERTY and MIDI.

| Sustain | Tile / preview Loop | After key release |
|---|---|---|
| Off | Off or On | Note stops |
| On | Off | One-shot finishes |
| On | On | Loop continues |

Turning Sustain off releases only notes whose keys have been released. Keys still
held keep playing. FM's looping preview follows the same rule. Existing explicit
Shift-click latches, staged capture chords, and mouse-launched tile layers keep
their own launch/stop behavior; Sustain does not change the tile's loop setting.

[Detailed behavior and checks](KEYBOARD_SUSTAIN.md).

### Keyboard arpeggio and sequencing

Hover an ARP control for a brief explanation in the bottom status line. Help
appears after 600 ms, and fresh operation messages take priority.

Click **ARP** above the main or FM keyboard. With **EDIT ON**, click keys or press
the QWERTY note keys to select up to 24 pitches, then click **PLAY**. Ctrl-click
also edits the selection when the panel is closed or EDIT is off. Selected keys
are teal, the sounding step is gold, and numbers show selection order. Changing
octave preserves the selected pitches.

The numbered **01–16** row selects independent ARP patterns. Each remembers notes,
mode, timing, volume and LFO. While playing, selecting an empty slot copies the
current pattern **without retriggering** and opens EDIT, so you can build a new
variation. Existing populated slots recall their own patterns. While stopped,
empty slots start silent with default settings. CLEAR affects this slot only.

The new top **SLOT SEQ** row sequences those patterns: UP, DOWN, UP/DOWN, ORDER
(first-populated order), or RANDOM (shuffle each pass). **SLOT TIME** sets how long
each slot holds; empty slots are skipped. **LOOP ON** repeats; OFF stops after one
pass. Note LOOP/ONCE remains independent. Turning SLOT SEQ off leaves the current
pattern playing; STOP stops both clocks. Manual slot selection starts a fresh
outer hold from that slot. Clocks continue with the panel hidden, and the active
slot/countdown update when reopened.

Slot Time ranges from 50 ms to 4 minutes by default. In `tapesister.ini`, set
`arp_slot_max_seconds=1200` for a 20-minute ceiling (maximum 14400). Fast outer
steps may intentionally truncate inner patterns. Set `arp_slot_min_full_pattern=1`
to hold each slot for at least one complete inner cycle; default 0 permits
truncation. Main SAVE retains patterns and static outer sequencing settings;
SAVE CONFIG retains these timing preferences. Projects always reload stopped.
See [Keyboard sequencing](KEYBOARD_SEQUENCE.md) for timing/edit semantics and a
live variation example.

Choose **UP**, **DOWN**, **UP/DOWN**, **ORDER**, or **RANDOM**. ORDER follows your
key selections like Prism's lens sequence; remove and re-add a note to put it
last. **LOOP/ONCE** controls repetition. **FROM HELD** copies the current QWERTY
chord without releasing it. This is a sequence of unique selected pitches;
repeated-note cells and rests are not part of this control.

**STEP** sets the interval between note starts, from 30 milliseconds to one hour
(initially 250 ms). **GATE** sets its sounding portion, from 5–100% (initially
80%). Both update live. This keyboard Step interval is independent of Prism
Matrix's separate Morph travel and Step hold. Use the wheel, Shift-wheel for
fine adjustments, or right-click to restore a control's default.

**ARP VOL** sets the pattern's own volume from 0–200% (default 100%), so a held
drone keeps its level while you adjust the ARP. Zero mutes ARP without stopping
its clock. **LFO ON** adds sine volume modulation: **CYCLE** sets one full cycle
(50 ms to one hour, default 4 seconds), and **DEPTH** sets the reduction below
the fader's level (default 50%; 100% reaches silence). PLAY/RESET starts the LFO
at its peak; it continues across notes and with the panel closed. The gold marker
under ARP VOL shows the modulated level. Live changes are briefly smoothed.
These controls affect ARP before it joins the other sources and shared effects.
Use drag/wheel, Shift-wheel for fine control, or right-click for defaults.

With **EDIT OFF**, play manual HOLD chords and MIDI alongside the sequence.
### ARP bank editing

The ARP panel’s **COPY / PASTE** buttons transfer a highlighted slot’s notes and
all pattern settings. PASTE replaces the destination and enables EDIT; live
playback restarts that pattern and its outer hold, while stopped playback stays
stopped. **CLEAR ALL** requires a second click within three seconds, resets all
16 slots and stops ARP. Held notes and Sister memory remain intact. The clipboard
survives clearing; outer mode, time and Loop remain configured. The lower CLEAR
button still clears only one slot. See [ARP controls](KEYBOARD_SEQUENCE.md).

**Shift+Space** controls the saved Performance Transport group, which defaults
to ARP only. ARP STOP, CLEAR and ONCE completion release only sequencer voices.
Space retains the active workspace behavior; in the canvas EQ editor it auditions EQ. The sequence follows the current tile,
FM preview, or selected ensemble through the existing effects and recording
paths. Selecting another tile keeps the notes, order, and timing running with
the new sound; it does not start a separate tile layer while ARP is active.
Closing the ARP panel keeps playback running. Main **SAVE** stores all 16 ARP
slots, their creation order, the last manually selected slot and static outer
sequence settings in the `.tsr` project. Reload restores the bank stopped, with
no old countdown, LFO phase or sounding notes. Older ARP banks remain intact with
the outer sequencer off; projects without ARP data get an empty/default bank. ARP edits trigger the unsaved-changes warning; the bank
is separate from Prism presets and global SAVE CONFIG preferences.

[Full controls, routing, and examples](KEYBOARD_SEQUENCE.md).

### Multi-tile performance sources

Shift-click occupied tiles to add or remove members of a playing group. QWERTY, MIDI
and ARP play the complete group with Sister Machine on or off. Group membership is
independent of Quick Capture and ordinary tile selection, and is saved per Sample page
with the project. Shift-clicking an empty tile still copies Current without adding the
copy to the group.

With **PLAY ON SEL** on, plain-clicked tiles form a separate performance layer: one-shots overlap and end
naturally; loops fade in and fade out when clicked again. **FADE ALL** releases those
mouse-launched layers. Space remains the immediate panic stop.

Up to five onscreen keys can be Shift-clicked into a staged chord. Clicking one staged
key launches the entire chord sample-synchronously.

### Overdub

Overdub records the live mix onto an existing destination. Use it when the target audio
should remain as a base layer. Confirm the destination carefully; the complete overdub
is one Undoable action.

### External REC BANK

Press `Shift+1`, choose an empty REC tile, and cycle **SRC EXT/FM/OUT/DRY**.
REC BANK collects separate takes with threshold, pre-roll, tail, Chain and KEEP.
Opening it stops the live Sample performance; use main **CAP OUT** for uninterrupted
performance capture.

**SRC EXT** waits for the configured threshold. It includes pre-roll, stops after the
configured silence and tail, and can optionally monitor dry input. Monitoring does not
control EXT recording. Any audible monitored input is included in OUT recordings.
Use headphones when monitoring microphones.

**SRC FM** records only internal FM performance and uses threshold triggering.
**SRC OUT/DRY** start immediately. These internal sources need no audio input device.

When **CHAIN** is on, a finished REC take advances to the next empty REC tile and rearms.
**KEEP** copies every occupied REC tile into the first empty Sample slots, creates
another page if required, and clears the REC BANK only after every copy succeeds.

### Direct output recording

**REC FILE** immediately records the final stereo output into a WAV without choosing
a destination tile. Use the button in the bottom-right footer (including CDP Portal),
keyboard, Mosaic header, or Sister's FX page. The main Sample bank uses the footer
button. Portal's top CDP button stays CDP, so clicking again cannot start recording.
`Ctrl+Shift+F` is the main-window shortcut,
including while Mosaic or FM is open. These controls operate the same recorder.

The file records OUT 1/2 after its routed processing and the final OUT fader,
before the hardware guard. Default routing includes EQ/limiter; custom matrix
patches can bypass those nodes. Other physical outputs are not summed into it.
Sister may be powered off. Recording continues while you switch workspaces, edit an event, or
stop an audition. Click the active recording button again to finish the file; it
does not stop Mosaic playback. To capture the arrangement's effects tails, stop the
arrangement first, let the tails finish, and then stop the file.

Completed takes are timestamped 32-bit float WAVs in `Captures/`. Long recordings
automatically upgrade to RF64 if needed. This is separate from recording into an
editable tile with CAPTURE or using the external REC BANK.

### Sister capture and long-form file recording

In Sister Machine, choose the tap, channel format, and destination before recording:

- Tap: H1, H2, H3, MIX, or raw TAPEHEAD. In FILE mode, final MIX is labeled **OUT**.
- Format: M or S.
- Destination: CURRENT, NEXT EMPTY, or FILE.

CURRENT and NEXT EMPTY use tile Capture/Overdub. The TAPEHEAD tap records the raw linked
stereo stream before TapeSister trim or processing. FILE starts immediately, allocates no
tile, and continues until **STOP** is pressed. Long recordings begin as ordinary WAV
and automatically become RF64 in the same file when necessary. A dedicated
`REC hh:mm:ss` readout above CAPTURE shows the duration accepted into the file.

H1/H2/H3 file taps require Sister to be powered. OUT and raw TAPEHEAD remain available
with Sister off. OUT records the final sound reaching the output path, including
ordinary post effects, the global limiter, and the final OUT fader.

## Prism live refraction

Open Sister Machine with **Tab**, then cycle its page button through FX and Fallout
to **PRISM**. In F9, patch the desired source into Prism and its output onward.
The matrix row carries the wet contribution; Dry Level does not add a separate
dry matrix route. New configurations do not send sources into Prism automatically.
Prism splits incoming audio into 2–24 related lenses and recombines
it. The default stays at twelve; at 24 there are 23 shifted lenses plus the clean
body anchor. Existing patch counts and FM's twelve-voice Unison are preserved.
Choose **SUPERSAW** for detuned layers plus up to five octave-body voices,
or **ENSEMBLE** for closer pitches and more time displacement. The rays follow
smoothed pitch, pan, level and Wet; Focus draws fine pitch/time differences
back together. The **01–24 strip** selects lenses when their points overlap;
its numbers also accept mute/solo, wheel trim and right-click reset. Numbers above
the active count are dim and inactive. Drag hollow middle points up/down for individual pitch and
left/right for pan. Wheel over any lens for −24 to +12 dB trim (Shift-wheel for
fine steps); brightness follows its level. Shift-click mutes and Ctrl-click solos;
muted handles remain clickable. Right-click resets one lens; right-click the mode
button or preset name resets all lens edits, trims, mutes and solos. Escape undoes
an active drag. Lens 01 remains the direct body anchor, with trim/mute/solo available. Focus gathers hand edits too; lower it
from 100 to spread pitches again. Edits survive lens-count changes and save/recall.
Spread and Drift extend to 200%, Body to 300%. Dry Level trims the original
branch from 0–200% before the Wet crossfade. Energy compensation preserves level
as lenses are added; manual trims remain effective even in solo. Output provides
−12 to +12 dB. Default routing sends the result through the limiter; custom
matrix connections can bypass it.
**REC FILE** records the final processed stereo output.

The **01 BODY** label identifies the unshifted voice inside the wet sum. Its
wheel trim and Body affect its gain; **Dry Level** instead controls the separately
labeled original lane. Neither path receives glass coloration. Click either large
lens or its name to cycle six shapes; right-click cycles backward. Convex glass
preserves or narrows intervals, concave glass inverts them, and meniscus glass
weights upper/lower intervals differently. The output shape also maps stereo pan.
The **Color** slider blends per-voice warmth, phase coloration, saturation or
high-pass filtering according to the two selected shapes. Color zero leaves just
the pitch/pan mappings. Both BI-CONVEX shapes preserve the previous clear sound.
The crisp curves display intermediate and final pitches as rays pass through
the output glass. Solid strokes and nearest-neighbor enlargement retain the
native pixel style. Drift movement follows the DSP even during silence; Drift
zero and full Focus settle the movement.

With Sister POWER off, Prism processes ordinary program audio and enabled external
monitoring before the shared FX. With POWER on, select Sister sources and enable
Monitor; Prism precedes the tape input and PRE slots. Sister DRY 100 / WET 0 gives
a direct Prism performance without delayed heads. Prism WET controls the lens blend.

Sliders, On/Off and Mode participate in the existing MIDI learn; shape selectors
use the mouse. All settings persist in Sister projects/presets. Old projects start with Prism off. See [Prism](PRISM.md) for the signal path,
optical meanings, gain and latency behavior, measured CPU costs and test results.

### Prism performance controls

The **MATRIX >** button opens the [64-step Morph Matrix](PRISM_MORPH_MATRIX.md):
sequence A–Z destinations, adjust STEP and Morph Time (four-minute defaults,
Morph 0.05 seconds–60 minutes, Step 0–60 minutes; startup INI keys `prism_step_seconds` and
`prism_morph_seconds`), and use Play, Stop/Reset
and Loop. Bank-letter drafts can be edited while it plays and saved for their
next visit. MORPH is the full A-to-B travel time, then STEP is how long to stay
at B before travelling to the next state. Morph 1 minute / Step 10 seconds gives
a one-minute transition followed by a ten-second hold. Neither caps the other.
Each timer updates its active phase immediately, without Reset. Step zero
(right-click) gives continuous transitions. Older saves keep their numeric time
settings, with STEP now interpreted as this separate hold. Matrix patterns save
with presets/projects and reload stopped.

Prism has **SOUND**, **PERFORM**, and **PRESETS** control pages below its live
lens diagram. The Prism-only bank saves refraction settings independently of the
bottom-row full Sister presets. **NEW** rolls a fresh setup, **VARY** develops it,
and six lock groups protect chosen settings. Capture **A/B** to start, then use
**26 saved states A–Z**: hover either CAP or TO button and wheel through the
letters silently. Click an empty CAP to save the live sound. Browse a saved letter
on the silent end and click to confirm and morph over TIME. The manual/MIDI fader
and TO buttons follow the selected pair; moving the fader takes over a timed move.

Right-click CAP to recall its displayed letter for editing, then left-click it to
save changes. New/Vary and ordinary user-preset browsing preserve all 26
memories. Middle-click CAP clears only that letter and unlocks editing, including
when it was a pending wheel choice. Right-clicking an empty CAP also unlocks it
for editing; no preset recall is needed. Shift-click a user-preset arrow/name restores the full saved bank
and selected pair. Projects and full Sister presets also retain the bank; old
A/B files remain loadable. See [Prism performance](PRISM.md#presets-and-performance).

On PERFORM, enable sequence **EDIT** and Ctrl-click the numbered strip in order.
Only those lenses sequence; the others sustain. Count changes retain hidden
sequence members. Selected lenses use Up/Down for one cent, Shift-Up/Down for one
semitone, and Ctrl+Shift-Up/Down for an octave. Left/Right moves audible pan by
0.01, Shift-Left/Right by 0.10, and Ctrl+Shift-Left/Right goes hard left/right,
including through narrowing/inverting glass. Drift has a Rate control, and Group Oct transposes
the whole wet group. Mouse dragging optionally snaps to musical intervals.

CAP shows gray **EMPTY**, green **READY**, blue **EDIT**, or amber **CHANGED**
for changes not yet captured. Amber **CHOOSE** marks a pending wheel choice. The purple **C/L MORPH - SOUND LOCKED** status (using the selected letters) makes
the active morph lock explicit; right-click CAP recalls an endpoint for editing.
Hover controls for blue, two-line help above the bottom row. Compact **SUSTAIN**
and **REC FILE** buttons sit together beside the gain-reduction readout. Sequencer
RESET/CLEAR preserve A–Z; bottom-row CAPTURE records audio from a Sister tap.

Prism displays a coherent amber/gold nebula near SOURCE and a transformed
blue/cyan/violet/magenta cloud near OUT. **PRISM ON** plays a brief
cohere/cast/refract/recombine introduction, followed by gentle ambient motion.
Spread, Drift, Focus, Body, Color and Wet/Dry shape the field, including during
A–Z and Matrix transitions. The particles remain behind the existing optics,
editing handles, labels and controls. Returning from a hidden page/window does
not replay the introduction.

In `tapesister.ini`, `[Prism]` → `prism_zoya_pose=nebula` is the default.
Use `off` to hide all particles and their animation while retaining Prism audio
and optics. Older `meditation` and `standing` values migrate to `nebula`.
Edit while TapeSister is closed, then restart. INI saves retain the preference;
projects, sound presets and A–Z do not change it. See [Prism nebula fields](PRISM_ZOYA.md).

## Sister Machine

![Sister Machine recording a routed performance](images/manual/sister-machine.png)

Sister Machine is a moving-memory instrument inspired by physical tape behavior. A
write head continuously places selected sources into a rolling 5–60 second stereo
buffer. Three playback heads read different ages and directions from that memory.

### Open, close, and power

Click the TapeSister/Sister Machine emblem or press `Tab` to open the second window.
Closing or hiding the window does not stop its audio. **POWER** is the actual engine
boundary. **ROLL**, **HOLD**, Capture, feedback, and head movement continue while the
window is hidden according to their current state.

Escape closes an active Sister subpanel first; otherwise it brings the main
application window back. It does not minimize the application to the desktop.

You can prepare Sister while **POWER is off**: choose sources, enable Monitor,
set Roll/tape Hold, adjust heads and route effects before switching it on.
These settings remain selected across power cycles. Keyboard HOLD is separate
from tape Hold and is retained by the power controller. Matrix input connections
request capture directly; legacy EXT requests capture on power-on; the other recording/monitoring uses of that device keep
their own ownership. Clearing or recording the tape still requires power.
Held notes keep their playback position across power cycles. Existing sample
notes retain their matrix routes when Sister powers on or off. Connect a dry
path separately if it should stay audible with Sister off. In legacy mode,
existing notes enter TILES/FM on power-on according to the source switches and
return to ordinary output when Sister powers off.
Tape storage is prepared and cleared before taking the audio lock, then
exchanged with a short protected handoff. Old tape storage is freed after
unlocking. The existing output crossfade remains; input-device startup timing
still depends on the audio driver.

### Source routing

With **MATRIX LIVE**, connect tile/track, FM, Live Link or input rows to Sister
in **F9**. Connection levels replace the old source trims; route dry sound
separately. POWER/ROLL/HOLD/INPUT/MONITOR still operate normally.

The following switches and source-selection rules describe **legacy routing**
only. They do not select the input of a matrix node:


- **TILES** — the per-page Shift-click source group;
- **FM** — live FM Logic performance;
- **EXT** — configured external input;
- **AUDITION** — preview/audition audio;
- **TAPEHEAD** — Tapehead's direct stereo Live Link.

To connect it, leave TapeSister on the desired physical output and select
**TapeSister Live Link** in Tapehead's Audio output list. **WAIT** in Sister's source
strip changes to **LINK** when the producer is available. Either program may start
first, and an armed TAPEHEAD source fades back in after a restart. See the
[Live Link guide](LIVE_LINK.md).

**TH SRC** changes only Tapehead's Sister routing. The separate **TH SONG** and
**TH PATT** buttons send Song Play/Stop and Pattern Play/Stop, so source selection can
never accidentally change transport (or vice versa). TH SONG and TH PATT reflect
Tapehead's real playback mode and light only while that mode is actually playing.

`Ctrl+Tab` switches between the two running applications without entering or leaving
this audio route. TapeSister remembers whether the main window or Sister Machine was
active, including an open Fallout or pedalboard view; Tapehead preserves its own open
editor or Config panel. If the companion is not running, the command does nothing and
never launches it.

When a source is routed into Sister it is removed from its ordinary direct speaker path.
It returns through Sister's DRY/WET monitor section, like a real hardware insert. Sources
that are not routed retain ordinary monitoring.

Shift-click an occupied main-page tile to toggle its Sister source membership. The mask
is stored per Sample page. A routed source tile cannot simultaneously be a Sister
Capture destination; capture to another tile and then add that result as a source.

### Transport

- **POWER** allocates or releases the rolling engine and its effect histories.
- **ROLL** moves the write head and accepts new writes.
- **HOLD** prevents writing while playback heads continue moving.
- **CLEAR** safely fades, clears rolling memory, and fades back in.
- **MONITOR** gates Sister's matrix tape/head output (legacy mode: DRY+WET return).
  Turning Monitor off does not stop rolling, feedback, or Capture.
- **BUFFER** changes the live tape duration from 5 to 60 seconds. Existing material is
  retained by age when possible.

### The three heads

**H1** is the anchored delay head. LEVEL sets its audible amount, TIME sets its delay,
and FEED returns its read into the rolling write.

**H2** is a free-moving scrub/rate head. SCRUB changes position, RATE chooses one of the
ordered reverse and forward tape speeds, and FEED returns it to the write.

**H3** is another free-moving head with SPAN and RATE. It has no direct feedback send,
which makes it useful as a more independent layer against the H1/H2 recurrence.

The rate choices for H2 and H3 are `-2, -4/3, -1, -2/3, -1/2, 1/2, 2/3, 1, 4/3, 2`.
Negative values reverse playback.

### Tape character

- **WOW** bends the moving reads.
- **DROP** produces dropouts on H2/H3.
- **DUCK** reduces the head sum in response to newly arriving input.
- **DECOR** adds stereo decorrelation.
- **WIDTH** controls stereo spread.
- **FILTER**, CUTOFF, FILTER Q, and GAIN shape the completed head sum.

### Input, monitoring, erase, and ghosts

In matrix mode, use connection levels to balance incoming sources and Sister's
outgoing tape/head mix. DRY/WET monitor sliders and the source trims below belong
to the legacy monitor path; dry sound is an explicit matrix connection. INPUT,
internal OUT, MONITOR, ERASE and GHOST still affect the tape node.

- **INPUT** is the 0–200% pre-tape level. Use it to control how hard sources strike the
  write path and Duck detector.
- **DRY** is the routed source return after INPUT.
- **WET** is the Sister MIX return.
- Sister's internal **OUT** is a 0–400% wet MIX stage. It affects MIX Capture but not
  the isolated H1/H2/H3 taps.
- **ERASE** controls how much old material the write head removes. At 100%, the current
  cell is fully replaced. At 20%, 80% of the old cell remains on every pass.
- **GHOST** spectrally ages only the retained old material.

The small T/F/E/A/X mixer provides up to 400% trim for Tiles, FM, External, and
Audition, plus up to 200% for the effects-only return. These trims allow sources and
effects to be balanced before they become part of the tape recurrence.

### Soak and Bleed

Soak/Bleed lets the stereo tape strips permeate one another through short, changing
fractional delays.

- **SOAK** sets the transfer depth.
- **BLEED** controls motion from a cycle of about 333 seconds to about 0.333 seconds.
- H1/H2/H3 may be selected together as targets. MIX is exclusive: selecting MIX removes
  the head targets, and selecting a head removes MIX.

This is neither ordinary width nor ping-pong delay. At slow rates it creates gradual
stereo migration and blurred memory; at fast rates it produces a more animated weave.
Targeting a feedback head allows the woven result to become part of later tape passes.

### Getting the most from Sister Machine

Sister becomes most expressive when its controls are treated as relationships:

- Lower ERASE, add modest GHOST, and keep input sparse to build an aging palimpsest.
- Put H1 near a stable repeat, let H2 reverse or drift, and use H3 as a slow counterlayer.
- Route Soak/Bleed to H1 or H2 when stereo movement should enter feedback; use MIX when
  it should affect only the final wet object.
- Use HOLD to freeze the current tape while heads continue searching it.
- Capture an isolated head when its behavior is more interesting than the complete mix.
- Capture the result into another tile, reshape it, and return it as a new generation.

The instrument is deliberately recursive, but same-tile live capture is blocked. Each
generation remains explicit and recoverable.

## Global Router

**F9** opens the modeless **Routing Matrix** from Main, FM, Mosaic, Sister or
TrackSister. Tile right-click and track-header right-click open this same window
at the corresponding source. The Router button beside OUT in Master EQ opens it
too. F9, Escape or the close button hides it; audio and keyboard playing continue.

Read **across a row**: that sound feeds every checked destination column.
Sources can feed multiple processors or physical outputs; inputs to each
processor are summed into one shared instance. Internal processors and external
hardware use the same connection model.

![Native routing matrix showing signal activity from a test signal](screenshots/routing-matrix/matrix-signal-activity.png)

### Default signal path

New configurations and **Reset to Default** use:

**Tiles/tracks + FM + Live Link → Main Mix → Master EQ → Limiter → OUT 1/2.**

Processor returns feed Main, but sources start with no effect sends; external
inputs start disconnected. New tracks own their complete routes. **Use Tile**
makes a track inherit each played tile's route instead; **Use Track** restores
an independent route. Tile routing still applies when playing the tile directly.

Prism, Pedalboard and Fallout output rows carry processed contributions. Sister's
row carries its tape/head mix, gated by MONITOR. Dry audio needs its own
connection. The processors' power controls still apply: an OFF processor can
receive audio while its output stays silent. Pedalboard is one POST rack;
PRE/head placements remain inside Sister. Route into Sister's column to feed
the tape; its legacy TILES/FM/EXT/TRACK source switches are inactive in matrix mode.
POWER, ROLL, HOLD, INPUT and MONITOR still affect the tape.

### Connections, levels and names

| Gesture/control | Result |
| --- | --- |
| Left-click a cell | Connect at 0 dB or disconnect |
| Right-click a cell | Select it without changing the patch |
| Drag or wheel Level label/slider | Adjust selected connection; wheel 1 dB, Shift+wheel 0.1 dB |
| Right-click Level label/slider | Reset to 0 dB; this can connect an unpatched cell; feedback retains its −6 dB ceiling |
| Drag or wheel Row Pan label/slider | Position all sends from that source; wheel 5 points, Shift+wheel 1 |
| Right-click Row Pan label/slider | Center at 0 |
| Stereo / Mono | Preserve stereo or sum to mono before pan |
| Wheel over grid | Scroll sources; Ctrl+wheel on a connected cell adjusts its level |
| Filters / output arrows | Browse tracks, tiles, inputs, returns and physical destinations |
| Middle-click IN row / OUT column, or Name I/O | Edit hardware alias with blinking caret; Enter saves, Escape cancels |

Inherited track controls are read-only until **Use Track** is selected. IN/OUT
channel numbers remain visible after naming. Input rows expose up to four pairs
and outputs up to eight pairs on the active devices. **N/A** means unavailable
on the current device: the route stays saved but is silent, with no redirection.
Direct physical routes bypass any EQ/limiter nodes they do not pass through;
the global OUT gain and final linked hardware guard still apply.

### Bulk routes, history and Mosaic

Ctrl-click rows for separate selections or Shift-click a range. Click a destination
header or selected cell to connect all selected sources; mixed selections connect
all first. Level and Row Pan affect the group. Inherited/legacy rows and invalid
loops cause the whole edit to be refused. Other outgoing destinations are kept.

Undo/Redo buttons and Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z in the Matrix retain 32 edits;
a drag or batch is one step. Original/Edited switches between the initial routing
and your edits without changing history. Restore confirms replacing the edited
patch and can itself be undone. Loading a different project clears this history;
saving stores the currently auditioned routing, not A/B or undo state.

Mosaic has its own bus, defaulting to Main. The Mosaic filter shows per-card routes.
BUS follows the bus; a custom route replaces that card's bus feed. To Mosaic Bus returns
it to the bus. Routes save with the project. The [Matrix guide](ROUTING_MATRIX.md)
explains bulk editing, restoration and routing details.

### Activity, clear and reset

Small green marks beside source rows show source activity, beneath headers show
arriving signal, and beneath connected cells show sends. They follow actual audio
with a gentle fade; feedback sends stay amber. Unpatched sources may light,
but disconnected cells and unavailable outputs stay dark. Physical output
indications are after OUT gain and the hardware guard. These are activity cues,
not calibrated meters or clip indicators. The [matrix guide](ROUTING_MATRIX.md)
explains inheritance, cancellation and the visible-window refresh behavior.

**Clear All** removes every connection, including hidden/off-page routes, and
cuts feedback. The matrix stays active and silent. **Reset to Default** restores
the stereo path above. Both act immediately, center row pan, restore stereo,
make tracks own their routes, disable graph feedback and preserve hardware names,
samples, notes and processor settings. Save the project to retain the change.

**MATRIX LIVE** is a status indicator and does not switch audio when clicked.
Original / Edited compares your starting routes and changes. It is not a state sequencer. Sequencing between saved
matrix patches is not implemented. Prism's Morph Matrix is a separate instrument.

### Feedback and older projects

Ordinary connections cannot close an internal loop. **Feedback** permits an
explicit delayed connection, shown amber with F, using a 64-sample delay and a
maximum −6 dB gain. **Cut Feedback** removes those connections and clears their
stored audio. Physical cable loops are outside the graph.

Existing projects/configurations retain their legacy engine until **Use Matrix**
is chosen. Supported ordinary serial chains import with the same processor order,
dry/wet settings and running effect histories. Imported processor rows say MIX;
new wet-only sends say WET. Original/Edited compares the starting routing and your
edits; Restore replaces your edits with the starting routes and can be undone.
Unsupported conversions leave the original sound and routes unchanged and explain
why. See the [matrix guide](ROUTING_MATRIX.md) for the current supported scope.
Clear All and Reset to Default intentionally replace the routing instead.

The [legacy routing reference](LEGACY_ROUTING.md), [source routing reference](SOURCE_ROUTING.md)
and [Router Performance reference](ROUTER_PERFORMANCE.md) describe the retained
serial engine. Its order, Bypass/Solo, timers, state sequencer, Insert assignments
and Sister source switches do not control an active matrix.

### Ambisonics output

Set the active speaker count (up to 16), names and hardware outputs in
**CFG → SPEAKER SETUP**. Inactive speaker columns are hidden in the Matrix; their
saved connections return when reactivated. **F9 → AMBISONICS** or **Ctrl+F9** opens
Field / Speakers / Motion. Route selected sources to the Ambisonics column and
choose 3–16 active speakers for its array. Each speaker can also receive direct
SPK connections at the same time. Muting Ambisonics leaves direct routes playing.
See [Ambisonics](AMBISONICS.md) for setup, layering and recording limits.

### Saving routing

**SAVE / Ctrl+S includes routing**: source routes, connection levels, row pan/mono,
track inheritance, feedback connections and hardware aliases. Loading another
project replaces the graph and aliases. Keep the complete named project folder,
including `sister-state.ini` and `project-data/`; see [project saving](#saving-moving-and-extracting-a-project).
Activity indicators are transient. Audio driver/device choices belong to CFG.

## External Insert

In matrix mode, an external processor is an **OUT → hardware → IN** path, without
a special Insert assignment. For a whole-mix Vulture loop:

1. Name OUT 3/4 **Vulture Send** and IN 5/6 **Vulture Return**.
2. Disconnect **Main → EQ** and connect **Main → OUT 3/4**.
3. Connect **IN 5/6 → EQ**, keeping **EQ → Limiter → OUT 1/2**.
4. Cable outputs 3/4 to the processor and its outputs to inputs 5/6.

Leaving Main → EQ connected mixes dry audio with the return. A missing return
is silent; restore Main → EQ and disconnect the send to hear the internal path.
A direct input-to-output patch works the same way. The [matrix guide](ROUTING_MATRIX.md)
includes parallel Terra routing and feedback limits.

Choose the active input/output driver in **CFG**. Windows ASIO uses one duplex
driver for both directions and exposes its channel pairs; the matrix does not
aggregate independent output devices. Named WASAPI stereo endpoints use their
local channel numbers. Use [ASIO setup](ASIO_AUDIO.md) or [JACK setup](JACK_AUDIO.md)
for the backend's port mapping. Backend, driver and buffer changes apply with
SAVE CONFIG without closing the app, after recording has finished or been cancelled.

**FILE OUT / Mosaic REC OUT** records OUT 1/2 before the final hardware guard;
it does not sum all separate sends/speaker outputs. An external processor must
remain connected during real-time capture. Raw EXT and individual head taps
keep their earlier positions. There is no automatic hardware round-trip latency
compensation. Existing serial projects retain the separate
[legacy Insert](LEGACY_ROUTING.md#legacy-external-insert).

## The four-slot FX pedalboard

![Four independently placed effects with a long topology transition](images/manual/fx-pedalboard.png)

Press the page button in Sister Machine until **FX** is visible. The pedalboard contains
5–20 independent processor slots, with 10 for a new project by default. Signal order
follows slot numbers; each slot chooses where it enters Sister's graph.

Five rows stay visible, with the existing control sizes and transition clocks fixed
in place. Click or hold the narrow right-hand up/down arrows to move one row at a
time; drag its thumb or click its track to page through the board. Up/Down keys work
while the pedalboard has focus, outside dialogs. The mouse wheel only adjusts the
parameter under the pointer; it never scrolls the board. Offscreen effects keep
processing and their transitions continue.

**+** appends an empty slot and brings it into view. **−** removes the last slot;
an effect-bearing slot requires confirmation, even when bypassed. Cancel or Escape
leaves it intact. To remove a different slot, reorder it to the end first. Remaining
slots retain their settings, MIDI target numbers and running DSP history. Removal
uses a short 20 ms handoff; it does not restart the audio device. Empty slots do not
run effect kernels. Removing active effects reduces their processing load after the
handoff; changing the count alone does not make the remaining effects cheaper.
Effect histories remain preallocated for the 20-slot capacity so live slot changes
require no audio-thread allocation; reducing the count does not shrink that reserved
storage.

`pedalboard_slots=10` in `tapesister.ini` controls only the next startup/New-project
slot count. Its accepted range is 5–20; values outside it are clamped. The alternate
spelling `PedalboardSlots` is accepted on input. Live +/− changes never overwrite
this default. Projects and Sister presets save the count and every slot's state;
a shared 20-slot project opens intact on a machine whose default is 5. Older files
without a count retain five slots. Slots 1–5 retain their historical MIDI and lock
IDs; added slots have independent learnable controls and Shift-click locks.

### Slot controls

Each row provides:

- numbered power switch;
- effect type;
- effect-specific parameters;
- GAIN from -12 to +12 dB;
- MIX;
- one placement: PRE, H1, H2, H3, or POST;
- UP/DN controls for reordering.

Cycle a slot's type to choose Empty, Reverb, Delay, Distortion, Grain, or Transient.
Types may be duplicated in any combination. Every slot owns independent state and history.

| Processor | Controls | Useful range/character |
| --- | --- | --- |
| Reverb | Size, Decay, Mix, Gain | compact room through very large space; decay reaches approximately 120 seconds |
| Delay | Time, Feedback, Mix, Gain | four-head tape delay, about 8–2000 ms |
| Distortion | Drive, Tone, Mix, Gain | RAT-like nonlinear stage with 2× oversampling |
| Grain | Size, Density, Pitch, Mix, Gain | 8–1000 ms grains, 0.25–120 events/s, ±24 semitones, 24 voices |
| Transient | Attack, Sustain, Response, Mix, Gain | stereo-linked envelope shaping |

Grain's five state squares save Size, Density and Pitch. Left-click an empty square
to capture; click another saved square to recall it over the GLIDE time. To change
a saved state, right-click it (blue), adjust the sound (amber), then left-click the
same square to save (green). Right-click editing interrupts GLIDE so you can hear
the stored sound immediately. Shift-click explicitly overwrites any square;
middle-click clears it. The other saved states stay intact.

### Placement

- **PRE** processes only newly arriving source material before INPUT, the write head,
  Duck, and feedback. Audio already stored on the tape is not processed again.
- **H1**, **H2**, or **H3** processes that head immediately after its read and before
  the head's later character/level path. On H1/H2, the processed result also participates
  in that head's feedback.
- **POST** processes the matrix Pedalboard input; in legacy mode it occupies the serial Router's Pedalboard stage.

Only one placement is active for each slot. If several slots share a placement, their
slot numbers determine their order at that point.

With Sister powered off, sources patched to Fallout/Pedalboard still use those
nodes. The legacy engine sends its ordinary mix through enabled POST effects.
PRE and head placements require the rolling machine. Turning Sister on or off preserves the global pedalboard settings,
transitions, and tails, along with Fallout's modulation state.

### Effect and master transitions

**EFFECT TRANSITION** controls slot power changes and live topology morphs such as type,
placement, and reordering. **MASTER TRANSITION** independently controls the MASTER FX
gate. Both are logarithmic from 10 ms to 60 minutes.

**MASTER FX** governs the complete live pedalboard and Fallout, including Fallout's
feedback return, with Sister powered on or off. Once its bypass transition finishes,
those processors add no effect to the signal. Their individual settings and
modulation clocks remain intact for re-enabling the master switch.

Master FX bypass is not a transport stop. In matrix mode, dry sound remains only
where a dry route is connected. Processing already
printed into Sister's tape memory remains part of that recorded sound. A long Master
transition can also keep effects audible while the bypass fades toward completion.

Changing a slot during a long transition does not freeze the interface or stop audio.
The old and new structures are handed over smoothly. Reversing an on/off transition
continues from the current gain instead of jumping back to an endpoint.

### FX Feedback

FX FEEDBACK returns Sister's completed wet contribution into its rolling write.
With Pedalboard downstream, this includes its POST processing; with Pedalboard
upstream, that processing has already entered the tape input. Its visible range
reaches 135%. It is intentionally capable of self-building
behavior, but the return is delayed by one sample, bounded, saturated, and processed by
the tape write safety path.

Start low. Feedback is cumulative: a quiet source can become dense after several buffer
passes, especially with long reverb, delay, low ERASE, or additional H1/H2 feedback.

### Pedalboard strategies

- Put Distortion at PRE to print harmonic density onto new tape while old memory remains
  unchanged.
- Put Grain on H2 and Delay on H1 so each recurrence develops differently.
- Place an early Reverb on H3 and a second Reverb at POST for nested space.
- Use a very slow effect transition to let an effect become part of the form rather than
  arriving as a switch event.
- Reorder two active processors over minutes to create a gradual topology transformation.
- Use duplicate delays at different placements instead of one exaggerated delay.

## Fallout

Fallout is a stereo deterioration and instability processor. In F9, connect
sources to **FALLOUT** and route its output onward. It works with Sister POWER
off. Its row carries the wet contribution scaled by MIX; dry sound needs a
separate connection. **FALLOUT** and **MASTER FX** gate processing; switching
Master FX preserves settings and modulation phase. The legacy serial engine
instead uses Fallout at its saved Router position.

### Main controls

- **MIX** scales the matrix wet return; in legacy serial routing it blends wet and dry.
- **FEEDBACK** is the legacy wet-return control. Matrix recirculation needs an
  explicit delayed Feedback connection; this slider does not create that connection.
- **NOISE** selects White, Pink, Brown, or Blue noise and controls its level.
- **DROP** creates random amplitude failures.
- **PAN** creates smoothed random equal-power positions.
- **SKIP** selects buffer-relative loop windows; SPAN controls their size.
- **BIT** combines sample hold, bit-depth reduction, and event rate.
- **PITCH** chooses from ratios `-3, -2, -1, -0.5, 0.5, 1, 2, 3`; RAMP controls the
  move and RATE controls how often a ratio is selected.

Drop, Pan, Skip, Bit, and Pitch each have a real master gate. Turning a component off
prevents remembered modulation assignments from continuing to act through it.

### Three transition clocks

Fallout gives different changes independent time scales:

- **PRESET** — complete preset changeover;
- **PARTS** — Drop/Pan/Skip/Bit/Pitch component switches;
- **MASTER** — the Fallout insert itself.

Each ranges logarithmically from 10 ms to 60 minutes. A preset recall fades the old
state to dry during the first half, installs the new state at the silent midpoint, and
fades the new state in during the second half. Master power is not stored in a preset,
so recall never unexpectedly engages Fallout.

### Fallout modulation

![Fallout modulation routing for the shared LFO and Rise clocks](images/manual/fallout-modulation.png)

Click **MOD** to open the target matrix. Every target has independent **L** (LFO) and
**R** (Rise) assignments. One LFO and one Rise clock may each control several targets.

Available targets include Mix, Feedback, Noise, Drop Rate, Pan Rate, Skip Span/Rate,
Bit Sample/Depth/Rate, and Pitch Ratio/Ramp/Rate.

#### LFO

The sine LFO ranges from one cycle per hour through 10 Hz. DEPTH sets a symmetric
excursion around the saved slider value. A control near an edge receives a smaller
symmetrical range rather than flattening against its limit.

#### Rise

Rise ranges from 1 second through 4 hours. It moves a target from its saved value toward
the upper limit. **SAW** repeats; **1-SHOT** rises once, reaches the apex, and returns to
the saved value. The endpoint is protected by a short de-click ramp even though the
phase display resets immediately.

When LFO and Rise share a target, Rise moves the center while the sine continues around
that moving center. Neither modulator moves or overwrites the saved panel control.

**RETRIGGER** restarts all Rise targets together. Opening MOD or assigning a new target
does not restart the clock. Re-engaging Fallout restarts a one-shot.

### Getting the most from Fallout

Fallout is most interesting when events are allowed to interact instead of every amount
being pushed to maximum.

- Use low Drop and Skip rates with a 10–30 minute Rise to make deterioration accumulate
  across a set.
- Let a one-hour LFO slowly move Feedback or Pitch Rate while a shorter Rise changes Mix.
- Assign Rise to Mix, Feedback, and Noise for a single coordinated weather front.
- Use a fast LFO on Pan or Bit Rate for animation while a very slow clock controls the
  larger form.
- Set a long PRESET time to travel between two complete failure environments.
- Put a POST reverb after Fallout so dropouts and pitch fragments leave independent tails.
- Feed Fallout back with low ERASE and GHOST to make errors become remembered material.

Factory starting points include **APPROACHING TRAIN**, **DUST WEATHER**, and
**DEAD TRANSMISSION**. Treat them as starting structures and Save As a user preset before
building a performance-specific version.

## Long transitions, LFOs, and compositional time

TapeSister's long clocks are intentionally much wider than conventional effect controls.
They are designed for performances that unfold over minutes or hours.

| Clock | Range | Best understood as |
| --- | --- | --- |
| Pedalboard effect transition | 10 ms–60 min | arrival/departure of one effect or topology |
| Pedalboard master transition | 10 ms–60 min | arrival/departure of the complete FX structure |
| Fallout parts transition | 10 ms–60 min | entry/exit of one deterioration process |
| Fallout master transition | 10 ms–60 min | entry/exit of Fallout as an instrument |
| Fallout preset transition | 10 ms–60 min | journey between two complete Fallout states |
| Fallout LFO | 1 cycle/hour–10 Hz | recurring motion from form to modulation |
| Fallout Rise | 1 s–4 h | repeating ramp or one-shot performance arc |
| Soak/Bleed cycle | about 333 s–0.333 s | stereo permeability and migration |

At short values these controls prevent clicks. At long values they become structure.
For example, a 45-minute Fallout master transition can make deterioration almost
imperceptibly enter a one-hour performance. A 30-minute one-shot Rise can increase
Feedback and Noise toward a climax while a one-hour LFO slowly changes Pitch Rate.

Long clocks keep running while their window is hidden. Preset changes and project saves
store authored settings, not the current audio history or live phase. For repeatable
performance timing, recall the preset and use RETRIGGER at the intended formal boundary.

## Master output, meter, and limiter

In matrix mode, the default path includes EQ and limiter, but a direct physical
connection can bypass these nodes. Global OUT and the final hardware guard still
apply. The stereo meter/file path follows OUT 1/2; it does not sum all sends.

The global output strip appears on every main and Sister page.

The default stereo path is:

> completed TapeSister mix → Master EQ → global limiter → final OUT fader → meter / FILE OUT

Click **EQ** in either window to open **Master / Room EQ**. This is a live
room/system correction tool: remove excess bass, tame a resonance, or adjust an
unfamiliar PA. It has five bands, each offering Bell, Low Shelf, High Shelf, High
Pass, Low Pass, or Notch. Frequency is logarithmic (20 Hz to approximately 20 kHz,
limited by the output sample rate), gain spans ±12 dB, and Q spans 0.30–8.00.
High/low passes have a fixed 12 dB/octave slope; gain is inactive for passes and notch.

Drag a numbered node horizontally for frequency and vertically for gain. Wheel a
node to adjust Q. The selected band's sliders show exact values; wheel them for
small changes, or Shift-wheel for finer changes. Shift-drag a node slows movement.
Right-click a node to zero its gain; middle-click it to toggle that band. Click the
type button to cycle forward, or right-click to cycle backward. The five buttons
below the graph now toggle each band's bypass; nodes select the band to edit.
Ctrl-click a button to solo that band's EQ, temporarily skipping the other filters.
Ctrl-click it again to restore the previous bypass states, or Ctrl-click another
button to move solo. Solo can audition a bypassed band without changing its saved
state. A plain bypass click exits solo; clicking the soloed band bypasses it.
Buttons display ON / BYPASS / SOLO / SKIP. The amber curve follows the active filters;
in global bypass, the remembered curve dims and the active response is flat.

**EQ ON / EQ BYPASS** compares the processed and original master. There is no automatic
loudness matching: boosts can increase limiter gain reduction. **RESET EQ** requires
a second click on **CONFIRM RESET** and returns all five bands to flat, with EQ bypassed.
It leaves the limiter and other settings alone. Escape or X closes the page. Physical
QWERTY notes and the arpeggiator keep playing, and Space still stops transport.

Hover an EQ button, graph node, or slider for 600 ms to see its controls and
shortcuts in the bottom status line. Moving away restores the operation message.

EQ state, including band bypass and solo, saves with project/session settings. Older projects load flat and
bypassed. Sister/FX/Fallout sound presets leave room EQ unchanged. Open the EQ page
before entering MIDI learn to map a band's frequency, gain, Q, or global bypass.

![Master / Room EQ](images/master-performance-eq.png)

The page's **LIMITER ON / OFF** button toggles the linked-stereo look-ahead limiter.
Its ceiling, look-ahead, and
release defaults are configured in `tapesister.ini`. Linked gain reduction preserves
stereo balance. `GR` in the footer shows gain reduction; `LIM OFF` confirms bypass.

The final **OUT** fader ranges from silence to unity and is smoothed. Because it follows
the limiter, lowering OUT cannot make the limiter work less; lower the levels feeding
the limiter when gain reduction is excessive. The L/R meter and Sister FILE/OUT capture
observe the post-fader signal.

The limiter is a safety boundary, not a substitute for gain staging. Watch INPUT,
Sister's internal OUT, slot GAIN/MIX, FX Feedback, Fallout Feedback, the final meter,
and the GR readout together.

## Presets and parameter locks

The shared Sister preset files retain complete Sister+FX snapshots. **Recalling from
the SisterMachine page changes only its tape controls and their parameter locks.**
It preserves the pedalboard's slot count, order, settings, bypasses, locks and transition
timers, along with FX MIX, Fallout and Prism. Their running transitions and effect
histories continue. This applies with SisterMachine power both on and off.

For an intentional full Sister+FX recall, use the footer bank on the **Pedalboard**
page (the Prism page's bottom footer also retains full recall). Fallout's page has
its own independent preset bank. Use the footer arrows to browse and click the
preset name to open the manager. Save As and Overwrite still store a complete
snapshot, so existing preset files and project saving remain compatible.

User presets support Save As, Overwrite, Rename, and Delete. Factory presets are
recall-only but can be used as Save As sources. An asterisk marks a recalled preset that
has been edited or differs from its full saved snapshot because other effects were
preserved during a SisterMachine-only recall.

Shift-click an adjustable Sister or FX parameter to lock it. Locked fields dim and
ignore click, drag, and wheel edits until Shift-clicked again. This is especially useful
when performing near extreme feedback or long-timer settings. Transport, source, target,
page, and Capture buttons remain ordinary controls.

Sister presets store sonic state and the lock mask. They do not store source-tile masks
or rolling tape audio. Fallout presets omit master power and live modulation phase.

## Saving, moving, and extracting a project

![Project save confirmation before atomic folder replacement](images/manual/project-save.png)

Saving `Terra Night.tsr` creates one movable folder named `Terra Night/`:

| Inside the project folder | Contents |
| --- | --- |
| `Terra Night.tsr` | Complete first Sample page |
| `manifest.txt` | Collection map |
| `sister-state.ini` | Sister/FX/Prism, EQ, routing graph, connection levels and hardware aliases |
| `project-data/` | Additional Sample pages and optional REC BANK state |
| `project-data/sister-tracker.tst` | TrackSister notes, volume/velocity, track routes, inheritance and editor state |
| `project-data/mosaic.tsm` | Mosaic layout, playback, card routing and EQ settings |
| `project-data/mosaic-000-dry.wav`, etc. | Pre-EQ audio for editable Mosaic source versions |
| `project-data/mosaic-000.wav`, etc. | Shared Mosaic source versions, stored once each as lossless 32-bit float audio |
| `samples/page-01/`, `samples/page-02/`, etc. | Extractable Sample-bank WAV copies |
| `samples/rec-bank/` | Extractable REC BANK WAV copies |

Every occupied Sample and REC tile also appears under `samples/` as an ordinary 16-bit
PCM WAV. Those copies retain standard tuning and loop metadata and can be extracted by
the user or loaded into another sampler. The TSR and its accompanying project data
preserve the editable project; the 16-bit copies are for extraction and interchange.
Mosaic stores its event audio in `project-data/`, including versions that differ from
the original Sample banks. Transport position and Mosaic undo history are not saved.

Move, copy, share, or back up the complete named folder. Separating the TSR from its
associated folder members breaks the complete multi-page project. TapeSister writes and
validates a sibling staging folder before replacing an existing project, preventing a
failed save from publishing a mixed or partial generation.

Saving an existing project preserves user-added files and folders at their original
relative paths, including extras inside `samples/` and `project-data/`. TapeSister
tracks its generated files individually. A user entry that conflicts with a file
needed by the new save stops the save and reports its name; move or rename the entry
before retrying. After a project has been saved with this protection, externally
changed generated files receive the same protection. Earlier edits to generated files
in old projects cannot be detected retroactively. Keep the complete project backed up.

If Save reports recovery is required, keep **both** sibling `.tapesister-partial` and
`.tapesister-backup` folders. User material may be split between them. See
[project-save behavior and recovery](validation/project-save-preservation.md).

`Ctrl+S` saves the active project. An existing destination requires overwrite
confirmation. A short SAVING overlay appears while the folder is built.

New saves use **TSR38**, **SISTRK v7**, **Mosaic format 6** and **Sister state v32**. Earlier formats
load; older application builds cannot open the new tile/score saves. Loading
replaces saved routing and hardware names. TrackSister starts stopped; activity
indicators and live voice state are not saved. Device names/backend/buffer and
MIDI Learn mappings remain machine-specific configuration.

Older projects may use an adjacent `<name>.tsr.samples/` folder. Keep that folder
with its `.tsr` when moving the older layout; do not rename or detach its members.

The long-lived `Captures/` archive intentionally remains outside project folders and is
never automatically deleted or rewritten.

## Exporting and exchanging sounds

`Ctrl+E` or **EXPORT** offers:

- **SELECTED WAV** — export the active tile as an ordinary WAV with compatible tuning
  and loop metadata;
- **COLLECTION** — export the occupied sound collection.

`.tsp` files are processing recipes. They do not contain audio and do not create project
folders. `.tsr` files are project state. WAV, FLAC, MP3, and Ogg Vorbis are directly
usable audio; any other non-project file can be auditioned and imported as raw data.

### TapeSister and TapeHead exchange

**FT2 LINK** uses an atomic exchange folder. TapeSister can send selected tiles or a
collection for TapeHead import and can receive a staged TapeHead transfer. The existing
exchange is file-based. For direct audio, select **TapeSister Live Link** as Tapehead's
output and patch **LIVE LINK → Sister** in F9 (legacy projects use TH SRC).
See [Live Link](LIVE_LINK.md).

See [FT2 Exchange](FT2_EXCHANGE.md) for the exchange protocol and TapeHead receiver
requirements.

## Configuration

CONFIG exposes the settings most likely to vary by computer or performance:

- audio backend, output device, and buffer request;
- input device and channel mode;
- MIDI device and channel;
- sample, TapeHead, exchange, and optional CDP paths;
- capture duration and recording thresholds;
- Sister startup buffer, channel/display behavior, levels, and window placement;
- global limiter and master-output defaults;
- waveform gesture resolution;
- palette.

**SAVE CONFIG** applies MIDI and audio backend/input/output/buffer changes without
closing the application. Audio is stopped briefly while devices reopen; the project,
windows, routing and aliases stay loaded. Finish or cancel recording first. A failed
change attempts to restore the previous audio setup, reports the error and keeps CFG
open without saving the failed choice. If restoration fails too, select an available
device and save again. This is a device reconfiguration, not a seamless audio handoff.
Named presets and projects keep musical state separate from device choices.

### Palette and Mosaic colors

Open **CFG → PALETTE**, the tracker's configuration **Palette** button, or
**Ctrl+Alt+P** for the floating palette window. Keep it open while moving between
workspaces; changes appear immediately, and playback continues.

Choose **Original**, **Soft**, **High Contrast**, **Night**, **Moss**, **Plum**,
**Ice**, or **Sister**, then use **Overall Look**, **Readability**, or **Components**.
Sister uses saturated gold, orange and purple from the splash artwork on a dark background.
Clicking a component also opens its interface and pins the palette selection;
Follow View can resume following the active workspace. Start with its eight relevant
colors, and open **Detail** for additional roles. Component overrides can be
reset to inherit the overall palette. **Shared Colors** exposes all legacy values.

![Floating palette window](screenshots/palette/editor.png)

Mosaic retains five source colors, a selection highlight, and separate playhead,
muted/solo and recording roles. Routing, Prism, the pedalboard, TrackSister and
the supporting windows also have component controls. Reverb is independent of
the right waveform color. Mandala artwork palettes stay separate.

Use RGB sliders or a hex value. **Undo/Redo**, **Show Before**, and **Revert
Session** make experiments reversible. **Done** keeps live changes for this run;
**Save Shared** saves the startup palette, and **Save As / Export** creates a
named `.pal` for **Load / Import**. Existing files require a second save to
replace them. See [the full palette guide](UNIVERSAL_PALETTE.md) for inheritance,
shortcuts, and compatibility with older TapeHead versions.

### Audio backends and device discovery

Linux includes **native JACK**, even when the installed SDL library omits JACK.
CFG also offers the normal audio backends compiled into SDL. Use CFG **SCAN** or
Insert **RESCAN** to refresh devices without reopening active streams. Device
choices belong to the active backend. For SDL backend changes, save once to
activate the backend, reopen CFG to choose its devices, then save again. Neither
step requires closing the app. ASIO lists its drivers immediately on selection,
so backend, duplex driver and buffer can be applied together.
See [JACK setup, endpoint mapping, buffering and tests](JACK_AUDIO.md).

CFG buffer requests are **128, 256, 512, or 1024** frames. JACK uses its server's
actual rate/period. F12 Audio Health shows the actual negotiated rate, frames and
channel count. Matrix inputs cover up to eight channels and outputs up to sixteen;
legacy Insert selectors address pairs in the first eight channels.

### Windows backend and device policy

The principal Windows `audio_backend` choices are:

- **Auto** — default and recommended; SDL chooses its preferred Windows backend;
- **WASAPI** — recommended when deliberately standardizing TapeSister, TapeHead,
  REAPER, and VB-CABLE on Windows shared-mode audio;
- **DirectSound** — compatibility option for systems where WASAPI is unsuitable;
- **ASIO** — one installed 64-bit duplex driver, including MOTU or VB-Audio Matrix.

Saving a backend change reinitializes audio in place. An invalid saved value
resolves to Auto and is reported in diagnostics. ASIO input/output use the same
driver, sample clock and callback buffer. Choose its sample rate in the driver
panel, then verify the negotiated setup in F12. Simultaneous REAPER/TapeSister
access depends on the driver's sharing rules. See [ASIO setup](ASIO_AUDIO.md).

A blank output or input setting deliberately means **SYSTEM DEFAULT**. A nonblank name
means exactly that device. TapeSister never silently substitutes a default device for
an unavailable named device:

- named output failure offers Retry, temporary system default for this session,
  continued operation without physical output, or Exit;
- accepting a temporary output fallback does not rewrite the saved device;
- named capture failure leaves EXT, external recording, and input monitoring
  unavailable while tiles, FM, audition, and internal Sister sources continue;
- capture hardware remains closed until EXT, external recording, or input monitoring
  actually requests it;
- device-add events retry the configured device, while repeated removal events are
  harmless and cannot close the same handle twice.

CONFIG identifies each endpoint as closed, opening, active, lost, retry-pending, or
fallback-active. Closed capture is normal when no capture-dependent feature is active.
Startup and recovery diagnostics in stderr and `tapesister-diagnostic.log` distinguish
configured and active names and report the active SDL backend, real SDL IDs, negotiated
rate, sample format, channels, buffer size, fallback approval, and latest error.

For Windows release validation, follow [WINDOWS_AUDIO_VALIDATION.md](WINDOWS_AUDIO_VALIDATION.md).

### External input channel modes

- **MIX** averages every available hardware channel to mono.
- **LEFT** uses hardware input 1 as dual mono.
- **RIGHT** uses hardware input 2 as dual mono, falling back to input 1 on a mono device.
- **STEREO** averages inputs 1/3/5/7 to left and 2/4/6/8 to right. A normal two-channel
  interface therefore remains exact stereo.

The eight compact IN indicators distinguish unavailable channels, available silent
channels, and current activity.

## Redrawing amplitude envelopes

Each DRAW stroke replaces the gain contour in the region you draw. Drawing a flat
line after a ramp produces a flat gain contour against the recoverable source;
it no longer multiplies the previous ramp. Sections drawn to zero can be restored
by another stroke. Regions outside the new stroke retain their existing envelope.
Cancel restores the previous audio, and each completed stroke is one undo step.
The source is kept with tile edit history (since TSR31), survives current save/reopen and tile
copying. A subsequent material-changing edit establishes new material to shape.
Previously baked envelopes in older projects cannot recover already lost audio;
the current sound becomes the source for the first new stroke.


## Performance safety and troubleshooting

### Immediate safety actions

- Space controls the current audition; in Mosaic it plays or pauses the arrangement.
- Mosaic STOP stops at the current position. Double-click STOP returns to the start. Shift+Backspace is the deliberate shared DSP panic and Mosaic reset in Mosaic, FX Canvas and the routing matrix outside text and modal editors.
- Escape cancels an active gesture/dialog first. From an event editor it returns to
  Mosaic; from Sister it restores the main application window. Only the main
  window X or EXIT button requests application exit.
- Lower the final OUT fader if speaker level is unsafe.
- Leave the limiter enabled when exploring feedback and extreme synthesis.
- Use headphones for microphone monitoring.

### No sound from a Sister source

Check POWER, ROLL, the relevant source switch, source mask, MONITOR, DRY/WET, source
mixer trim, head levels, internal OUT, master FX, final OUT, and the audio device. A
source routed into Sister is intentionally removed from its ordinary direct path.

For Mosaic, check that the arrangement is playing, the events are not muted or
excluded by solo, and the **TILES** input is enabled when Sister is powered.

### Sound continues after stopping an audition or bypassing effects

Mosaic has its own transport. Changing windows, stopping an editor audition, or
closing Sister's window leaves it running. The MOSAIC toolbar button remains lit
during background playback. Use STOP in Mosaic to stop the arrangement.

MASTER FX bypass fades the live processors to dry; it does not mute playback or
erase processed sound already recorded into Sister's tape. Check the Master
transition time if the effect takes longer than expected to disappear. Sister's
heads and feedback can also continue reading its memory after a source stops.
The final OUT fader controls the combined listening and output-file level.

### Capture will not start

For main Capture, deliberately trigger a source after arming. For REC BANK SRC EXT,
check the selected device, channel mode, IN indicators, and threshold. For Sister tile
Capture, confirm the destination is not also a Sister source.

If CONFIG says capture is **retry-pending** or **lost**, internal playback remains
available. Reconnect the configured input or select another input and save CONFIG. A
named input will not be replaced with the system default unless you deliberately change
the setting to SYSTEM DEFAULT.

### Output is disconnected

TapeSister remains responsive when physical output disappears. Reconnect the configured
device to trigger a retry, or open CONFIG, choose an output, and save. A temporary
system-default fallback is used only after approval and is labeled fallback-active;
the configured device remains unchanged.

### External input is only two channels

On Linux, choose the interface's multichannel or Pro Audio profile before starting
TapeSister. If the system exposes only two channels, TapeSister cannot recover the hidden
hardware inputs.

### Excessive gain reduction or harsh feedback

Reduce the level before the global limiter: Sister INPUT/internal OUT, effect slot gain,
effect Mix, FX Feedback, Fallout Feedback, or source trims. The final OUT fader is after
the limiter and changes listening level, not limiter drive.

### A function is unavailable on stereo material

Some offline operations remain intentionally mono until they can preserve linked stereo
behavior. Use WARP, SMEAR, TEAR, performance, Sister, and supported channel-aware tools,
or make a deliberate mono version rather than expecting a silent automatic fold-down.

## MIDI Learn and performance controllers

TapeSister's MIDI Learn works across the main and Sister Machine windows. Press
`Ctrl+Shift+M` from either window to enter Learn mode. Safe performance controls are
covered with an ice-cyan dither. The armed control changes to pale ice, and completed
mappings change to electric blue. Clicks manage mappings and do not change audio or
operate the underlying control.

![MIDI Learn over the main tile positions](images/midi-learn-main.png)

The mapping sequence is:

1. Open **CONFIG**, select the MIDI input, and choose **OMNI** or one channel.
2. Press `Ctrl+Shift+M`.
3. Click a highlighted tile, fader, switch, or performance action.
4. Move the desired fader or press the desired hardware button.
5. Repeat steps 3–4 for more controls. Learn remains open after each assignment.
6. Press `Ctrl+Shift+M` again, or press Escape twice within half a second, to leave.

One Escape cancels the currently armed control. Clicking that armed control again also
cancels it. Clicking an already mapped control removes its mapping immediately. This is
the fastest way to replace a mapping: remove it, click it again, then move the new
hardware control.

![MIDI Learn over Sister Machine's pedalboard](images/midi-learn-sister.png)

### MIDI messages and takeover

Learn accepts:

- Note On/Off pairs, normally used for momentary performance buttons;
- 7-bit Control Change values;
- full 14-bit pitch bend values on each MIDI channel.

Button-style targets such as tiles and switches learn Note or CC messages. Continuous
parameters learn CC or pitch bend, preventing small high-resolution fader movements
from claiming a tile while a hardware button is being pressed. For CC buttons,
TapeSister remembers whether the learned press message used zero or a positive value;
the opposite message is treated as release rather than a second activation.

Continuous controls use **Pickup** takeover by default. After loading TapeSister or
creating a mapping, a hardware fader must pass through the current software value before
it takes control. This prevents abrupt jumps during a set. Advanced users can change
`midi_learn_takeover=pickup` to `jump` in `tapesister.ini`.

Mapped Note messages are consumed by the mapping layer, so a tile-launch button does not
also play the note keyboard. Unmapped notes continue through the ordinary sample/FM
performance path. A tiny indicator beside the output L/R meter lights for roughly
140 ms for every accepted incoming message, including unmapped messages; it is a quick
check that TapeSister can see the controller.

### What can be mapped

- the 16 tile-launch positions on the active Sample page;
- main Master Out and Tile Fade;
- all continuous Sister tape, head, mixer, FX-pedalboard, Fallout, transition, timer,
  LFO, and Rise parameters visible on the current Sister page;
- safe live switches including Power, Roll, Hold, Monitor, Limiter, source routing,
  FX/slot enables, Fallout enables, Rise Retrigger, and Capture.

File operations, Clear, destructive waveform editing, preset management, effect type,
effect order, and placement are deliberately excluded. Mappings remain active when a
window or page is hidden. Tile mappings address slot positions, not particular sample
contents, so controller button 1 always addresses tile 1 on whichever Sample page is
active.

### XVI-M setup

The Michigan Synth Works XVI-M factory layout sends its sixteen 14-bit pitch-bend
faders on MIDI channels 1–16. Select **OMNI** in TapeSister so all sixteen arrive; no
conversion to 7-bit CC is required. Configure its sixteen buttons as distinct momentary
CC messages and map them to tiles 1–16. The factory-style `CC 80 / value 127` button
messages work directly. CC buttons avoid collisions with TapeSister's playable note
range and do not require MIDI output feedback.

Mappings are global and are saved immediately in the `[MIDI Learn]` section of
`tapesister.ini`; they are intentionally not embedded in `.tsr` projects. This first
implementation receives MIDI only and does not drive controller LEDs or motorized
faders.

## Current boundaries

- MIDI note input, velocity, channels, All Notes Off, sample polyphony, CC mapping,
  14-bit pitch bend, and global MIDI Learn are supported.
- TrackSister records note-on velocity in its volume column; continuous pressure/aftertouch recording is not implemented.
- Matrix patch-state sequencing is not implemented. Matrix colors are available in CFG → PALETTE → Routing / inserts.
- MIDI output feedback to controller LEDs and motorized controls is not implemented.
- FT2 Link exchange and direct Tapehead-to-TapeSister Live Link audio are supported.
- Mosaic holds up to 1,024 events with five voices per event; these are storage limits,
  and available processing capacity depends on the computer and effects in use.
- Portable builds still need target-machine audio and interaction checks before
  release. See the [Windows audio validation guide](WINDOWS_AUDIO_VALIDATION.md).

These boundaries are stated here so the manual can describe the current instrument
without confusing planned features with controls that already exist.

### Current project and live tile level

The main canvas footer shows the current project filename beside Undo/gain
reduction, with `*` for unsaved changes. The window title shows the full filename
in every workspace. A successful project save clears the indicator.

**F11 → Live Tiles** lowers manual QWERTY/MIDI notes and tile launchers independently
of Mosaic, ARP and TrackSister. The Matrix Tiles filter includes **Live Tile Bus**;
Mosaic includes **Mosaic Bus**. Select cards and click **To Mosaic Bus** to remove
custom routes without using Undo. See [Routing Matrix](ROUTING_MATRIX.md).

![Project filename and unsaved indicator](screenshots/performance/project-filename.png)

### Input and output channel ranges

In CFG, set FIRST/LAST under INPUT RANGE and OUTPUT RANGE, then SAVE CONFIG.
For ten outputs use 1–10; ALL follows the device. Numbers stay physical: 3–10
does not become 1–8. This applies to Linux and Windows, including ASIO.
SPEAKER SETUP controls speaker names, count and output assignments. The matrix
shows only enabled speakers mapped to available outputs in the saved range;
hidden routes are retained. REC selects the recording input mode separately.
See [channel setup and JACK/ASIO behavior](AUDIO_CHANNEL_RANGES.md).

### Meta FX racks

F9 → ADD EFFECT + → META FX creates an independent eight-stage rack.
EDIT META FX opens its chain, four shared macros, A/B macro states and portable
`.tsmfx` presets. Dispersion and Resonator are also available individually in
the pedalboard and Matrix. See [Meta FX](META_FX.md) for controls and routing.

## Credits

Open **F11 → CREDITS** or **Shift+F12** for the illustrated credits list.
Any key or click closes it; audio keeps running. The same screen appears for two
seconds after a confirmed quit. Set `exit_credits=0` in `tapesister.ini` to disable
the farewell. See [Credits](CREDITS.md) for acknowledgments and details.
