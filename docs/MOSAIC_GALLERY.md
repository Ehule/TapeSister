# Mosaic Gallery

A project can contain up to 16 named Mosaic canvases: separate paintings sharing
one sound collection and one effects/output chain. Page changes can be manual or driven by the Gallery sequencer.

Open **GALLERY** at the top of Mosaic, or press **Ctrl+G** with Mosaic focused
(Ctrl+G groups objects when FX Canvas is focused). Click **NEW** to add an
empty canvas. Select a row, choose how it should enter, then click **ENTER** or
press Enter. The asterisk marks the active canvas; selecting a row alone does not
change playback. **Ctrl+Page Up / Ctrl+Page Down** turns to the previous/next canvas
using its entry setting. Ordinary Page Up/Down still scrolls the current picture.

Gallery and Sequencer buttons flash when pressed, including controls that are
already active. Buttons that open or close a view show the pressed state while
held and switch on release. Transport responds on press.

**RENAME** accepts 1–47 printable ASCII characters. Ctrl+A clears the name for
replacement, Enter applies it, and Escape cancels. **DELETE** asks for a second
click and only removes an inactive canvas after a crossfade has finished. The
last canvas cannot be deleted. Names, order, entry choices, selected canvas and
fade duration are saved with the project.

![Native Gallery panel](images/mosaic-gallery.png)

## Turning a page

| Destination entry | Behavior |
| --- | --- |
| START | Rewind to zero and rearm the destination's loop triggers. |
| RESUME | Continue its retained playhead and loop phases from when its previous fade finished. |
| AT MARKER | Rewind/rearm at the selected stored timeline marker on that canvas. An empty marker prevents the switch. |

Click ENTRY to cycle modes. Click MARKER to cycle its 16 slots, or wheel over it
in either direction. The marker must already have been stored on the destination
canvas; existing Mosaic marker controls create and edit those points.

Click the left/right halves of FADE, or wheel over it, to adjust the transition
from 0 to 30 seconds in quarter-second steps. The default is 2 seconds. A page
turn inherits the current timeline's playing/paused state. Paused timelines stay
paused; independently running loops can still crossfade. If everything is silent,
browsing changes pages immediately. A zero-second fade is an immediate switch.

During a fade, the outgoing picture continues while the destination enters. Only
these two canvases render. A further page turn waits until the fade finishes; it
is not queued. The outgoing canvas then parks, retaining its runtime position for
RESUME. Its exclusive Matrix effect chains then fade out over 5 ms and suspend
processing, retaining their DSP history in memory until the canvas returns. The
ownership check runs at audio-block boundaries, so suspension starts no later
than the next callback after the page fade. Both canvases remain awake throughout
the fade. Even never-visited canvases have their exclusive engines suspended.

Shared effects stay awake when used by the active canvas, a held source note, a
configured tile/tracker route, or a fixed bus. Sidechain and feedback connections
are included. Unowned effects and global buses remain project-wide. This is
independent of the FX Canvas view filter, bypass and wet/dry settings.

Each canvas retains its own cards, loop definitions, sequences, envelope,
markers, saved views and arrangement undo history. The current zoom/scroll also
returns when revisiting a canvas during the session. Runtime playheads, sounding
notes, undo history and current scroll are not restored when reopening a project.

The fade is applied to Mosaic's main signal and every routing/send/reference tap
before the shared effects chain. It uses constant-sum gains so identical pictures
do not gain volume halfway through the transition. Shared effect tails continue.
Space and the F11 Mosaic/Looper controls reach both audible canvases during a fade;
parked canvases remain parked. F11 Reset retains its existing rewind/rearm behavior.

Finish a tile/loop take, card edit or drag before switching. **REC FILE** can run
through the whole Gallery performance, including the page changes. Held source
keyboard notes keep their existing audio until released; the destination's source
KEYS selection starts cleared so subsequent notes use an explicit new selection.
Sample/Record banks, TrackSister, ARP, effects and output controls remain shared.

## Gallery sequencer

Gallery and Gallery Sequencer open in separate resizable native windows, maximized by default. Drag their native title bars to move them; the toolbar offers **MAXIMIZE / RESTORE**, **FULLSCREEN**, and **ON TOP**. Alt+Enter (or Alt+F11) toggles fullscreen in the focused window. Esc returns from the sequencer to Gallery, then to Mosaic, without stopping playback. Mosaic remains usable while these windows are open. Add, Duplicate, Delete, and reorder remain available while the sequence is running or paused.

Open **GALLERY → SEQUENCER**. The Prism-style grid has 64 available steps,
shown in four pages of sixteen. Each step references a canvas by stable identity
and selects an **IN** and **OUT** point. The same canvas may appear more than once
with different sections, and a step may repeat its section before advancing.

![Gallery sequencer in the native application](images/gallery-sequencer.png)

| Control | Behavior |
| --- | --- |
| Grid cell | Select a step to edit. Playback continues. |
| CANVAS | Click/wheel to choose a Gallery canvas. Names follow renaming and reordering. |
| IN / OUT | Click/wheel through marker slots and time choices; OUT also offers END. Right-click to type seconds or `M:SS`. Zero means START. |
| REPEAT | Number of visits to this section before advancing, including the first visit. |
| FADE | Outgoing crossfade duration, in seconds. Click/wheel adjusts it; Shift gives fine adjustment. Right-click types a value. |
| Curve | LINEAR (constant sum), SMOOTH (constant sum), or EQUAL POWER. |
| PLAY / PAUSE | Start from the selected step, or pause/resume both audible playheads and their transition. Space does the same in this panel. |
| STOP | Stop sequence playback at the current position; effects can decay. Mosaic Escape retains its engine-stop behavior outside dialogs. |
| LOOP, FROM, TO | Repeat the chosen inclusive group of steps. Steps before FROM play once; the loop returns from TO to FROM. |
| QUEUE / Enter | Choose the step to enter at the current section's next boundary. |
| NEXT | Advance immediately, using the current step's fade where there is room. |
| LAUNCH SELECTED | Immediately enter the selected step, or start there when stopped. Wait for an existing fade to finish. |
| ADD / DUP / DELETE / EARLIER / LATER | Arrange the steps while playing, paused, or stopped. The playing section and any crossfade continue uninterrupted. Parameter edits apply on the next visit. |
| Escape / < GALLERY | Return to Gallery without stopping playback. A further Escape returns to Mosaic. |

For example, step 01 can play Canvas 1 from M03 to M04, and step 02 Canvas 4
from M05 to M06. Enable LOOP from 01 to 02 to alternate those sections. Set each
OUT to END to play from its start marker through the end of its canvas instead.
An explicit time endpoint can include silence beyond the last card.

A fade **finishes at the outgoing OUT point**. The incoming canvas starts at IN
when that fade begins; its playhead continues through the overlap. A zero-second
fade switches at OUT. Each step sets its own outgoing curve and duration. To keep
both section boundaries possible with only two simultaneous renderers, a fade
fits within half of each participating section's duration. The playing status
shows the effective duration. Changing tape speed also changes the time needed
to reach the marker; the fade still ends at that marker.

Same-canvas repeats use a preallocated second playback state, retaining the
outgoing audio and pattern playheads through the fade. They share the existing
canvas's effect chain. A transition does not create a second private effects
chain. Shared effect tails retain the existing Gallery behavior; exclusive
movement effects follow Gallery's existing suspend/wake policy.

The current section's range, repeats, and fade settings are frozen for its visit.
Adding or moving steps preserves the playing step and queued destination by identity.
Loop endpoints follow their steps; adding directly after TO includes the new step.
Deleting the playing step finishes its current pass, then continues to the next
surviving step (or returns to FROM when deleting TO in a loop). It does not repeat
the deleted step. Deleting a queued step clears that queue. At least one step is
retained. These edits also work during a crossfade and while paused.
Marker or parameter edits take effect on the next visit. Missing canvases/markers and
reversed or empty ranges are marked in the editor and prevent Play. If a future
reference disappears during playback, the sequence stops at the boundary and
shows the reason; it never substitutes a different canvas or a zero-time marker.
Canvas repeat and marker-loop settings are retained but the sequencer owns section
boundaries while running. Automatic turns follow the audio clock, including when
the Gallery panel is closed. Mosaic follows the playing canvas when no card edit
or gesture is in progress.

### Playing a form twice

Open **Mosaic → Gallery → Sequencer → Sets + Shuffle → Form**. Start with
a saved set and Loop off. A form uses the whole set’s elapsed time, including
repeats, tape speeds and overlaps. The two graphs have nine points each.
Click or drag across them. Click a limit to raise it, right-click to lower
it, or use the wheel. Shift changes chance by one percentage point.

- **Density** limits simultaneous timeline cards per canvas. A low point
  selects the minimum, a high point the maximum. Intermediate values change
  continuously and round to whole cards. Eligible cards enter in Mosaic slot
  order after mute and solo. The existing 5 ms gain ramp keeps voices in
  phase. Direct audition, independently launched live loops and video stay
  outside the limit. Both scenes can sound during a crossfade.
- **Recurrence** sets the chance of a return at each eligible cue’s start.
  Use the arrows to select a cue. **Remember** offers its passage for later
  use. **Allow Return** lets a later cue borrow from the earlier memories.
  A return begins at the donor’s IN and lasts exactly as long as one visit
  to the target, preserving repeats and fades. Only long enough passages
  qualify. An impossible return reports the cue and leaves the plan alone.
- **Pin** protects the original passage and all its layers. A pinned cue
  may still be remembered. Seed changes affect the choice of returns.
  Stop before editing or generating. **Audition** on the plan plays the
  original. **Preview Form** resolves the choices. Space starts or stops
  audition. Escape leaves playback running. The gold line follows the take.
  Stop and **Bypass** to get the source plan back.

Try four equally long sections with several overlapping audio cards.
Remember cues 1 and 2, allow a return at 3 and pin 4. Raise minimum return
chance to 100%, set density limits to one and three, and draw a rise and fall.
Preview with seed 1, audition, stop and **Keep As** Night A. Select the
original set, choose seed 32 and keep Night B. The third cue changes from
the first memory to the second. The shape and ending stay in place.

**Save Project** writes the plan and named takes together. Keep the source
set for new versions. Takes store curves, limits, seed and resolved steps.
Their return labels refer to the original cue numbers. Each is an editable
arrangement sharing the project’s canvases. Moving a marker or editing
source audio can change playback. Replay from the start after changing
timings to recalculate the curve. Use REC FILE or KEEP to preserve the
actual performance including improvisation. Unkept previews remain temporary.

For a repeatable check run `ctest -R mosaic_gallery --output-on-failure`
in the build directory. Run `tapesister --diagnostic-performance 16 gallery-form-a`
and then `tapesister --diagnostic-performance 16 gallery-form-b`. Each run
uses synthetic tones and writes a separate stereo take through KEEP.

### Saved sets and timed shuffle

Open **Gallery → Sequencer → Sets + Shuffle**. Click a saved name to switch
plans in the loaded project. The first step is selected. Press **Audition**
to start at step one, then **Stop** to finish. **View / Edit Steps** shows
the usual controls for the current set. Browsing never launches a set.
Stop the sequencer before changing sets or shuffling, even when paused.

- **Rename** gives the current plan a name. **Copy** makes an independent
  editable arrangement. Order, ranges, fades, repeats and loop settings
  belong to the set. Canvas content, markers, routing and effects are shared.
  Use **Delete** then **Confirm** to remove one arrangement.
- Click **Show Length** to type minutes and seconds (for example `39:00`)
  or seconds. Enter a movement count from 1 to 64. Pick **Fixed Fade** and
  type one duration, or **Variable Fade** and enter a minimum and maximum.
  Click fields to type, Enter to apply, Escape to cancel. The wheel also
  adjusts values. Hold Shift for finer increments.
- Shuffle draws from all nonempty canvases, including material outside
  the current cuts. **Pin Opener** keeps the saved set’s first canvas.
  **Pin Closer** keeps its last canvas. Enable
  **Repeats** to permit more than one visit to a canvas.
- **Shuffle** prepares a stopped preview. Audition it, edit the steps,
  shuffle again, or **Discard** to restore the saved plan. **Keep As**
  stores an exact named copy. **Save Project** writes the sets and selection
  to disk. Saving during a preview preserves the underlying set. An unkept
  preview is temporary and will disappear on reload.

#### Choosing where movements enter and leave

Click or scroll **IN** and **OUT** separately before shuffling. Each cycles
through three choices. Both default to **Free**, preserving previous behavior.

| Mode | What happens at that end of each section |
| --- | --- |
| Free | Choose a time within the canvas. |
| Marker Aware | Prefer a stored marker. Allow a timed cut to fit the show, including when markers are missing. |
| Markers Only | Require a stored marker on that side. Skip canvases without a usable cut. |

Try **IN → Markers Only** and **OUT → Free** to start at a musical landmark
and leave at a different time each night. The preview counts the linked
endpoints. **View / Edit Steps** shows their original marker numbers. Kept
sets save the references. Moving a marker changes linked cuts and may
change the runtime. Removing it flags the step for repair.

Pins normally use the canvas start or end. On a **Markers Only** side a
pinned opener uses the earliest stored marker and a pinned closer uses the
latest. Only stored markers within the material count. An unmarked canvas
edge never substitutes for a required marker. The OUT point is where the
fade finishes.

Shuffle accounts for tape speed, required overlaps and both neighboring
section lengths. With strict endpoints, some durations may be unreachable.
The search tries alternate arrangements and variable fades within the chosen
limits. If it cannot hit the target, **Closest Found** shows the best runtime
found and how far over or under it is. The search is bounded for longer
shows, so a different shuffle can find a closer fit. Check the preview before
keeping a set for a hard cutoff. If there are too few valid cuts, the
current set or preview stays intact.

The planned length includes overlaps, even at different canvas speeds.
For eight movements and seven 16-second fades, a 39-minute show uses 40:52
of sections. The estimate assumes continuous playback at the
current tape speeds. Manual jumps, pauses, loops and effect tails can
change the actual end time.

A single default set still writes Gallery manifest version 2. Renaming or
adding sets uses version 3, which requires a build with saved-set support.
Older projects open as one set called **Sequence 1**. Playback stays stopped
on open. Use Save As to retain a copy for earlier builds.

**REC FILE** records the performed
sequence. Offline Render remains a selected-canvas render and does not launch the
sequence automatically.

### Collect a set for the stage

Stop the sequence, keep or discard any preview, then select a named set under
**Sets + Shuffle**. Choose [Collect Performance](COLLECT_PERFORMANCE.md) to
copy that set, its canvases, project audio, visual media and routing to a new
folder. Choose optional KEEP originals, Counterweight scores, Evolution
families and personal instruments. Open the copied TSR to check the transfer.

## Reordering canvases

Select a canvas and click **MOVE EARLIER** / **MOVE LATER**, or use **Alt+Up** /
**Alt+Down**. Its name, cards, entry setting and saved FX positions follow it.
Playback and both sides of a running crossfade retain their current positions.
Save the project to keep the new playlist order.

## Importing and exporting a canvas

Use **IMPORT** in Gallery, choose a project's `.tsr`, then select a canvas and
choose **ADD TO END** or **REPLACE [selected canvas]**, then press **IMPORT**.
ADD TO END creates an inactive page; click ENTER when you want to turn to it.
REPLACE keeps the selected playlist position and works even when all 16 slots
are occupied. A populated destination requires a second **CONFIRM**. Stop its
playback, audition and live loops before replacing the active canvas; an inactive
canvas can be replaced while another plays. Imports wait for a Gallery fade to
finish. Replacement receives a fresh identity so old card selections cannot
address the newly imported cards. It starts stopped when replacing the active page.

The chooser reads names first and only decodes the chosen canvas's audio. Audio,
pattern snapshots and all downstream Matrix effect instances connected directly
to those cards are staged before publication. Instance destinations and sidechains
are remapped to fresh effect IDs/slots, including embedded SunVox patches and
settings. Saved card/effect groups are placed below existing FX Canvas positions.
Missing effects, allocation failures or a conflicting graph cancel the
import without replacing cards or changing live routing.

Replacement recycles effect slots used exclusively by the replaced canvas. Effects
fed by other canvases, tiles, tracks or fixed buses remain intact. Existing FX undo
and A/B snapshots reset after a successful import so recalling an old graph cannot
remove the newly imported processors. Linked processors can extend beyond the original 16 ports.
If a movement uses an inline insert from the early experimental build,
unlink it in [Routing](DYNAMIC_FX.md) before importing the movement.

![Import file browser over Mosaic](images/mosaic-gallery-import-browser.png)

Both pre-Gallery single-canvas bundles and projects opened and saved by the new
build are supported. To combine older pieces such as *A Pale Weight* and *Where
Weight Dissolves*:

1. Open each legacy project in the new build and Save As into its own new named
   bundle, retaining the originals.
2. Open the Gallery project you want to assemble.
3. IMPORT the saved TSR for the first piece and choose its canvas. Repeat for the
   second piece, then save the combined Gallery.

**EXPORT** writes the selected canvas as a portable single-canvas TSR bundle,
which also opens as its own project. Choose a new name: existing bundle folders
are protected from replacement. Copy or move the **whole named folder**, including
`project-data`, rather than only its `.tsr` file.

![Export file browser over Mosaic](images/mosaic-gallery-export-browser.png)

The bundle includes placed audio, editable EQ originals, immutable pattern scores
and their sample assets, cards/loop settings, envelope, markers and saved views.
It does not export unplaced bank sounds, arrangement undo, running loop phases or
other canvases. A destination assigns a fresh canvas identity when importing.

Gallery EXPORT now includes Matrix routing and embedded effect definitions so
later imports can reconstruct the selected cards' linked instance chains. ARP,
fixed-processor settings, master controls and the main TrackSister song remain
part of the destination project. Fixed buses (including the shared Mosaic bus)
and physical outputs keep their destination meanings; these are not private
per-canvas processors. Enable destination Matrix routing before importing a canvas
that needs instance effects. Older exports made without their linked effects
cannot reconstruct those missing processors and report an import error.

Imported patterns keep their own sample snapshots rather than resolving by
destination bank number. A piece can still sound different through another
project's shared buses or finishing chain. REC FILE exports its finished sound.

![Choose a canvas to import](images/mosaic-gallery-import.png)

Video change cards travel with each canvas as external media references. See
[Mosaic video changes](MOSAIC_VIDEO.md); moving an exported canvas does not copy
its original video folder.

## Saving and rendering

Save/Open and New operate on the entire Gallery. Opening an older single-canvas
project creates a one-canvas Gallery. A multi-canvas project stores each canvas and
its source snapshots under `project-data/canvas-NNN`, plus `gallery.tsg`. Older
TapeSister builds reject that arrangement rather than silently discarding pages;
use a Gallery-capable build to edit multi-canvas projects.

Offline Render exports the selected canvas from its beginning, alongside the
other chosen instruments. It does not replay manual page turns. Use REC FILE to
capture a Gallery performance. Use the Gallery sequencer for automated page changes and marker ranges; capture
that performance with REC FILE.

## Validation and manual check

Built from main `4a4c846` after #170 merged. Linux Release application/core,
system FFmpeg, CDP/video bundles and physical MIDI backend disabled. Large SDL
controller harnesses used O0 with assertions; core/application remained Release.

- All 23 checks in `.github/pr-regressions.txt` passed, including
  Gallery core/controller, existing Mosaic/loop, F11, clock, routing, tracker,
  recording and transactional save regressions. The embedded tracker case
  passed again in a fresh fixture after an earlier saved test bundle blocked
  its first attempt to save.
- Canvas transfer tests cover a pre-Gallery Mosaic v14 project, opening/saving
  it through the new project loader, and importing both versions. They check
  moved bundles without the original locations, audio/pattern assets, selection
  from a multi-canvas project, missing-page rejection and protection of existing
  export folders. The controller case uses actual Gallery/browser/pending-file
  handlers and checks that banks, effects, active audio and project path survive.
- The final focused Gallery/loop tests passed after adding CRLF metadata and
  fractional-size modal rendering checks. New-project/reopen and offline export
  integration tests also passed, including a non-root selected canvas.
- Gallery core/storage passed with the complete core built under AddressSanitizer
  and UndefinedBehaviorSanitizer. Leak checking was disabled because this host's
  process namespace prevents LeakSanitizer inspection.
- Audio checks compare both renderers' weighted signal and routing taps sample by
  sample, verify a bit-identical single-canvas fast path, test retained loop
  phase, and read back the actual REC FILE WAV after several page turns.
- Both Gallery file browsers are checked against the ordinary canvas browser
  pixel for pixel after clicking their buttons. The regression failed with the
  invisible-browser bug and passes with active browsers drawn above Mosaic.
  General Mosaic, Gallery and live-loop controller checks passed (37.37 seconds).
- Screenshots use production rendering with synthetic audio fixtures. No physical
  MIDI, Windows/ASIO, X220 capacity or subjective listening result is claimed.

Manual check on the target machine:

1. Open an existing project; confirm its original painting appears as Canvas 1.
2. Create/name a second canvas, place different sounds, and switch during playback
   with a two-second fade. Try another switch mid-fade and confirm it waits for
   another deliberate request. Adjust FADE with clicks and the wheel.
3. Try Resume after leaving running loops, Start to rearm them, and At Marker
   with a stored point. Check F11 Pause/Resume/Reset during and after a fade.
4. Start REC FILE, turn several pages, stop and listen to the resulting recording.
   Confirm a tile/loop take prevents a page turn until that take finishes.
5. Save with Canvas 2 selected, reopen, verify both paintings and entry settings,
   then use New and confirm a single empty canvas. Delete an inactive canvas by
   confirming twice; active/last-canvas deletion must remain blocked.

![Stored marker entry](images/mosaic-gallery-marker-entry.png)
