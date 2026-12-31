# Mosaic

Mosaic arranges sample events on a free canvas. Time runs downward. Horizontal
position and width organize the picture; they do not change timing or pan.
The arrangement is another input to TapeSister's existing global effects,
Sister Machine and output recorder.

![Mosaic in the native renderer](images/mosaic.png)

## DJ sets

Open **DJ** or press **Ctrl+J** to rehearse overlapping TrackSister Song cards,
cue the next entry, repeat a transition and take over the crossfade. A
[SampleSister DJ set](TRACKER_DJ.md) brings the songs, timing and channel cuts
into an empty canvas in one step.

## Live input cards

You can play a whole movement on an external instrument or microphone with
an empty sample bank. Each input card marks **when** to send the instrument to
a particular route. You supply the sound as you play.

![Three windows on input 1/2 feeding three pedalboards. The tapered areas show how the signal moves between them.](images/mosaic-inputs.png)

1. Select your interface and input range in the audio settings. In Mosaic,
   open **INPUTS**. An underline indicates an open channel or pair. You can
   arrange a set with the interface disconnected.
2. Drag **STEREO 1/2** onto the timeline twice. The cards are named **IN 1/2 A**
   and **IN 1/2 B**. For a single mic, drag **MONO IN 1** twice instead.
   Drag a top or bottom edge to change the time window. New cards start at
   eight seconds and show **PATCH F9** until connected.
3. Press **F9** to open [FX Canvas](FX_CANVAS.md). Choose **+ Effect → Pedalboard**
   twice. Connect A to the first board and B to the second. Connect each
   board to Main. Double-click each board to choose its effects. Use the
   individual Mosaic cards as sources. A patched hardware card opens the
   input automatically when canvas routing is enabled. The interface stays
   ready between windows and for upcoming Gallery movements. Blank cards,
   LIVE TILES and FROM CARD do not open the interface on their own.
4. Return to Mosaic and press **Space** to play. Try A from 0 to 12 seconds
   and B from 8 to 20 seconds. At 8 seconds the first board gets the whole
   input. At 10 seconds each gets half. At 12 seconds the second gets it all.
   Moving B earlier makes the transition longer. Leave a gap to stop sending
   new sound to either board.

### Crossfade between fully wet and dry

Keep **IN 1/2 A**, **B** and **C** on separate effects. To hear just the
instrument during **D**, drag **STEREO 1/2** from INPUTS a fourth time.
Double-click the new **IN 1/2 D**, select **DRY TO MAIN** and click **APPLY**.
This adds a normal cable from D to Main. It bypasses the three effects and
still passes through the master chain. Any unpatched routing card can do
this. A copy of a patched card keeps its cables.

![IN 1/2 D with Dry to Main selected and an S curve drawn between the two paths](images/mosaic-dry.png)

1. In **F9**, if the plain **IN 1/2** row already feeds Main, select that
   cable alone and press **Delete**. It plays continuously. Turn off any
   separate direct monitoring of that input as well.
2. Set the dedicated effects to **100% wet** wherever they have a mix
   control. Select **POST FX** on the wet cards to fade their returns,
   including delay and reverb tails. D needs no effect.
3. Leave the four cards on **AUTO**, or give them the same group. Try C
   from 0 to 12 seconds and D from 8 to 20. With a linear fade, C is all wet
   at 8 seconds, the gains are equal at 10, and D is all dry at 12. Draw on
   D to change that transition. Overlap the next wet card with D to fade back.

### Timeline routing

Double-click a routing card, or select it and click **INPUTS → EDIT XFADE**.
The overlap sets the duration. **The incoming card sets the curve for both
sides.** Each card has its own PRE or POST switch. To fade both returns,
select POST on both cards.

![A drawn handoff on the second pedalboard. The incoming line briefly dips before taking over.](images/mosaic-routing.png)

Try a three-source movement with one dedicated pedalboard per card. Patch
each board to Main in F9. The return on 5/6 is audio already arriving from
an external processor. The card creates no hardware send.

| Time | Drag from INPUTS | Group | Incoming curve | Fader |
| --- | --- | --- | --- | --- |
| 0–30 s | Stereo 1/2 | G01 | Linear | PRE |
| 20–55 s | Stereo 3/4 | G01 | Equal power | POST |
| 45–75 s | Stereo 5/6 | G01 | Draw | POST |

At 20 s the second board starts receiving full signal behind a closed
return. By 25 s the first board gets about 71% of its input and the second
board returns about 71% of its processed signal. At 30 s the first send
closes and its echoes can still ring. Draw a dip in the last handoff to
bring 3/4 back briefly before the external return takes over.

- **AUTO** links copies of the same source. Mono 1 and stereo 1/2 are
  independent. Use **− / +** to pick the same group (G01–G32) on different
  sources, or separate groups to layer them.
- **LINEAR** keeps the two gains adding to one. Try it for two copies of
  one phrase. **EQUAL POWER** keeps the sum of squared gains at one. Try it
  for independent instruments. With identical signals it can boost the middle.
- **EXPONENTIAL** waits longer before bringing in the new path. **S CURVE**
  eases into and out of the overlap. Drag directly on the graph to draw the
  incoming gain. The other line follows it. Endpoints stay fixed. **Enter**
  applies the whole edit, **Esc** cancels and **Ctrl+Z** undoes it.
- **PRE FX** fades the send. Delay and reverb tails can ring beyond the
  card. **POST FX** feeds the effect throughout the window and fades its
  whole return, including the card's entrance and exit fades. Use a separate
  numbered pedalboard or processor for each POST card. Put the entire chain
  inside that board if you want the fade after all its effects. Downstream
  effects still receive the faded return.
- Keep other sources and hardware rows off that dedicated board. A direct
  output, multiple destinations, a sidechain or a destination shared by
  another card on the same canvas uses PRE. The editor shows the fallback.
- Identical windows split their share equally. A shorter window contained
  within a longer one takes over by its midpoint, then hands back. Muted
  cards and cards excluded by solo take no share. The bands on the timeline
  show the crossfade, separate from card level, pan and edge fades.

### Play the tiles or route a running phrase

**Live playing** — Drag **LIVE TILES** from INPUTS. Play the sample bank
or launch tiles during playback. Patch each TILES window in F9. This uses
the ordinary live tile mix. Individual tile overrides and the separate FM
and tracker buses keep their own routes. An unpatched window leaves the
normal bus alone. Once patched, the timeline takes that mix during playback,
including silent gaps. Stopping returns it to the Live Tile Bus.

**Looping phrase** — Select an audio card. For an indefinite loop use
[LOOP EVENT](MOSAIC_LIVE_LOOPS.md#convert-an-existing-audio-card) and
**UNTIL STOP**. With the source selected, open **INPUTS** and drag
**FROM CARD**. Duplicate that routing card, overlap the copies and give
them different boards in F9. Start playback at or before the loop launch.
An ordinary timeline audio card works too, for as long as it plays.

The windows share one running player after its level and pan. A patched
window takes over the source's ordinary output, so gaps are silent and
the dry phrase does not play twice. Its phase continues through the gap.
Use the arrows in the editor to choose a different source. A deleted source
stays silent. Copy the phrase and its windows together to another canvas
to preserve the connection. A routing card cannot feed another routing card.

Hardware cards contain no recording. A missing channel or an offline
render contributes no live hardware sound. To keep a performance, use
**REC FILE** with the final output selected. Existing arrangements keep
their previous save format until they use an internal input or new routing
setting. Reopen those new projects in a build with timeline routing.

## Fast pitch edits and card grid

With cards selected, **Ctrl+Shift+wheel** over the arrangement transposes every
note by one semitone per wheel step. A default card starts at C4. Different
notes and chords keep their intervals; reaching MIDI 0 or 127 limits the whole
selection together. Video cues are ignored. Ctrl+Z/redo restores the edit.

**GRID** sits beside **SPACE** (the auto-spacing toggle). Left-click enables
or disables the grid; right-click opens its unit and division settings. Choose
seconds, beats, or bars of four beats, divided by 1, 2, 3, 4, 6, 8, 12, 16, 24,
32, 48, or 64. Beat/bar divisions follow the master tempo. Apply saves the choice;
Escape or Cancel discards the dialog changes.

Hold **Alt** while moving, copying, placing, or resizing cards to snap to the
enabled grid. Ordinary dragging remains free. With GRID off, Alt retains the
existing card-to-card snapping (and matching lengths for group edge resizing).
Group movement snaps the earliest start and preserves all relative offsets.
G/S previews use the same grid. Enabled grid lines are visible beneath the cards
at native window resolution and update immediately when settings or tempo change.
Grid lines thin out when zoomed out, while
snapping retains the chosen division.

With **GRID on**, clicking the time ruler or middle-clicking the canvas places
the playhead on the nearest grid line. Playback remains continuous. Hold **Alt**
while adjusting a time-selection handle to snap that edge, or **Shift+Alt-drag**
the ruler to snap both ends of a new range. Alt can be pressed or released during
the gesture; the preview updates immediately. With GRID off, range edges and
playhead placement remain free.

Grid preferences save separately for each Gallery canvas and do not affect
audio processing. Old projects open with GRID off. Projects with saved custom
grid preferences use Mosaic formats 22/23 and require this build or newer.

![Mosaic grid settings in the native renderer](screenshots/mosaic-grid.png)

## Multiple canvases

**GALLERY / Ctrl+G** opens up to 16 named canvases in one project. Turn pages
manually with an adjustable crossfade and destination entry at Start, Resume or a
stored marker. **Ctrl+Page Up / Ctrl+Page Down** visits adjacent canvases. Each
keeps its own cards, loops, envelope, markers and undo history; sound banks and
effects are shared. IMPORT adds a canvas from an existing TSR; EXPORT creates a
portable single-canvas bundle. Legacy projects saved with the new build remain
importable. See [Mosaic Gallery](MOSAIC_GALLERY.md).

## Time display

Click **TIME M:SS / TIME SEC**, beside **FX CANVAS**, to switch the ruler,
playhead readout and hovered card start between minutes:seconds and total
seconds. The ruler retains fractional seconds near the beginning. The choice
is saved with the project and shared across Gallery canvases; it changes only
labels, so playback, card positions, zoom and marker/loop values stay put.
Duration and time-entry fields remain explicitly labeled in seconds. Older
projects open in the current minutes:seconds mode. Saves made in seconds mode
require this build or newer; switching back to M:SS omits the new view field.

## Playing and arranging

Open **MOSAIC** in the main toolbar, or press **grave** (the backtick
key). The same shortcut returns to the main canvas or finishes editing an event;
**Ctrl+M** remains available. From Sister, the shortcut brings Mosaic forward,
even when it was already open behind Sister. From FM, it visits Mosaic and returns
to the same FM patch on the next press. **Shift+grave** opens FM directly from
Mosaic; pressing it again returns to Mosaic. **Tab** continues to visit Sister
without changing the open event, and **Escape** in Sister restores the main
application window. Escape from an event editor still returns to Mosaic.
**Ctrl+Shift+P** also reaches the Portal from these workspaces. Destination dialogs
retain keyboard focus until resolved.

The browser separates reusable sources from placed cards:

| Filter | Contents | Double-click opens |
| --- | --- | --- |
| **Audio** | Original tiles in all Sample banks, including imported recordings and FM banks | The real original bank and tile in Canvas |
| **Patterns** | Reusable TrackSister source patterns | The source pattern editor |
| **Loops** | Independent live/recorded loop cards | That loop's own editor |
| **Events** | Regular placed cards, including repeating audio, pattern instances and video | That card's own editor |

Audio and Patterns form the source library; Loops and Events show placed objects.
Each filter has its own pages and remembers its browsing position. Audio retains
original slot numbers and empty slots. Importing 75 files occupies five Audio
pages: dragging, copying, scaling, fading or panning those cards does not add Audio
pages or make extra original files. A regular card's repeat setting does not move
it into Loops. Recorded live loops appear in Loops; ordinary recording cards
appear in Events. An explicit **Create Tile** action can add reusable Audio.

Browsing does not switch the active Sample bank, change routing or clone PCM.
Selecting a timeline card keeps the chosen filter. Normal **CANVAS** navigation
returns to the original Sample bank. **BANK 01**, **BANK 02**, etc. refer only to
Audio; the arrows never continue into placed-card pages.

Drop one or more local WAV, FLAC, MP3, or Ogg Vorbis files onto the Mosaic
timeline from Explorer, a Linux file manager, or a browser that drags local
file paths. The files decode in the background. The cards appear side by side
at the drop time, in the order supplied by the browser, and are selected as a
group. Each imported sound also fills a free Sample tile in Canvas, adding
Sample pages as needed. Double-click it in Mosaic's **Audio** browser to open
that tile for editing. Double-click the card to edit the placed audio and use
**Update All** to apply the edit to matching tiles and cards sharing that source.
Hold **Alt** to use an enabled grid. On native Wayland, cards start at the
playhead at the left of the view. **Ctrl+Z** removes the placement and keeps
the reusable tiles. **Esc** cancels both while the files are loading.

Drag an occupied entry onto the canvas. Placed entries copy that exact card,
including duration, notes, fades and pan, while sharing immutable audio. Click an
entry to select it and clear the timeline selection; dragging previews a ghost.
**A** auditions the selected source without adding a card or moving the playhead;
press **A** again to stop. A selected timeline instance's notes and settings take
priority over its source highlight. Shift/Ctrl clicks still build source groups.

**Right-click Audio** to select all matching placed instances, retaining a matching
primary; right-click a Loops/Events entry selects that particular card.
**Double-click Audio** edits the original. **Double-click Loops/Events** edits the
individual placed object: audio editors say **CARD/LOOP … COPY** and the **BACK**
button returns to Mosaic. Existing update-instance, update-all and Create Tile
choices still control how audio edits are applied. Pattern instances retain their
own update choices. Names help identify entries; IDs remain visible and hovering
shows the name/source in the info area.

Older projects still load. Saved Audio/Pattern positions from the previous browser
are accepted; old appended event-version pages open the separate Events filter.

| Action | Gesture |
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
| Select / move an event | Click / drag its body |
| Extend the event's playback window | Drag its top edge earlier or bottom edge later |
| Change visual width | Drag its right edge |
| Shape selected fades | Drag IN down or OUT up; Alt starts at zero and matches |
| Pan selected cards | Drag a pan diamond left/right; Alt starts at center and matches |
| Align starts, ends or midpoints | Hold Alt while moving or extending |
| Edit the event | Double-click |
| Box-select a group | Left-drag on empty canvas; Shift adds to the selection |
| Move a selected card or group | Drag a selected body, or press G and move the mouse |
| Confirm / cancel G grab | Left click or Enter / Escape or right click |
| Scale selected card durations | S, then move the mouse; T top / B bottom / C center |
| Confirm / cancel S scale | Left click or Enter / Escape or right click |
| Copy an event or selected group | Hold Shift when starting a drag on a tile |
| Cancel a move / copy drag | Escape |
| Add a timeline marker at the playhead | Alt+M |
| Mute / unmute selected events | M |
| Solo / unsolo selected events | Alt+S |
| Mute / solo every instance sharing the selected sources | Shift+M / Alt+Shift+S |
| Clear every solo, including offscreen events | CLEAR SOLO in footer |
| Set selection level, pan and fades | LEVEL / PAN / IN / OUT in footer |
| Global tape speed, 0.5×–2× | SPEED slider above canvas |
| Reset a mix or speed control | Right-click or double-click |
| Copy / paste at the playhead | Ctrl+C / Ctrl+V |
| Delete | Delete |
| Undo / redo arrangement edits | Ctrl+Z / Ctrl+Shift+Z or Ctrl+Y |
| Play / pause | Space or PLAY/PAUSE |
| Stop Mosaic at the current position | STOP |
| Suspend the whole audio engine and return to start | Shift+Backspace (Mosaic, FX Canvas, or routing matrix; no text editor or modal active) |
| Stop and rewind Mosaic only | Double-click STOP |
| Select a time range | Shift-drag the vertical ruler in either direction |
| Adjust / clear the time range | Drag either ruler handle / right-click the highlighted range |
| Set range from selected cards | Shift+L |
| Toggle range or whole-arrangement looping | L or REPEAT |
| Enter exact start/end times | Double-click the ruler |
| Seek | Middle-click the canvas or click the time ruler |
| Scroll with playback | F or FOLLOW |
| Center the view on the playhead | H (does not seek) |
| Move the view earlier / later, with overlap | Page Up / Page Down |
| Pan the view freely | Middle-button drag; a click still seeks on release |
| Return to the beginning | Home |
| Scroll through time | Mouse wheel |
| Scroll horizontally | Shift+wheel |
| Zoom around the pointer | Ctrl+wheel |
| Fit the arrangement | Shift+Z or FIT ALL |
| Save / recall a view | Click one of the five numbered buttons beneath Sources |
| Replace / clear a saved view | Shift-click / middle-click its button |
| Record the final output | REC FILE or Ctrl+Shift+F |

The **first selected card is the primary**: its border uses the selection color
(red by default). Other selected cards use a lighter shade. Shift-click adds a
card; Shift-clicking an already selected card removes it. Removing the primary
promotes the earliest remaining selection. Clicking or dragging a selected member
keeps the primary; clicking an unselected card without Shift starts a new selection.
Dragging an empty area draws a selection box. Hold Shift to add to the existing
selection while retaining its primary. After selecting one card or a group, press
**G** to grab it from the current mouse position without holding a mouse button
or the G key. The selected cards follow the mouse until confirmed or cancelled.
Left click or Enter confirms; Escape or right click cancels. Alt snaps the
preview using the same alignment rules as ordinary dragging. The preview leaves
playback and the document unchanged until confirmation, which makes one undo
step. Cancellation, focus loss and leaving Mosaic discard the preview. When
AUDIO KEYS or looper QWERTY is enabled, G keeps its note-key role; return to
editing shortcuts to grab cards.

**S** starts a duration-scale preview for one card or a selection, including cards
too small to resize with the mouse. Release S, then move the mouse vertically.
Each selected card receives the same duration change around its own anchor:

| Key after S | Fixed point on each card | Mouse direction to grow |
| --- | --- | --- |
| **T** (default) | Top / start | Down |
| **B** | Bottom / end | Up |
| **C** | Center | Down; both edges move apart |

Switch T/B/C during the preview without accumulating changes. Bottom and center
growth stop independently when each card reaches the canvas's time-zero boundary;
other cards can continue growing. Left-click or Enter commits one Undo step;
Escape, right-click, focus loss or leaving Mosaic cancels. Existing source audio,
notes, pitch, mix and playing voices are retained. AUTO-SPACE can move the group
horizontally as a unit to accommodate the new durations. Audio Keys and looper
QWERTY keep their note-key role when enabled.

Short cyan bars near each card's top and bottom mark its duration resize grips.
Hover highlights the active grip; dragging it uses the ordinary edge resize.
At very small zoom levels, use S. Solo is **Alt+S**; **Alt+Shift+S** solos all
instances of the selected sources. T outside a scale preview still performs Tidy.

At overview zoom, cards retain a small visible mark and an eight-logical-pixel
minimum pick target. A visible card wins over a neighbouring card's pick padding;
nearby tiny cards are picked by distance. Short or narrow cards are move targets
throughout. Zoom in to expose distinct duration and width resize edges.

Cards adapt to their visible size. The smallest remain solid source-colored
bars. Intermediate cards use a subtle source tint, a single shortened name and
a waveform when space permits; larger cards restore notes and playback state.
Names use a bright text color and reduced margins in compact cards. Fade, pan
and resize grips appear on selected or hovered cards, keeping dense overviews
clear while retaining the existing hit targets and G/S gestures.

Hover outlines the card under the pointer without selecting it. The two lines
above the transport show its complete card name, event number, start time,
duration and mute/solo/loop state. With no card or source under the pointer,
the spare row shows the primary selection's full name, preserving operation
warnings and Gallery status above it. Handle and staged-transform hints take
priority. Hover is refreshed after view scrolling and cleared when the
pointer leaves the window or a modal editor covers the canvas. Long-project
ruler labels use minutes and seconds, for example **08:20** instead of **0500**.

![A dense 24-minute overview with compact names and hover details](screenshots/mosaic-performance/overview-cards.png)

![Compact cards reveal waveform detail at an intermediate zoom](screenshots/mosaic-performance/compact-cards.png)

![G moves the selection together, with original positions outlined](images/mosaic-grab.png)

Shift-dragging a card still copies the group; the primary's copy becomes primary.
Rapid Shift-clicks and repeated Shift-drags stay in selection/copy mode; only an
unmodified double-click opens the event editor. Copies remain selected for the
next drag. If the whole group would exceed the 1,024-card arrangement limit, nothing
is copied or moved: the status line shows the required and available free slots.
Audition, Copy and single-card reference values use the primary.

**Left/Right** nudges the whole selection horizontally by one layout unit;
**Shift+Left/Right** uses ten. These are independent of zoom and support key repeat.
Relative positions stay fixed, and the group stops at the left edge. AUTO-SPACE
applies as it does for other group moves.

**Alt+Up/Down** aligns every selected start/end to the primary's start/end, keeping
card durations. With fewer than two cards, a **SELECT MORE THAN ONE CARD** dialog
appears and no edit is made. Enter, Escape, Space or OK dismisses it.
**Alt+Left/Right** aligns every selected start/end to the current playhead, including
a single card. If any new start would be before zero or beyond 24 hours, nothing
moves. With AUTO-SPACE on, secondary cards can move horizontally to avoid collisions;
the primary and unselected cards stay in place. Each nudge/alignment is undoable.

In **Sources**, click the first source, then Shift-click more in the desired order.
Drag any selected source into the canvas: the row starts at the drop position,
with all tops aligned, ordered left to right by source selection. All new cards
are selected, and the first source becomes primary. AUTO-SPACE shifts the row
horizontally if needed. The whole drop is one undo step; insufficient room adds
nothing. Source selection is then cleared, so **Ctrl+R** works on the new canvas
selection. Ctrl-click remains available for selecting sources for Scatter.
Identical sounds in different source cards remain separately selectable.

Time-range and Scatter number fields show a **blinking cursor** while editing.

![Primary and secondary Mosaic selection](screenshots/mosaic-performance/primary-selection.png)

Navigation changes the view while playback and card selection continue. **Shift+Z**
fits the whole arrangement, framing the cards' horizontal bounds instead of empty
space before them; **Z** fits the selection and returns on the next press.
Dragging selected cards into either horizontal canvas edge scrolls the view while
you hold there. Scrolling speeds up nearer the edge and works for Shift-drag copies.
The group keeps its spacing; the entire drag remains one undo step. Release stops
scrolling, and Escape cancels the move. The left edge stops at the layout origin.
**Ctrl+S** and the header **SAVE** button show the save browser or overwrite dialog
over Mosaic. Saving or cancelling keeps the workspace, zoom, scroll and selection.
**H** centers the playhead in the view. **Page Up/Down** move by about 90% of a
screen, leaving some overlap for orientation. Holding a page key repeats the move.
Fit, page navigation, panning, and recalling a saved view turn FOLLOW off so the
view stays where you put it; **F** resumes following. A middle press only seeks
when released without dragging. Escape or loss of window focus cancels the press.

### Timeline markers

The bottom row has 16 numbered timeline cues. **Alt+M** stores the exact
current playhead in the next empty slot, whether playing or stopped. Holding Alt+M
adds only once. A full row reports that all slots are used and never overwrites.
Click a stored number to jump immediately, preserving play/pause and the current
view/FOLLOW setting. An empty number does nothing; **Shift-click** captures or
replaces that particular slot at the playhead.

Numbered flags mark visible cue positions on the ruler. Click a flag to jump;
drag it to move the cue without seeking. Release commits one undo step; Escape
or loss of focus cancels. Shift-drag still belongs to the loop-range selection.
Overlapping flags can always be addressed individually through the bottom row.

**Right-click** a number or flag to edit its optional name (31 printable ASCII
characters), exact time in seconds, or delete it. **AT PLAYHEAD** fills the time
field. Tab switches fields, Ctrl+A clears the field, Enter applies, and Escape
cancels. Edits, creation, and deletion support arrangement Undo/Redo. Jumps do not
create undo steps or change the saved project. Markers store absolute seconds;
card edits and global tape speed changes do not move them. Loop/repeat rules
continue to apply after a jump. They do not store mute/solo snapshots.

**LOOP**, beside VIEWS, repeats the triggered marker through the next marker in
chronological order. Slot numbers stay fixed even when cues are moved. Equal-time
markers share the same following boundary; the last cue uses the arrangement end.
A cue with no later endpoint has no loop. Enabling LOOP midway through a phrase
uses the nearest marker at or before the playhead, without seeking. Click another
number or trigger its MIDI mapping to switch phrases immediately.

Switch LOOP off, or press **L** / the top **REPEAT** button while cue looping, to
continue from the current position. Playback crosses the next marker normally:
there is no rewind, restart, voice reset, or restored old repeat range. Cue looping
and manual-range Repeat are exclusive. A normal seek/Stop clears the active cue;
editing a manual time range exits cue-loop mode. Loop mode and the active cue are
live transport state and reset on project load; the marker positions remain saved.

For MIDI, press **Ctrl+Shift+M**, click a numbered slot, and press a MIDI key or CC
button. Repeat for any of the sixteen slots; LOOP can also learn a button. Leave
Learn with Ctrl+Shift+M. Mappings use the existing config save and remain active
from other workspaces. Note releases and zero-velocity note-ons never stop or
retrigger a cue. An empty mapped slot does nothing. MIDI recall preserves the
playing/paused state, just like a mouse click. Click a mapped control in Learn to
remove its mapping. Each source is assigned to one target, as with other MIDI Learn
controls; there is no default note range that takes over your keyboard.

**VIEWS** opens the original five saved canvas views. Click an empty slot to save,
click a filled slot to recall, Shift-click to replace, or middle-click to clear.
Escape or a click outside closes the panel. Views preserve horizontal and time
scroll positions and both zoom levels; they never seek. Existing saved views
remain intact and, as before, sit outside arrangement Undo/Redo.

Markers and views save with the project. Mosaic format 14 adds markers; older
projects open with empty marker slots and retain their views and arrangement.
Projects saved by this version require a marker-capable build to reopen.

![Timeline marker row at 1280 by 800](screenshots/mosaic-performance/timeline-markers.png)

**Resize selected cards together:** grab the top or bottom edge of any selected
card. Normal dragging adds or subtracts the same duration from every selected
card, preserving their length differences. The bottom edge keeps each start
fixed; the top edge keeps each end fixed. The entire group stops at the first
card's minimum duration, maximum duration, or timeline-start limit.

Hold **Alt** during a group resize to make every selected card match the grabbed
card's current length. That grabbed card is the parent for this gesture, even
when another card was selected first. Alt can be pressed or released while the
pointer stays still: releasing it returns to relative length changes calculated
from the opening geometry. On top-edge drags, the shared length is bounded so no
card starts before zero. The status line shows the duration change or matched
length in seconds.

Each completed group resize is one Undo step. Escape restores the opening
geometry and keeps the group selected; focus loss or a dialog ends the gesture.
Shift-drag still copies the group, including when it starts on an edge. Fade and
pan handles retain and edit the selected audio group; see the group-handle controls
below. AUTO-SPACE shifts the group together
against outside cards, preserving its horizontal spacing. Audio and pattern
cards use the same operation; loop/one-shot behavior, source material, mix and
routing settings are retained. Bottom-edge edits preserve running playheads.

![Alt-drag matching three selected card lengths](screenshots/mosaic-performance/group-resize.png)

New arrangements start with **AUTO-SPACE off**, allowing cards to overlap visually.
**Alt-click** cycles through cards at the pointer and brings the selected one forward.
Older projects retain automatic spacing; the preference is stored with the arrangement.
Enabling AUTO-SPACE asks for confirmation before separating cards horizontally.
Start times and durations are preserved, and one Undo restores the layout and preference.
**T** tidies only the selection without enabling ongoing spacing. With AUTO-SPACE on,
a small invisible gutter separates intersecting cards. Group moves preserve relative
times and positions, shifting the whole group sideways when necessary. Shift-dragging a
tile duplicates the selection, keeping its relative timing, spacing and playback
settings. The originals stay in place. A click without movement creates no copies;
one Undo removes the copied group. If there is not enough capacity for the whole
group, nothing is copied. Hold Alt **after starting** a drag for optional time alignment
during a move or single-card resize. A dashed waveform
ghost marks the original position while moving. Events may meet exactly end to end. There are no tracks,
beats or mandatory snapping. Click an unselected event to return to a single
selection. Selected tiles and Sources previews use the bright red highlight color by default. Muted events and events excluded by
solo are dim; MUTE/SOLO appears on the relevant cards, and excluded cards say
SOLO OUT (EXCL on narrow cards). CLEAR SOLO stays visible in the footer whenever any event is soloed,
including events outside the viewport. Shift+M / Alt+Shift+S target all cards using
the selected cards' shared audio sources, including offscreen cards. A separately
edited source is independent. Each action is one undo step. Multiple events may be
soloed together. Mute takes precedence over solo. These switches use a short
fade, and all voice clocks continue while inaudible, so unmuting resumes their
current phases. Delete applies to the selection; copy/paste uses the last
clicked event. FOLLOW keeps the playhead in view while playing and suspends
scrolling during a drag.

Each event supports one to five notes. A C5 voice traverses the source twice as
fast as C4; C3 takes twice as long. Every voice keeps its own phase. Extending
a looping event increases its available repetitions without restarting its
voices or changing their pitch. The waveform drawing shows source repetitions
at the C4 reference rate; chord voices can cross those visual divisions at
different times. Event and source waveforms render at the window's actual pixel
resolution, with antialiased edges, while the surrounding pixel UI stays familiar.
The brighter body shows typical energy and the outer envelope preserves peaks.
Waveform detail follows fixed sample intervals attached to the event. Scrolling
moves each complete tile—waveform, labels, borders and repeat dividers—together
in single physical-pixel steps. The tile keeps its height and waveform shape;
header and footer spacing stays attached as it crosses the canvas edges.
Tiles that meet end to end share the same drawn boundary. The time ruler and its
labels scroll with the grid, keeping their alignment with the tiles.
Overview drawing reuses cached 2,048-bin peak/RMS envelopes; close zoom reads
actual sample ranges instead of enlarging those bins. Source thumbnails cache
extrema at their displayed width. None of this analysis runs in the audio callback.

## Array sources

Click a source in the sidebar (Shift-click to choose several), then right-click
empty canvas space and choose **Array Sources...**. The dialog offers:

- **Count + Grid:** choose a copy count, a grid unit/division and how many grid
  steps to leave between starts. The first card starts exactly at the playhead
  position captured when the dialog opens. Playback can continue while setting
  up the array without moving its insertion point. A time selection is not required.
- **Fill Range:** Shift-drag the ruler to select a time range first. Place copies
  at the chosen grid spacing, from the first grid line at or after the range
  start up to, but excluding, its end.
- **Fit Count:** distribute an exact number of copies evenly across the selected
  range. For example, ten copies in a one-second selection start 0.1 seconds
  apart. Spacing is calculated from the range and count, independently of GRID.

Type counts and grid-step distances or adjust them with the mouse wheel. Ctrl+A
replaces a field, Tab moves between editable fields, Enter creates the array,
Escape cancels. The dialog shows the calculated spacing and total card count.
For several sources, Count means copies of the entire ordered source row.

Grid choices initially match the canvas grid; changing them in this dialog only
changes array spacing. Seconds, beats and bars use full snap precision even when
zoom hides some grid lines. Beat/bar spacing follows the master tempo at insertion;
changing tempo later does not move the cards. The original right-click sets the
horizontal position. With **SPACE off**, overlaps are allowed. With **SPACE on**,
cards move sideways to clear existing cards and earlier copies, preserving their
start times. Each card keeps its full source length, loop region, notes, fades
and mix settings, so the final copy can extend past the range's end.

The time selection stays unchanged. All new cards are selected, and the whole
array is one undo step. Insufficient capacity adds nothing and reports the
needed/free card counts; reduce the count, widen spacing, or shorten the range.

## Copy a passage between Gallery canvases

Select the cards to copy, then press **Ctrl+C** or choose **Copy Cards** from the
right-click menu. Empty-space right-click also offers **Add Video**; right-clicking
a video card still opens its settings. Switch to another Gallery canvas, set its playhead, and press
**Ctrl+V** or choose **Paste Cards**. The earliest copied start lands at the playhead;
timing offsets, gaps and horizontal spacing stay intact. Auto-space moves the
whole group sideways when needed. The pasted cards are selected, ready for **G**.

Audio, captured tracker scores and their instruments, video references, notes,
fades, names, colors, levels, pan and source routing are retained. Connected FX
remain the same shared project processors. The clipboard owns a snapshot, so
editing or deleting the original cards/canvas does not break a later paste.
A group paste is one undo step; insufficient card capacity rejects the whole group.
New/Open Project clears the clipboard. Copy works on complete selected cards;
it does not cut cards at the time-range boundaries.

## Loop a passage

**Shift-drag the vertical time ruler** to select a passage. Drag either end handle
to refine it; hold **Alt** with GRID enabled to snap the dragged edge. The opposite
edge stays fixed. **Shift+Alt-drag** snaps both ends of a new selection. Each gesture
is one undo step. The status line shows start, end and duration in seconds. Card selection
is independent. **Shift+L** sets the range to the earliest start and latest end of
selected cards, including gaps between them. Enabling **L** or **REPEAT** with cards
selected also sets that range automatically, from the earliest start to the latest
end. With no cards selected, it uses the existing time range or whole arrangement.
Turning Repeat off retains the range; marker cue looping keeps its existing priority.
Selecting a range does not start playback or enable Repeat; **Space** plays/pauses.

**Double-click the ruler** to enter exact start/end times in seconds. Tab switches
fields, Ctrl+A clears the current field for replacement, Enter applies, and Escape
cancels. A range must be at least 0.001 seconds long, within 0–1,000,000 seconds.
The dialog also shows its duration. Drag previews do not affect playback until
release; Escape or loss of window focus cancels a drag. FOLLOW pauses during dragging.

**Right-click the highlighted ruler range** to clear it. With no cards selected,
enabling Repeat then uses the whole arrangement again. Toggling Repeat off keeps the range for later. Range edits,
clearing and Repeat changes support Ctrl+Z/Ctrl+Y. The range and Repeat setting save
with the project; earlier project formats open with no time range.

With range Repeat on, playback stays within that range, including any selected
silence after the last card. Starting outside it begins at the range start.
Crossing cards resume at the correct elapsed source position on each wrap, with
short audio smoothing on the Mosaic bus and custom routes. The volume envelope
keeps its position relative to the entire arrangement; it is not stretched to the
loop selection. STOP/Escape still stop and rewind to zero without clearing the range.

![Mosaic time range](screenshots/mosaic-performance/loop-range.png)

## Arrangement volume envelope

![Mosaic volume lane](images/mosaic-volume.png)

The narrow lane at the right follows the arrangement timeline vertically.
Click its small **− / +** box at the far right, or press **Shift+V**, to hide/show
the editor. Hiding expands the usable canvas; the saved curve keeps playing.
Card positions and zoom stay in place. **SAVE CONFIG** remembers visibility.

![Volume editor hidden, with a card in the expanded canvas](screenshots/mosaic-performance/volume-expanded.png)

**Left-click and drag** to draw volume: left is silence, right is full level.
The curve has its own border, with every tool button outside it. Small square
handles mark the start and end when visible; drag sideways at either endpoint
to set its exact level. **FIT ALL** reveals both endpoints. The lane fits the
same visible time range into its smaller drawing area and has its own time
guides and playhead marker, keeping the curve clear of the buttons.
The envelope is multiplied with event levels and fades before Mosaic enters its
normal effects/recording route. Live curve changes receive a short gain slew. Independent loop cards bypass
the curve by default; **LOOPS > ADVANCED > MOSAIC ENVELOPE** switches all loop
players between **BYPASS** and **FOLLOW** with a smooth transition. Follow uses
the main playhead position, including a held level while the timeline is paused.
Seeks, repeats and curve edits are smoothed without resetting loop phases.
The choice is saved in the project and applies to custom card routes too.

The curve is stored from 0–100% of the entire arrangement. Moving or resizing
its last event stretches or shrinks the envelope with the new total duration.
Scrolling and zooming only change the view. Follow temporarily pauses while
painting so the timeline does not move under the stroke.

| Control | Action |
| --- | --- |
| R, top left | Reset to full level |
| S, top right | Smooth the curve, keeping its endpoints |
| Top arrow | Make the beginning match the end |
| V, bottom right | Make the end match the beginning |
| /, bottom left | Draw a straight ramp between the endpoint levels |

**REPEAT** links the endpoint levels. Enabling it initially matches the end to
the beginning; drawing either endpoint then moves both. This prevents a gain
jump caused by the envelope at wraparound. Audio content still needs its normal
loop fades/crossfades. With Repeat on, a straight ramp between the equal endpoints
is flat; turn Repeat off to draw an unequal start-to-end ramp.
The status message explains when Repeat already links the endpoints or a ramp
is flat because the endpoint levels are equal.

Each stroke or tool action is one undo step. **Escape** cancels a stroke, and
Ctrl+Z / Ctrl+Y undo and redo it. The curve was introduced in Mosaic format 4; current saves use format 12; older
arrangements open with a flat, full-level envelope. Failed loads leave the current
arrangement intact.

## EQ and coordinated transport

Double-click a card and use **EQ** beside the waveform display control. Its curve
and pre-EQ audio remain editable through save/load. Returning to Mosaic uses the
usual Update Instance / Update All / Create Tile decision. See [Canvas EQ](CANVAS_EQ.md).

[Performance Transport](PERFORMANCE_TRANSPORT.md), opened from CFG or
F11 or Ctrl+Shift+Space, groups ARP, SisterTracker and Mosaic under Shift+Space. Ordinary
Space remains local. This shares start/stop without changing tempo or tape speed.

## Performance controls

Each card has two small fade handles near its right edge: **IN** starts at the top,
**OUT** at the bottom. Drag IN downward to lengthen the fade-in, or OUT upward to
lengthen the fade-out. The diagonal line and darkened wedge show the linear gain
envelope immediately; more shading means more attenuation at that point in time.
The handles stop where the two fades meet. The status bar shows the fade in seconds.
Right-click or double-click a handle to remove that fade; Escape cancels a drag.
Each drag edits the selected audio group from its opening fade values and is one
Undo step. Alt starts the chosen end at zero and matches its value across the
selection. Handles appear when the card
is large enough to grab; zoom in on small cards. The shaded envelope remains visible
when zoomed out, and existing footer edits update it too.

![Card fade handles and shaded envelopes](screenshots/mosaic-performance/fade-handles.png)

Cards also show a **pan line** and a faint dotted **center reference** through the
waveform. Drag the small diamond just below the card's name/notes left or right to
balance the selected audio cards from their opening pan values. Alt starts at
center and matches the values. The lines follow the settings, with a center snap and
**CENTER**, **L %** or **R %** feedback in the status bar. Right-click or double-click
the diamond centers it; Escape restores the opening value. A drag is one undo step
and keeps live playback running. The rest of the waveform remains available for
moving the card, and fade handles retain priority where controls meet. Zoom in if
the card is too small for the pan grip. Footer PAN edits update the lines too.

![Pan lines, center references and fade handles](screenshots/mosaic-performance/pan-lines.png)

Select an event, then use **LEVEL**, **PAN**, **IN** and **OUT** in the footer.
A selected group receives the same adjustment in one undoable gesture. These controls
shape the event's playback without changing its source audio or restarting its voices.
LEVEL runs from silence to +6 dB (center = 0 dB). PAN is a stereo balance: center
preserves both original channels, and moving to either side attenuates the opposite
channel without summing it into the other. Mono samples can also be positioned this way.
IN and OUT set linear fade times in arrangement seconds, from zero to the selected
event's duration. For a group, each fade is capped at that member's duration. Fades
that overlap after editing or shortening a tile scale proportionally to fit its length.

**SPEED** above the canvas is global tape speed: left = **0.5× / one octave down**,
center = **1× / C4 reference**, right = **2× / one octave up**. Movement is continuous
and smoothed; the playhead, starts, durations, fades and every note's source phase
advance together. Chord intervals and relative event placement stay intact. It affects
Mosaic before the shared effects, so pedalboard delays and reverbs retain their own
settings. A stopped arrangement uses the selected rate when playback starts.

Drag a control, or wheel over it for increments. Speed wheel steps are one semitone;
LEVEL steps are 1 dB, PAN steps are 5%, and fade steps are 0.1 second. **Shift+wheel**
uses one-tenth steps. **Right-click or double-click** resets to unity level, center pan,
zero fade or 1× speed. **Escape during a drag** restores its initial setting; Undo/Redo
also includes these controls. The saved project includes level, pan, fades and speed;
older projects start with center pan, zero fades and 1× speed. Projects saved with
these controls use Mosaic format 3 and need this version or newer to reopen.

## Mosaic colors

**CFG → PALETTE** has a compact **MOSAIC** swatch strip: **HILITE** and **1–5**.
Click one, then use the existing RGB sliders or Tapehead eyedropper to change it.
PgUp/PgDn cycles through the main colors and these six Mosaic entries. The five
source colors consistently color waveforms and tile borders; the highlight color
is separate and defaults to bright red. **Save Shared** keeps all six colors in
`palette.pal`; **Cancel** restores the palette from before editing. Older palettes
that omit these keys use the default Mosaic colors.

![Mosaic colors in the palette editor](images/mosaic-palette.png)

## Editing one event

Double-click opens the familiar main editor for that event. Click the onscreen
keyboard to add/remove persistent chord notes, up to five. One note remains
selected. The **EVENT LOOP / EVENT ONCE** button above the keyboard sets playback
mode. Existing loop handles choose the source region, direction and crossfade.
If no loop is defined, selection or the whole source supplies the region.

A one-shot voice ends after one traversal or at the event's bottom, whichever
comes first. A longer one-shot rectangle therefore reserves time without
retriggering the sound. Each note can finish at a different time.

**MOSAIC** returns to the arrangement. Event voices keep playing while the main
editor, CDP Portal or Sister window is open. Sample editing uses the event's
own document. Copies share source audio; on leaving, choose whether the edited
sound belongs to this instance, all instances using that source, or a new card.
Already-playing QWERTY/MIDI notes, HOLD chords and launched layers also survive
opening and leaving an editor, whether the card matches the selected tile or
uses another sound. They retain their original source while you edit and still
respond to their usual release/stop controls.
Make as many drawing or processing edits as you like, including Warp, Smear
and CDP. The working waveform stays in this event's editor. The destination
prompt appears **once when returning to Mosaic**, only if its audio has changed:

- **CREATE TILE** (Enter or N) keeps the original event and places a new event
  beside it with all the accumulated audio edits. It also places a reusable snapshot
  into a free regular Sample-bank tile, adding a bank if needed. The arrangement
  scrolls to reveal the new event and Sources highlights its bank tile; the status
  names the bank and slot. The main editor's previous selection stays intact.
- **UPDATE INSTANCE** (U) replaces this card's audio without adding another card.
  It creates a reusable source in a free regular Sample-bank tile, adding a bank
  if needed. Other cards and the original source retain their sound.
- **UPDATE ALL** (A) replaces every card using the same source and updates its
  matching Sample-bank tiles in place, across all bank pages. The dialog shows
  the number of affected cards. Notes, timing, loop mode, tuning, level, pan and
  fades stay individual; source regions scale proportionally if the new audio
  length changes. The edited card takes its working region/tuning. Custom names
  on other cards remain intact. A legacy source without a regular bank tile gets
  one. A locked matching bank tile prevents the update before anything changes.
- **CANCEL EDIT** (C) discards the pending audio result and returns to Mosaic.
  The card keeps its published sound; no card or Sample-bank tile is created.
  Immediate per-event changes already applied, such as chord notes, remain.
  This also cancels a save/open/quit action that was waiting on the decision.
- **KEEP EDITING** (Escape) closes the question and retains all working edits.

CREATE TILE and UPDATE INSTANCE use free bank slots. Arrangement Undo restores
the cards together; published Sample-bank sounds remain available, including
the source replaced by UPDATE ALL. Bank publication is not part of arrangement Undo.
If a new bank snapshot cannot be stored, the working edit stays open for another choice.

Undoing all audio edits removes the question. Opening an event and leaving it
unchanged never prompts. Loop/one-shot and chord switches remain immediate
per-event properties; audio-dependent bounds travel with the working audio.
Mosaic keeps playing its existing immutable sources while the working audio
can be auditioned in the editor. Originals and sibling events retain their
samples until a destination is chosen. Allocations and cleanup stay outside the
audio callback. Saving, opening a project or closing the main window waits for
this decision and then continues the requested action.

![Choosing the destination of an audio edit](images/mosaic-edit-choice.png)

Live distortion, reverb and other effects remain shared processors. In matrix
mode cards feed the **Mosaic bus**, which defaults to Main. **F9** opens the
[routing matrix](ROUTING_MATRIX.md) without stopping the arrangement. Patch the
bus into Sister or shared effects, or use the Mosaic filter to give individual
cards custom destinations. A custom card route replaces its bus feed. Mosaic
does not inherit the routing of the bank tile from which a card was created. Dry
sound needs its own connection. Sister source switches do not select matrix input.
MASTER FX gates Pedalboard/Fallout; it does not create a dry connection where
none exists. Settings, transitions and modulation are retained.

Legacy projects retain the older TILES/serial path until converted: with Sister
on, Mosaic belongs to TILES; with Sister off, it enters the ordinary shared path.
The retained source switches and serial order apply only to that legacy engine.

REC DRY stays upstream of live processing. REC OUT/REC FILE capture the matrix's
OUT 1/2 program, before the final hardware guard, rather than summing every
separate physical output/send. Audio already printed to Sister's tape keeps its
recorded processing.

Workspace switching and audition stop leave Mosaic playback running. The toolbar
MOSAIC button stays highlighted while it plays, and stopping an audition reports
**AUDITION STOPPED - MOSAIC CONTINUES**. Stop the arrangement with its STOP control
or Escape in Mosaic; unprocessed sound remains audible where a dry route is connected.

## CDP ownership

An event render remembers its requesting event ID, project generation, source
revision and source audio snapshot. Closing the Portal or selecting another
event does not cancel that event's worker. Quick-apply returns to the requesting
event; ordinary previews stay available for explicit Apply. Reopening the Portal
shows the retained result and its event label. RELOAD takes a new snapshot of
the currently edited event after the running job finishes.

If the requesting event was edited, deleted or belongs to a previous project,
Apply retains the preview and reports the conflict. It cannot replace whichever
event happens to be on screen. Apply into the currently open event joins its
working edits and uses the same exit-time destination question. A result returning
to a parked event updates that owner directly. Publishing the exact worker input
on exit does not invalidate the job. Creating a new variation retains the original
event document for any job it already requested; incompatible results remain
available for review instead of overwriting another event.
The older Transform workbench must finish its worker before leaving the event.

## Recording and projects

The recording button beside REPEAT defaults to **REC DRY**. Right-click it while
idle to cycle **REC DRY → REC OUT → REC EXT**; the button identifies
the selected source. These choices are independent of REC BANK's source selector.

| Mode | Audio recorded into the new card | Start/stop behavior |
| --- | --- | --- |
| **REC DRY** | Live QWERTY/MIDI instrument: sample voices, selected-source chords, FM, and preview keyboard voices, before Prism, Sister tape, and global effects | Starts immediately; click STOP TILE to keep |
| **REC OUT** | Final stereo output, identical to REC FILE's OUT signal: all audible sources, Prism, Sister/FX, limiter, and OUT fader | Starts immediately; click STOP TILE to keep |
| **REC EXT** | Configured recording input device/channel, preserving its sample rate and mono/stereo format | Starts immediately; uses the independent Mosaic length/silence settings |

All three Mosaic modes start immediately and retain leading silence and gaps
between notes. DRY and OUT require no external input device and preserve stereo.
**LENGTH**, beneath the transport, is independent of `record_max_seconds` and
`capture_max_seconds`; those ordinary tile defaults remain 20 seconds.

![Independent Mosaic recording length](images/mosaic-length-control.png)

- Drag LENGTH from **10 seconds to 60 minutes**, then **INF** at the right end.
- Wheel changes by ten seconds; Shift-wheel changes by one second. Right-click
  restores INF. The selected length persists in `mosaic_record_seconds`.
- Finite lengths stop exactly at that many recorded frames, including silence,
  for repeatable cards. Length is locked during a take. STOP TILE still keeps a
  shorter take.
- **INF** is the default: no programmed duration cap. After **120 continuous
  seconds below −60 dBFS**, the take automatically stops and is kept. Either
  recorded channel reaching the threshold resets the full countdown. This also
  handles an unattended recording that starts in silence. The quiet tail is
  retained, allowing later trimming.
- INI `[Mosaic Recording]`: `mosaic_silence_seconds=120` (0 disables, maximum
  3600) and `mosaic_silence_db=-60` (−90..0). Lower the threshold for exceptionally
  quiet drones. The silence timer applies only to INF, preserving finite lengths.

Press Escape in the idle arrangement during a take to discard it. Active
gestures keep first claim on Escape. Stopping arrangement playback does not stop
recording. REC BANK retains its separate threshold/preroll/tail behavior, and
REC FILE remains the separate performance-file recorder.

Mosaic writes a float WAV (RF64 when needed) in `Captures/` from the start, using
a bounded two-second queue and a background writer. There is no whole-take
allocation or disk I/O in the audio callback. Disk/queue failure stops the take,
reports the interruption and preserves the contiguous recorded prefix when
possible. Finishing loads the sound into a card and independent Sample tile;
very long takes still need memory for those editable copies. If publication
fails, the WAV remains available. Cancel removes the discarded take's WAV;
normal application exit closes and retains an unfinished WAV for recovery.
Losing the EXT input device stops and keeps the recorded prefix.
The existing editable project WAV format still has its RIFF size limit; the
RF64 recording archive remains available even when a take is too large to save
as an editable project source.

An outlined recording card appears immediately in the canvas, with the source
name and elapsed time. It grows down the timeline and builds a live waveform as
audio arrives; silence remains visible as a flat line. **STOP TILE** and the card
border pulse red while recording, with the stop label readable in both phases.
With **FOLLOW** on,
the canvas follows the growing take even when arrangement playback is stopped.
Turn FOLLOW off to inspect an earlier part of the take. The preview retains the
observed waveform at overview resolution (a UI stall can leave a visual gap,
without interrupting the recording), including stereo signals whose channels have
opposite polarity. It disappears on cancellation and becomes a regular editable
card when the take finishes. The preview itself never plays audio or enters the
saved project.

![A growing recording card with live waveform and flashing STOP TILE](images/mosaic-recording-length.png)

REC DRY excludes arrangement playback, transport audition, tile launchers, and
external input; it follows the live keyboard instrument. FM's own output level is
part of that instrument signal. To print Prism or other effects, choose REC OUT.

**To bounce Mosaic**, choose REC OUT, start recording and play the arrangement,
then click STOP TILE. The completed take becomes a new card only after recording
has finished, so it cannot contribute to its own take. Existing cards remain
intact; mute or stop those sources when you want to audition the bounce on its own.
REC OUT can also combine the arrangement with a live keyboard performance.

The recording button and REC BANK share one recorder; finish or cancel one take
before starting another. Existing sounds and the selected editor remain intact.

The finished take becomes a one-shot card at the playhead position where you
started/armed recording, placed in a free horizontal space near the visible canvas.
It is available on the EVENTS source pages and can be edited, looped, copied,
and undone/redone like other cards. **The same take also becomes an ordinary tile
on the main UI Sample pages**, so you can select it in the waveform editor, process
it, play it or export it with the usual WAV controls. The completion status gives
the Sample page and tile number. Recording uses a free unlocked, unselected slot;
if every page is full, it adds a Sample page. This also works while an event editor
has the main bank parked. Editing this independent Sample tile does not alter
the recorded card, and undoing the card does not remove the Sample tile. Both
the card and Sample tile persist in projects. Recording can continue across workspaces;
return to Mosaic to stop or cancel it. Existing cards and playback keep running.
If an event editor is open at completion, its document and selection remain active.
Every completed take also uses the existing timestamped WAV archive. If the scene
changed or filled during recording, the WAV is archived without inserting into a
different scene or overwriting a card; import the archived WAV when ready.

The header and footer **REC FILE** buttons, or `Ctrl+Shift+F` in the main window,
operate the same recorder. It writes the final stereo OUT signal, including global effects and
master output controls, through the existing asynchronous WAV recorder. It
continues across editor/window navigation. STOP REC finishes the file without
stopping Mosaic, allowing effects tails to be recorded deliberately. Completed
takes use the existing timestamped `Captures/` archive.

SAVE stores event positions, durations, notes, source regions, loop modes,
names, level/pan/fades, mute/solo flags, global speed, volume envelope and arrangement repeat setting in the project transaction. Shared audio
versions are written once each as lossless 32-bit float WAVs under
`project-data/`. Earlier Mosaic projects load with events unmuted and unsoloed; projects from
before Mosaic open with an empty arrangement. A project marked as
containing Mosaic fails to load if its arrangement file is missing, preserving
the current session. Transport position and editor/arrangement undo history
are session state.

Capacity is 1,024 cards, with up to five notes per card. Copies share their source
audio. The playback schedule is prepared once per audio buffer, then visits active
cards and upcoming starts. Total arrangement length/card count and simultaneous
playback load are separate: dense overlaps and effects still use more CPU.
Ordinary sample interiors and settled per-card routes to the Mosaic bus use
shorter playback paths; loop splices and route changes retain their smoothing.
Scatter can still leave many cards sounding together. Performance validation
includes staggered cards with Matrix routing enabled, as well as aligned rows.
F12 Audio Health reports total cards, cards at the running playhead, and their
assigned note count. The latter includes muted cards and finished one-shots;
it describes scheduled work rather than detected sound.

Undo retains 32 steps in a circular history, avoiding a full-history shift when
it fills. Placed-card browsing and source cleanup also scale with larger projects.
Group drags and arrow nudges calculate snapping/spacing before taking the audio
lock, then publish the finished placement together. Copy drags skip redundant
per-card spacing. Project opening decodes banks and Mosaic sources before locking
audio and frees retired samples afterwards; publication resets transport/history
without copying the unused undo backing store. File/manifest preparation failures
leave the current project intact. Runtime/effect setup still needs a locked step.
Existing Mosaic formats (1–12) remain readable; the saved format stays at 12.
Older builds capped at 128 cards cannot load projects containing more than 128.
Wide Auto-Space layouts also require a build with the expanded horizontal range;
earlier loaders reject cards past position 100,000. Current builds preserve those
positions when opening the original project, with no repair or resave needed.
See [performance validation](validation/mosaic-scheduling.md) for benchmark scope
and regression coverage.

## Performance update acceptance

- Smear an event and choose CREATE TILE with enough overlapping cards to fill the view.
  Confirm the new waveform is revealed, selected and present in the regular Sample
  banks. Save/reopen and audition the bank tile and event.
- Solo a card and scroll it offscreen. Check CLEAR SOLO and the other cards' SOLO OUT
  labels; clear solo and confirm deliberate mute switches remain intact.
- Move SPEED during a long chord. Check both octave endpoints, continuous phase,
  pause/resume, repeat, and reset to center. Record a take while moving the control.
- Shape a group with level, pan and fades. Check undo, reset, stereo separation and
  save/reopen. Existing projects should play as they did before these controls.

## First build acceptance

- Place two copies of one fragment with overlapping times. Move and extend them;
  confirm that spacing changes do not move their start times unintentionally.
- On a long loop choose C4, E4 and C5. Listen for independent repeating gestures;
  extend the event while it plays and check that the phases continue.
- Open a copy, set EVENT ONCE and make audio edits. Try CREATE TILE, UPDATE INSTANCE,
  UPDATE ALL, CANCEL EDIT and KEEP EDITING separately; verify the stated card/source scope and
  that UPDATE ALL preserves each card's timing, notes and mix settings.
- Play a held chord, open both a matching and a different card, edit audio and
  cancel back to Mosaic. Check that the chord keeps playing its original sound,
  HOLD remains armed, and Cancel Edit creates no card or bank tile.
- Create a new full bank from FM while the welcome sample remains on the first
  bank. Browse both banks in Mosaic and place a sample from each; confirm that
  the main editor stays on its original active bank.
- Change HILITE and the five Mosaic swatches through RGB and the Tapehead
  eyedropper. Save Shared, reopen and check the colors.
- Enlarge the window and check smooth event/source waveforms, clipping and playhead visibility.
- Left-click CREATE for FM; right-click repeatedly for CDP variations of the same
  source; middle-click during and after rendering to restore that source.
- Start a CDP render, return to Mosaic and open the other event. Confirm that
  the completed result belongs to its requesting event.
- Record while using the editor and Sister/pedalboard. Stop the file recording,
  then audition the saved WAV.
- Save, close and reopen a project. Check event geometry, chords, loops and
  edited source versions before using the build for a longer composition.

## Interaction update acceptance

- Click a source, drag it onto the canvas, and check its highlight and placement
  ghost. Edit one of two shared events and check the separate source previews.
- Shift-drag a box around two events. Shift-drag the selection to copy it, then Undo. Move the pair against another event and
  confirm their relative gaps/times stay intact. Undo the group move.
- Toggle M and S while playing pitched loops; confirm the dimming and smooth
  return at the continuing phase. Save/reopen to check mute/solo state.
- Middle-click inside a tile to seek. Enable FOLLOW and play beyond the visible
  canvas; disable it to scroll freely.
- Adjust the pedalboard, start a long effect transition, and toggle Sister
  power. Check that settings and transitions survive. Use Fallout with Sister
  off, including its power switch, modulation and feedback.

Automated coverage lives in `test_mosaic.c` and `test_mosaic_controller.c`:
independent clocks, 24 seek combinations, one-shots, resizing, source sharing,
undo/redo, geometry, project transactions, background native CDP completion,
and sample-for-sample output WAV capture. Set `TS_TEST_CDP_BIN` to the bundled
`cdp/bin` directory for the native CDP checks. Hardware listening and interaction
on the target machine remain part of acceptance.

## External Insert and recording

The Router's INSERT stage processes Mosaic through its actual position in the
serial chain. **REC OUT** / output bounce and **FILE OUT** capture the returned
audio and remaining processing in real time. Keep the external processor running
during the take. REC DRY, SYNTH and raw EXT retain their earlier source taps.
Missing RETURN stays silent while INSERT is active; use Router BYPASS to return
to internal processing. [Setup and channel limits](USER_MANUAL.md#external-insert).

In the Matrix **Mosaic** filter, select cards and click **To Mosaic Bus** at the
bottom right to remove custom routes. The bus appears alongside the cards.
For quieter QWERTY soloing over the arrangement, open **F11** and lower **Live Tiles**.
Cards reference audio copies in the arrangement, so that live trim leaves the
backing intact.

## Audition, selection and Scatter

![Scatter preview](screenshots/mosaic-performance/scatter.png)

**A** auditions the last-selected card from its beginning, at its assigned note or chord,
through its existing output route. Loop settings, pitch, gain, pan and fades are retained;
arrangement mute/solo flags are bypassed for the preview. The arrangement playhead and
play/pause state stay unchanged. Press A again, STOP, or Escape to end the audition.

**Shift+A** selects every card sharing that source. Selecting does not change settings.
Adjusting LEVEL, PAN, IN or OUT then assigns the edited value across the selection;
Undo restores each card's original value. Fades are limited to each card's duration.

**Ctrl+R** opens Scatter for the selected cards. Alternatively, Ctrl-click one or more
Sources (including across bank pages), then press Ctrl+R to create copies from them.
Set a range of **start times in seconds**, choose Edit Selection or Create Copies,
set the copy count, and choose even scattering or clusters. Cards may extend beyond
the end of the start-time range. Overlap off separates cards horizontally without
changing the generated times. Overlap on permits visual intersections and turns off
AUTO-SPACE when applied.

Click a numeric field to edit it; Ctrl+A clears the field, Enter accepts it, and
Escape cancels the dialog. **Roll Positions** changes only the preview. **Apply** commits the
whole operation as one undo step, including any spacing preference change. Cancel
leaves the arrangement untouched. The 1,024-card limit is checked before applying.


### Scatter fades and pan

Select cards, press **Ctrl+R**, then open **FADES / PAN**. Opening this page directly
keeps the selected cards in place. If you have already changed the arrangement
options, that choice is retained; **KEEP POSITIONS** remains available for Edit
Selection. Create Copies and selected sources use the positions from Arrange / Pitch.

Each control has an independent mode:

| Mode | Result |
| --- | --- |
| **KEEP** | Retains each card's existing value (the default). |
| **SET** | Assigns the same value to every selected card or generated copy. |
| **RANDOM** | Chooses a value for each card between the displayed minimum and maximum. |

Fade values are **seconds**. Pan uses **−100 for left, 0 for center, +100 for right**;
Set displays CENTER or the L/R percentage. Click a number to type, Ctrl+A to replace
it, and Enter to accept. The wheel adjusts fade values by 0.1 seconds or pan by
5 percentage points; Shift makes either ten times finer. Click or wheel the mode
to cycle; Shift-click reverses. Set fades to 0 to remove them, or Set pan to 0 to
center the selection. Keep preserves the original values instead of resetting them.

The miniature previews show the first twelve cards' normalized fade wedges and
pan lines. **ROLL FADES / PAN** rerolls only controls in Random mode; position and
pitch rolls preserve the chosen mix. Changing one mix control does not reroll the
others. **KEEP ALL MIX** restores Keep for all three controls. You can combine mix,
pitch, and arrangement changes in one Apply, or use only fades/pan on the existing
arrangement. Apply is one Undo step; Escape or Cancel discards the preview.

Like the footer controls, each fade is limited to that card's duration, and
intersecting fades scale proportionally to fit. A shorter card can therefore have
a shorter effective fade than the requested Set value. Pan keeps Mosaic's stereo
balance behavior, including the internal panning of pattern tracks. Mix-only
changes preserve playback phase. Applied settings are ordinary card settings,
visible in the handles/footer and saved with the project; source patterns and
samples are untouched.

![Scatter fade and pan ranges](screenshots/mosaic-performance/scatter-mix.png)

![Applied fades and pan on selected cards](screenshots/mosaic-performance/scatter-mix-cards.png)

### Scatter pitch

Scatter opens with **KEEP NOTES**, preserving each card's existing notes. Click the
pitch mode to choose **CHORD PER CARD**, **SPREAD CHORD** (one chord tone per card),
or **SPREAD SCALE** (one scale tone per card). Pitch controls also respond to the
wheel; Shift-click steps backward. Numeric start times and Count remain text fields.

- **ROOT** selects C through B. Chords include major, minor, major/minor/dominant
  sevenths, sus2, sus4 and **PRIMARY CHORD**. Primary uses the first selected card's
  intervals above its lowest note; for selected sources it uses the first source.
  Root transposes that voicing. Spread Chord collapses octave doubles into pitch
  classes; Chord per Card preserves the full voicing, up to five notes.
- **SCALE** follows FM's Pitch page: chromatic, major, natural minor, major
  pentatonic or whole tone. Scale mode distributes single notes; it does not put
  an entire scale on each card.
- **LOW / HIGH** bound the pitches from C of the low octave to B of the high
  octave (MIDI limits are C−1 through G9). A whole chord must fit completely.
  If none fits, widen the range before applying. Chord per Card may choose
  different octave placements inside this range.
- **RANDOM** allows repeated choices; **SHUFFLED** visits every available note
  before repeating. **ASCENDING / DESCENDING** cycle in pitch order. Distribution
  follows selection order (primary first), or generated-copy order, independently
  of start times. With whole chords, these choices select chord octaves.
- **ROLL NOTES** rerolls Random/Shuffled pitches without moving cards. **ROLL
  POSITIONS** changes positions without changing notes. Ordered pitches have no
  random roll. The text preview shows the first notes/chord; the bottom line
  counts all assigned notes, not the number sounding simultaneously.
- In **EDIT SELECTION**, enable **KEEP POSITIONS** to reharmonize without moving
  cards or changing Auto-Space. Time, scatter and overlap controls are inactive
  in this mode. Create Copies and source scattering generate new positions.

For example, select one card, Ctrl+R, Create Copies, Count 12, Spread Chord,
Root C and Minor. Set Low C4 / High B4 and Shuffled to distribute C4, D#4 and G4
across the twelve copies. Choose Chord per Card to give each copy all three notes.
The interface displays sharps (D# is E-flat).

Pitch assignment preserves source tuning, gain, pan, fades (unless changed on
Fades / Pan), durations, loop modes, mute/solo and routing. Pitched source material needs its correct root tuning;
Scatter transposes samples and does not detect or retune notes within recorded
chords. Higher pitches play samples faster, following ordinary Mosaic playback.
Full chords add playback voices; spreading one note per card keeps the voice count
lower. Pitch choices are planned on the UI thread, with no new callback work.

Apply commits exactly the preview as one undo step; Escape/Cancel discards it.
Generated notes use the existing project format and survive save/reopen. Each
new Scatter dialog starts with Keep Notes so pitch replacement is deliberate.


## Alt scaling and group handles

During **S** scaling, hold **Alt** to snap the moving start/end to another card's
start/end within seven logical pixels. T keeps each start fixed, B keeps each end
fixed, and C scales around each center. The selected group is excluded from snap
targets. Releasing Alt returns to the unsnapped mouse position; Enter/click commits
one Undo step and Escape cancels. Timeline limits still apply. Ordinary edge
resize retains its existing single-card snap and group match-length controls.

Drag a fade or pan handle on any selected card to edit the selected audio cards
as one gesture. Selection and its primary card remain unchanged. Each value starts
from that card's opening value: fade drags add the same number of seconds, and
pan drags add the same normalized displacement, independently of card width.
Values clamp to their legal ranges without accumulating drift. Video instructions
are left alone. The matching handles light together in logical and native views.

**Alt-drag** starts the chosen fade at zero or pan at center, and applies matching
values to all selected audio cards. The opposite fade is retained. A matching fade
is limited by the shortest available space across the selection so that all edited
ends remain equal. Press/release Alt during a drag to switch between matching and
relative values. Right-click/double-click resets the chosen control across the
selection. Each gesture has one Undo step; Escape restores every affected card.

Audio source tiles keep their IDs, show the first six characters of their retained
sample/file name above the waveform, and display the full retained name in the
Mosaic info area on hover. Long names wrap to a second line, without Gallery or
looper status truncating them. Imported names are retained by the existing sample
metadata (up to 127 bytes); original filesystem paths are not stored there.
