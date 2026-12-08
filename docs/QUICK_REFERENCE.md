# TapeSister Quick Reference

**F9**, tile right-click, and TrackSister track-header right-click open the
[routing matrix](ROUTING_MATRIX.md). Read from a source row to its checked
destination columns. New tracks own their routes; **Use Tile** explicitly enables
inheritance. Middle-click a tile to rename it; middle-click an IN row or OUT
column in the matrix to name hardware.

For explanations and complete workflows, see the [User Manual](USER_MANUAL.md).

## Global navigation

| Control | Action |
| --- | --- |
| `Tab` | Visit Sister and return to the current workspace/event editor; Portal uses Tab for A-B audition |
| `Ctrl+Tab` | Move to a running Tapehead; press again there to return unchanged |
| `Shift+grave` | Open FM Logic; press in FM to return to the main canvas |
| grave (backtick) or `Ctrl+M` | Open Mosaic; press in Mosaic to return to the main canvas |
| `1` | Show Sample Tiles; press again to cycle Sample pages |
| `Shift+1` | Open external REC BANK |
| `2` | Show performance keyboard |
| `3` | Show CDP; press again to cycle CDP pages |
| `Ctrl+Shift+P` | Reach CDP Portal from main, FM, Mosaic, or Sister |
| `Ctrl+Shift+O` | Main/LOAD: import an audio folder into empty unlocked Sample tiles, adding pages as needed |
| `4` | Show native DSP; press again to cycle DSP pages |
| `F1`–`F8` | Select keyboard octave |
| `F10` | Open/close the [SisterTracker pattern editor](SISTERTRACKER_PLAYBACK.md); playback continues when closed |
| `F9` | Open/close the routing matrix, including from TrackSister |
| `Shift+F9` | Open/close the FX Canvas; F9 switches to the same graph in Matrix view |
| `Ctrl+F9` | Open/close the modeless Ambisonics output window |
| `F12` or CFG → AUDIO HEALTH | Open/close [Audio Health](AUDIO_HEALTH.md); Save Session exports the automatically recorded timeline |
| Click `CPU` in main/Mosaic or FX Canvas | Open Audio Health at module usage; readout shows recent audio buffer load |
| `Ctrl+Shift+F12` | Mark an audible click in the session log from a TapeSister host window |
| `Shift+F12` or F11 → CREDITS | Open [Credits](CREDITS.md); any key or click closes |
| `Space` | Main: play/stop audition. Mosaic: play/pause arrangement |
| `Ctrl+Shift+M` | Enter or leave MIDI Learn in either window |
| `Ctrl+Shift+I` in TrackSister | Note interpolation preview; Enter applies, Escape cancels |
| `E` | Open/focus FX Canvas when Mosaic KEYS is off |
| `Backspace` | Text/graph/pattern editing only; no transport action |
| `Escape` | Cancel an active gesture/dialog or navigate back; no DSP stop or exit prompt |
| `Shift+Backspace` | Panic: suspend shared DSP and return Mosaic to start, in Mosaic/FX Canvas/routing matrix outside text and modal editors. Resume with Mosaic Space or Control Center Play. |
| Main window X or EXIT | Open the application exit confirmation |

From Sister, Shift+grave and grave bring FM and Mosaic forward even if already open
behind it. Active dialogs keep focus until resolved. Number-key lower-panel shortcuts
apply to the main canvas. Navigation and audition stop leave Mosaic playback running.
While SisterTracker owns focus, grave / Shift+grave adjust STEP instead.

## TrackSister

F10 opens embedded TapeHead. Choose a tile in the mini canvas; use **Play ptn.**,
**Play sng.**, **Rec. ptn.** and **Rec. sng.** for pattern/song playback or recording.
**TRK nn** left/right-click or wheel adds/removes two tracks (2–32). Removed tracks
retain their project data. F10/Escape returns to the canvas while playback continues.

Use original tracker editing, clipboard, undo, effects/tuning and LEN/FasTrax.
**Ctrl+F** toggles Follow. With Follow on, Space stops playback; with Follow off,
Space first enables Live edit, then stops. Ctrl+L loops a block; F7/F8 capture the
live block. Ctrl+Alt+Backspace toggles the expanded pattern view.

MIDI note-on velocity is recorded as tracker volume 1–64 from MIDI 1–127 when note
editing/recording is active; aftertouch is not recorded. Ctrl+S/Ctrl+O use host
project save/open. Track routing lives in F9, and F12 opens Audio Health.
See the [complete editing reference](SISTERTRACKER_PLAYBACK.md).

## Mosaic

**GALLERY / Ctrl+G** manages named canvases. **Ctrl+Page Up/Down** turns pages
with the chosen Start/Resume/At Marker entry and 0–30 s crossfade.
Gallery **IMPORT / EXPORT** transfers canvases with their audio/pattern assets
using TSR bundles. See [Mosaic Gallery](MOSAIC_GALLERY.md).

**Ctrl+S / SAVE** opens the save dialog over Mosaic and preserves the working view.
If an interrupted save left recovery folders, the recovery dialog offers Cancel,
Save Current As, Copy All for Recovery and Copy Paths. Originals stay untouched;
see [project recovery](PROJECT_RECOVERY.md) before manually cleaning either copy.
Drag selected cards at either horizontal edge to scroll with them; Shift-drag copies
work too. Release stops scrolling; Escape cancels the single undoable move.

Navigation: **Shift+Z** fits the occupied card bounds; **Z** fits selection/returns; **F** toggles FOLLOW;
**H** shows the playhead without seeking; **Page Up/Down** move about one screen;
**middle-drag** pans (middle-click seeks on release). Fit, page moves, panning and view recall turn FOLLOW
off. The **VIEWS** popup holds the five original saved canvas views:
**click empty = save**, **click stored = recall**, **Shift-click = replace**,
**middle-click = clear**. Playback and card selection stay intact.

The first card selected is **primary** (red by default); the rest use a lighter
border. Shift-click toggles members; Shift-box selection and group copying preserve
the primary. Shift-select Sources and drag them in as an aligned row, in selection
order, with the first source primary and all new cards selected. A drop is one undo
step. Alt+Up/Down with only one card shows **SELECT MORE THAN ONE CARD**; playhead
alignment still works on one card. Time-range and Scatter fields have a blinking cursor.

Time runs downward in seconds; horizontal placement and width are visual. Drag an
occupied source onto the canvas. Sources arrows browse every numbered Sample bank
(including FM-created pages), then EVENTS pages with event audio versions. Browsing
does not switch the main bank. See the [Mosaic chapter](USER_MANUAL.md#mosaic).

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
| Select / edit | Click / double-click event |
| Add a selection box | Shift+left-drag on empty canvas; keeps the primary |
| Move group / copy group | Drag a selected tile / hold Shift when starting that drag; repeat to copy again |
| Extend duration / change visual width | Drag top or bottom / right edge |
| Scale duration without grabbing an edge | S; then T top (default), B bottom, C center; click/Enter confirms, Escape/right-click cancels |
| Resize selected cards together | Drag a selected card's top/bottom edge; preserves length differences |
| Match selected card lengths while resizing | Hold Alt; the grabbed card is the parent; release Alt for relative resizing |
| Optional start, end, midpoint alignment | Alt during move or single-card duration resize |
| Add timeline marker / capture a specific slot | Alt+M / Shift-click its number |
| Jump to a marker / move its time | Click number or flag / drag flag |
| Edit marker name, seconds or delete | Right-click number or flag |
| Loop a cue to the next marker / release without seeking | Bottom LOOP; L or REPEAT also releases an active cue loop |
| Assign MIDI notes/CC buttons to cues or LOOP | Ctrl+Shift+M; click control, press hardware, then leave Learn |
| Open saved canvas views | VIEWS; Escape closes |
| Mute / solo selected events | M / Alt+S; excluded cards say SOLO OUT |
| Mute / solo all cards sharing selected sources | Shift+M / Alt+Shift+S |
| Clear all solos, including offscreen cards | CLEAR SOLO in footer |
| Selection level / pan / fade-in / fade-out | LEVEL / PAN / IN / OUT in footer |
| Visual fade on one card | Drag its top IN handle down / bottom OUT handle up |
| Visual pan on one card | Drag the pan-line diamond left/right; dotted line = center |
| Center a card's pan | Right-click or double-click its pan diamond |
| Reset a card fade / cancel drag | Right-click or double-click handle / Escape |
| Global tape speed | SPEED: 0.5× (−12 st), center 1×, 2× (+12 st) |
| Fine control / reset | Shift+wheel / right-click or double-click |
| Copy / paste primary event at playhead | Ctrl+C / Ctrl+V; use Shift-drag for group copies |
| Delete selection | Delete |
| Undo / redo arrangement edit | Ctrl+Z / Ctrl+Y or Ctrl+Shift+Z |
| Cancel move/copy drag | Escape |
| Play / pause, preserving effect tails | Space or PLAY/PAUSE |
| Stop Mosaic at the current position | STOP |
| Stop and return to start | Double-click STOP |
| DSP panic and return to start | Shift+Backspace outside text and modal editors |
| Seek | Middle-click canvas or click time ruler |
| Return to beginning | Home |
| Scroll time / sideways / zoom | Wheel / Shift+wheel / Ctrl+wheel |
| Follow playhead / fit arrangement | F or FOLLOW / Shift+Z or FIT ALL |
| Select / resize a time range | Shift-drag ruler / drag either range handle |
| Set range from selected cards | Shift+L |
| Repeat range, or whole arrangement if none | L or REPEAT |
| Exact range times / clear range | Double-click ruler / right-click highlighted range |
| Record final stereo output | Header or footer REC FILE; Ctrl+Shift+F |
| Record a dry keyboard performance to a card | REC DRY (default); click STOP TILE to keep |
| Print Prism/effects or bounce Mosaic to a card | REC OUT; identical final signal to REC FILE |
| Edit/export a finished recording | Select its new main-UI Sample tile; status gives page/tile |
| Card recording length | LENGTH: 10s–60min / INF; wheel 10s, Shift-wheel 1s, right-click INF |
| Unlimited card safety | Auto-stop after 120s below −60 dBFS; configurable in INI |
| Choose card recording source | Right-click while idle: REC DRY → REC OUT → REC EXT |
| Watch a card recording | Growing live waveform and elapsed time; STOP TILE flashes red |
| Follow the growing take, including with playback stopped | Enable FOLLOW |
| Discard an active Mosaic take | Escape in the arrangement after finishing any active gesture |

**Ctrl+R → Fades / Pan:** Keep, Set, or Random independently for IN, OUT and PAN.
Use Set for matching fades or pan; Random assigns values within a min/max range.
Fades use seconds; pan uses −100 (left), 0 (center), +100 (right). Opening this
page directly keeps the selected arrangement in place. Roll Fades / Pan preserves
positions and notes; Apply is one Undo step. [Details](MOSAIC.md#scatter-fades-and-pan).

**Ctrl+R pitch:** Keep Notes / Chord per Card / Spread Chord / Spread Scale.
Click or wheel root, chord/scale, octave bounds and distribution; Shift-click goes
backward. **Roll Notes** rerolls Random/Shuffled without moving cards; **Roll
Positions** preserves notes. Ascending/Descending follow selection/copy order.
**Edit Selection + Keep Positions** reharmonizes existing cards. Apply is one undo
step. Primary Chord uses the primary card's intervals; all notes save with the
project. [Details and example](MOSAIC.md#scatter-pitch).

Each event owns its one-to-five-note chord and **EVENT LOOP / EVENT ONCE** setting.
C5 plays twice as fast as C4; C3 takes twice as long. Extending a loop allows more
repetitions at the same pitches. One-shots play once, ending at their own completion
or the event's bottom. Shared source audio does not mean shared playback settings.

Double-click to edit; already-playing notes and HOLD chords keep their sound,
even when opening a different card. Audio changes accumulate until returning to Mosaic:

| Exit choice | Result |
| --- | --- |
| CREATE TILE — Enter or N | Keep original; add a card and a regular Sample-bank source |
| UPDATE INSTANCE — U | Replace this card and add a new source |
| UPDATE ALL — A | Replace all cards using this source and update matching Sample-bank tiles |
| CANCEL EDIT — C | Discard the pending audio result and return to Mosaic; create nothing |
| KEEP EDITING — Escape | Continue working without publishing the audio |

Speed changes pitch and arrangement timing together. Its wheel moves by semitones;
Shift+wheel uses tenths. Mix controls apply to the selection without editing audio.
Pan balances the original stereo channels; IN/OUT are linear fades in arrangement
seconds. Card handles show the same fades as a diagonal line and darkened wedge;
zoom in for handles on small cards. Reset returns to 0 dB, center pan, zero fades, or 1× speed. Escape cancels
a drag; Undo/Redo includes the controls. CLEAR SOLO leaves mute switches intact.

No audio change means no question. Loop and chord changes are immediate and local
to the event. Background CDP results retain their requesting event. SAVE includes
the arrangement, level/pan/fades, global speed and shared audio versions; capacity is 1,024 events, five voices each.

**CFG → PALETTE → MOSAIC** offers HILITE and colors 1–5. Select a swatch and use
the existing RGB sliders or Tapehead eyedropper. SAVE SHARED stores them; CANCEL
restores the previous palette. HILITE defaults to bright red. Matrix colors are
currently fixed; a separate expanded palette editor is proposed.

## CDP Portal

See the [Portal guide](CDP_PORTAL.md) for spectral processing and personal tools.

| Control | Action |
| --- | --- |
| ALL / SAVE / PINS | Browse processes, saved recipes, or user pins |
| Wheel over parameter labels | Scroll controls; footer shows the visible range. Wheel sliders/numbers for fine value changes |
| Family button below tabs | Cycle all families, waveset, spectral, time/tape, filter, grains, lo-fi/modulation, level, and delay; combines with search |
| Enter / PREVIEW | Render current settings; Preview cancels a running job |
| Space / Tab | Play-stop / source-result A-B |
| QWERTY note rows | Play selected Source/Result, up to five notes; release stops a note |
| F1–F8 | Set note octave; F5 selects C4 (original preview pitch) |
| Alt+wheel over selection | Expand/contract its hovered edge while the loop keeps playing |
| SAVE AS / PIN PROCESS TILE | Save settings to an empty recipe or chosen pin slot |
| MANAGE TOOLS | Rename, update, replace, or remove a numbered recipe/pin slot |
| Manager: CONFIRM / CANCEL | Commit the pending collection change / discard it |

Update preserves the destination's name and requires the same process. Replace
uses the whole working recipe and can fill an empty slot. Removing a pin leaves
its slot empty; other slots keep their numbers.

## QWERTY note keyboard

| Row | Keys, ascending by semitone | Default pitches |
| --- | --- | --- |
| Lower | `Z S X D C V G B H N J M , L . ; /` | C4–E5 |
| Upper | `Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P [ = ] Enter` | C5–G♯6 |

The visible piano covers **33 semitones**. The overlapping keys (for example,
comma and Q) release independently. Small labels show the primary physical key;
ARP note-order numbers take their place when editing a sequence.

**Click and drag** across the piano to play successive notes. Leaving the piano
releases the mouse note; dragging back in plays again. Releasing outside or
losing focus ends the gesture. Held keyboard/MIDI notes keep their own ownership.
Shift-click and HOLD keep deliberate chord toggling; ARP EDIT keeps note selection.
SUSTAIN retains its usual release behavior, including during a sweep.

With the main/FM piano visible, `2`, `3`, `0`, `=` and Enter play notes. Hide the
piano to use the ordinary panel/view shortcuts. FM **APPLY** / `A` still prints a
sound; dialogs, text fields and Ctrl/Alt shortcuts retain their existing controls.
Preview workspaces retain their own shortcuts (such as Enter to import).
`F1`–`F8` and Shift+wheel retain octave/range selection. At the top of the MIDI
range, unavailable keys show `--` and do not play.

See [Extended keyboard and dragging](KEYBOARD_SUSTAIN.md#extended-keyboard-and-dragging).

MIDI note 60/C4 is unity for created FM material. MIDI velocity controls sample voice
level. MIDI All Notes Off is honored.

## MIDI Learn

1. Set MIDI input to **OMNI** when a controller sends different channels per
   control (the XVI-M factory pitch-bend layout uses channels 1–16).
2. Press `Ctrl+Shift+M`; every safe learnable control receives a translucent
   ice-cyan dither. The armed control is pale ice; mapped controls are electric blue.
3. Click a highlighted UI control, then move or press the hardware control.
4. Continue mapping, or press `Ctrl+Shift+M` again to leave Learn mode.

| Learn-mode action | Result |
| --- | --- |
| Click an unmapped control | Arm it for the next MIDI message |
| Click the armed control again | Cancel that pending learn |
| Click an already mapped control | Remove its mapping and save immediately |
| `Escape` | Cancel the pending learn |
| `Escape`, `Escape` within 500 ms | Leave Learn mode |

Mappings accept Note, 7-bit CC, and full 14-bit pitch bend, and are stored globally
in `tapesister.ini`. Pickup takeover is the default. Tile targets mean positions 1–16
on the active Sample page. The small LED beside the L/R meter flashes for every accepted
incoming MIDI message, whether mapped or not.

Tiles and switches learn Note or CC sources; continuous parameters learn CC or pitch
bend. This prevents pitch-bend fader jitter from claiming a button target. A learned CC
button may use either zero or a positive value for its press message.

For the Michigan Synth Works XVI-M, leave the 16 factory faders in 14-bit pitch-bend
mode and use **OMNI**. Configure the buttons as momentary CC messages for tile launch;
this avoids collisions with the playable note range.

## Project and editor shortcuts

| Shortcut | Action |
| --- | --- |
| `Ctrl+O` | Load audio, raw data, TSR, or TSP |
| `Ctrl+S` | Save active project / open Save browser |
| `Ctrl+E` | Export selected WAV or collection |
| `Ctrl+Z` / `Ctrl+Y` | Undo / Redo |
| `Ctrl+A` | Select all audio |
| `Ctrl+C` / `Ctrl+X` | Copy / Cut selection |
| `Ctrl+V` | Exact Paste |
| `Ctrl+Shift+V` | Fit Paste into selection |
| `Ctrl+R` | Reverse |
| `Ctrl+N` | Normalize |
| `Ctrl+I` / `Ctrl+U` | Fade in / Fade out |
| `Ctrl+Up` / `Ctrl+Down` | Gain +3 dB / -3 dB |
| `+` or `=` / `-` | Zoom in / out |
| `Left` / `Right` | Pan waveform |
| `0` | Show complete tile |

## Import preview

| Control | Action |
| --- | --- |
| Click waveform | Move the preview playhead |
| Drag waveform | Select a range, snap both edges to zero crossings, and place playhead at its start |
| Wheel / `Shift`+wheel | Pointer-anchored zoom / pan |
| `Alt`+wheel over selection | Expand (up) or contract (down) the edge on that half; active loop follows live |
| `Left` / `Right` | Pan the preview waveform |
| `0` | Show the complete file |
| Middle-click waveform | Clear selection and return playhead to the start |
| `Space` | Play/stop; after reaching the end, Space replays from the range start |
| QWERTY note keys / `F1`–`F8` | Play up to five preview notes / change octave; C4 is original pitch |
| `L` / **LOOP** | Repeat the selection, or the complete file when none is selected |
| `Enter` / **IMPORT ALL** | Import the complete decoded file |
| `Shift+Enter` / **IMPORT SELECTION** | Import only the zero-snapped preview selection |
| `Escape` in Preview | Return to the preserved file-browser tab |
| `Escape` in File Browser | Exit LOAD without changing the tile |
| `P` in File Browser | Return to the cached preview |
| `Shift`+click file / `Shift`+`Enter` | Decode and import recognized audio directly, bypassing Preview |
| `Ctrl+R` or **AUTO / RAW DATA** | Toggle automatic decoding and raw-byte interpretation |
| Raw `<` / `>` controls | Change encoding, sample rate, or byte offset |
| `Shift` while changing offset | Move the raw offset by 256 frames |

With LOOP playing, selection drags and Alt+wheel keep auditioning continuously.
The playhead is preserved inside the new range; clearing a selection keeps the
whole file looping. With playback stopped, selection editing stays silent.

Decoding runs in the background; `Escape` or **CANCEL** stops a long decode and returns
to the browser. Automatic decoding supports WAV, FLAC, MP3, and Ogg Vorbis, including
multichannel WAV downmixed to stereo. Raw mode accepts any
non-project file as unsigned/signed 8-bit, signed 16/24/32-bit integer, or 32-bit float
data with selectable endian order, mono/stereo layout, sample rate, offset, and
normalization.

## Waveform mouse gestures

| Gesture | Action |
| --- | --- |
| Click | Place edit playhead |
| Right-click | Play from pointer |
| Drag | Make selection |
| `Shift` + left drag inside selection | Copy and mix at destination |
| `Shift` + right drag inside selection | Copy and overwrite at destination |
| `Ctrl` + left drag inside selection | Move and mix; leave a gap at source |
| `Ctrl` + right drag inside selection | Move and overwrite; leave a gap at source |
| Wheel | Pointer-anchored zoom |
| `Shift+wheel` | Horizontal pan |
| `Ctrl+wheel` | Rotate through zero crossings |
| `Ctrl+Shift+wheel` | Fine zero-crossing rotation |
| `Alt+wheel` over selection | Expand/contract nearest selection endpoint |
| `Shift+Alt+wheel` | Tape-length change in semitones |
| `Ctrl+Shift+Alt+wheel` | Tape-length change in cents |
| Escape during gesture | Restore the pre-gesture audio |

Canvas gestures edit both stereo channels together, even while viewing only L,
R, or Sum. Move/Copy keeps paired frames, uses common crossfades and mix gain,
and extends the canvas when dragged beyond an edge. The ghost follows the
selected waveform display mode. Stereo snapping follows the louder channel at
each candidate boundary; opposite-polarity channels no longer cancel into false
silence. See [the stereo gesture audit](STEREO_CANVAS_GESTURES.md).

Ordinary sliders accept click/drag, wheel, and Left/Right while hovered. Shift makes
wheel/arrow adjustment finer in Sister Machine and coarser where the main interface
explicitly indicates it.

## Sample-bank tile interaction

| Gesture | Occupied tile | Empty tile |
| --- | --- | --- |
| Click | Select; audition only with PLAY ON SEL on | Select destination |
| Double-click | Follows PLAY ON SEL | Create silent editable tape |
| Shift-click | Toggle Sister source membership | Copy active tile here |
| Plain click during performance | Launch/release with PLAY ON SEL on; otherwise select only | Select destination |

The active editing tile, current preview, Sister source membership, loop state, and
Capture destination use separate visual marks.

## Create and Variation

| Control | No selection | With selection |
| --- | --- | --- |
| Left-click CREATE | Fresh FM sound replaces selected tile | Fresh FM sound is fitted into range |
| VARY, Chain off | Replace current tile with related sound | Replace range with related sound |
| VARY, Chain on | Put relative in next empty tile | Stamp and advance same-width range |
| RANGE | Controls family distance | Controls variation distance |

Precise-duration recipe: double-click empty tile → select desired time → CREATE → VARY
as desired → CROP.

Ordinary CREATE rolls independently each time: tones, drones, percussion, soft
attacks and wild FM. Prior tiles and FM locks do not constrain it. Use VARY or
VARY with CHAIN to develop related sounds.

Shift-click CREATE to cycle clean Sine → Square → Saw → Triangle sources at C4.
The next choice appears in the status line; a selection receives a stamp. Open
FM LOGIC to edit the source or enable Unison.

Right-click CREATE to roll a CDP variation of the retained clean waveform; repeated
rolls use that same clean source without stacking results. Middle-click cancels a
pending variation and restores the clean waveform. A right-click during processing
queues one more roll. See [CREATE and CDP variations](USER_MANUAL.md#create-and-cdp-variations).

## Main Capture

1. Play your instrument, group, ARP or arrangement.
2. Click **CAP OUT** beside the tiles, in the note keyboard, or in the FM footer.
3. Click **STOP TILE** to keep the new tile, or Escape to discard the take.

Playback and the selected instrument remain unchanged. The new tile is highlighted
without being selected, launched or added to the playing group.

| Gesture | Action |
| --- | --- |
| Right-click CAP | Cycle OUT / DRY / EXT / FM |
| Shift-right-click CAP | Cycle until stopped / 10s / 30s / 60s / 5min |
| Main M/S | Quick Capture mono fold / stereo (default) |
| Shift-click occupied tile | Toggle playing-group membership, also with Sister off |
| Shift-click empty tile | Copy Current; the new copy is not marked |
| OVERDUB | Explicitly record a layer onto the selected existing tile |

See [Capture workflow](CAPTURE_WORKFLOW.md) for source and recording behavior.

## REC BANK

| Control | Meaning |
| --- | --- |
| `Shift+1` | Open REC BANK |
| SRC EXT / FM / OUT / DRY | Cycle the recording source |
| SRC SYNTH | Record internal FM voices only |
| REC ARM | Wait for threshold / begin recorder workflow |
| MONITOR | Add dry external input to output; use headphones |
| CHAIN | Advance to next empty REC tile and rearm |
| KEEP | Copy all REC tiles into empty Sample slots, then clear REC BANK |

External input modes: MIX averages all channels; LEFT uses input 1; RIGHT uses input 2;
STEREO maps odd channels to L and even channels to R.

## Sister Machine transport and routing

In matrix mode, patch source rows to Sister in F9. The source switches below
(TILES/FM/EXT/AUDITION/TH SRC) describe legacy routing only. Matrix connection
levels replace their source trims; POWER/ROLL/HOLD/INPUT/MONITOR still operate.

| Control | Meaning |
| --- | --- |
| POWER | Allocate/release Sister engine and histories |
| ROLL | Move write head and accept writes |
| HOLD | Stop writing while playback heads continue |
| CLEAR | Safely clear rolling memory |
| MONITOR | Gate Sister tape/head output; legacy mode: complete DRY+WET return |
| BUFFER | Live 5–60 second rolling tape |
| TILES | Route Mosaic plus the page-specific Shift-click tile sources |
| FM | Route live FM Logic |
| EXT | Route external input |
| AUDITION | Route preview/audition bus |
| TH SRC | Route Tapehead's direct Live Link stereo bus; never changes transport |
| TH SONG | Toggle Tapehead Song Play/Stop; lit only while Song mode is playing |
| TH PATT | Toggle Tapehead Pattern Play/Stop; lit only while Pattern mode is playing |

In legacy mode, a routed source leaves its ordinary direct speaker path and returns through Sister.
Power changes preserve shared pedalboard settings and transitions and Fallout's
modulation state. With Sister off, ordinary playback uses Fallout and POST slots.

## Sister heads and tape controls

| Area | Controls | Function |
| --- | --- | --- |
| H1 | Level, Time, Feed | anchored delay/feedback head |
| H2 | Level, Scrub, Rate, Feed | movable reverse/forward feedback head |
| H3 | Level, Span, Rate | independent movable head |
| Character | Wow, Drop, Duck, Decor, Width | movement, failure, dynamics, stereo shape |
| Filter | Type, Cutoff, Q, Gain | completed head-sum filter |
| Monitor/write | Input, Dry, Wet, Out, Erase, Ghost | gain staging, monitoring, memory retention |
| Stereo weave | Soak, Bleed, H1/H2/H3/Mix | changing delayed cross-channel transfer |

H2/H3 rates: `-2, -4/3, -1, -2/3, -1/2, 1/2, 2/3, 1, 4/3, 2`.

The T/F/E/A/X mixer trims Tiles, FM, External, Audition (0–400%), and effects return
(0–200%). Sister's internal OUT is 0–400% and does not change isolated head taps.

Shift-click an adjustable Sister/FX field to lock or unlock it.

## Sister Capture

| Selector | Choices |
| --- | --- |
| Tap | H1, H2, H3, MIX, raw TAPEHEAD; final MIX becomes OUT in FILE mode |
| Format | M or S |
| Destination | CURRENT, NEXT EMPTY, FILE |

FILE records until stopped, shows `REC hh:mm:ss`, and automatically upgrades WAV to RF64 when required. OUT
file recording remains available when Sister is powered off; H1/H2/H3 require Sister.

## FX pedalboard

Signal follows the numbered slots in order. Each slot can be Empty, Reverb, Delay,
Distortion, Grain, or Transient Designer; duplicates are allowed.

| Type | Parameters |
| --- | --- |
| Reverb | Gain, Size, Decay, Mix |
| Delay | Gain, Time, Feedback, Mix |
| Distortion | Gain, Drive, Tone, Mix |
| Grain | Gain, Size, Density, Pitch, Mix |

Placement is exactly one of:

| Placement | Position |
| --- | --- |
| PRE | new source before INPUT/write/Duck |
| H1/H2/H3 | after selected head read, before later head character/level |
| POST | Matrix Pedalboard node; legacy mode: serial Pedalboard stage |

![Grain states and local glide control](screenshots/mosaic-performance/grain-states.png)

Grain has five small local state squares beside the voice count. They store only
Size, Density and Pitch; gain, mix, placement and bypass remain independent.
Pitch wheel steps land on exact semitones; Shift+wheel adjusts by 0.1 semitone.

| Grain state action | Gesture |
| --- | --- |
| Capture an empty state / recall a saved state | Left-click |
| Recall immediately for editing (blue) | Right-click |
| Save the selected blue or amber state | Left-click that state |
| Overwrite any state with the current settings | Shift+left-click |
| Clear a state | Middle-click |
| Set recall duration, 0–600 seconds | GLIDE drag or wheel; Shift+wheel for 0.1 s |
| Reset recall duration to immediate | Right-click GLIDE |

Grey means empty; dim green means stored; bright green is the active target;
blue means editing; amber means changed since capture. Right-click a state, adjust
the sound, then left-click that same square to save it and return it to green.
Clicking another saved state recalls it without overwriting either state.
Performance recall moves the sound
smoothly without clearing the grain buffer. A new recall redirects from the
current audible position; manually changing Size, Density or Pitch cancels the
current glide. The parameter sliders display the destination values. States and
glide time travel with a moved or copied slot and save in projects and user presets.

Effect and Master transitions: 10 ms–60 min. Slot Gain: -12 to +12 dB. FX Feedback:
0–135%.

**MASTER FX** bypasses the live pedalboard and Fallout together, including Fallout's
feedback, over the Master transition time. It preserves settings and modulation
clocks. In matrix mode, dry sound requires a separate connection. Bypass cannot
remove effects printed into Sister's tape. With Sister off, POST slots can still
process routed sources; PRE/head placements require Sister.

## Fallout

Works with Sister powered on or off, before POST slots. Enable both its FALLOUT
switch and MASTER FX to hear it. Feedback returns to Sister's write when powered,
or through the bounded ordinary playback return when Sister is off.

| Section | Controls/function |
| --- | --- |
| Main | Mix, Feedback, Noise type/level |
| Drop | random amplitude failure and rate |
| Pan | smoothed random position and rate |
| Skip | buffer loop span and rate |
| Bit | sample hold, bit depth, rate |
| Pitch | discrete ratio, ramp, event rate |
| Transitions | Preset, Parts, Master; each 10 ms–60 min |
| LFO | sine, 1 cycle/hour–10 Hz, symmetric depth |
| Rise | Saw or 1-Shot, 1 second–4 hours |
| Retrigger | restart every Rise target together |

MOD targets: Mix, Feedback, Noise, Drop Rate, Pan Rate, Skip Span/Rate, Bit
Sample/Depth/Rate, Pitch Ratio/Ramp/Rate. `L` assigns LFO; `R` assigns Rise.

## Routing matrix (F9)

Default: **tiles/tracks + FM + Live Link → Main → EQ → limiter → OUT 1/2**.
External inputs/effect sends start disconnected. Processor returns feed Main.

| Action | Control |
| --- | --- |
| Open/close | F9; tile/track-header right-click selects that source; Escape closes |
| Connect/disconnect | Left-click cell; new connection 0 dB |
| Inspect without toggling | Right-click cell |
| Connection level | Drag/wheel Level label or slider: 1 dB; Shift: 0.1 dB |
| Level reset | Right-click Level: 0 dB; may connect an unpatched cell; feedback capped at −6 dB |
| All sends from one row | Drag/wheel Row Pan label or slider: 5 points; Shift: 1 |
| Pan reset | Right-click Row Pan: 0 (center) |
| Mono source / single speaker | Mono sums before pan; full pan targets one side of a pair |
| Track ownership | Use Tile inherits tile routes; Use Track enables independent track controls |
| Scroll | Wheel over grid; Ctrl+wheel connected cell adjusts level |
| Hardware naming | Middle-click IN row/OUT column or Name I/O; blinking caret; Enter saves/Escape cancels |
| Clear All | Remove every connection across all filters/pages; matrix active and silent |
| Reset to Default | Restore normal stereo, track ownership, centered pan/stereo; preserve names |
| Feedback / Cut Feedback | Enable explicit 64-sample delayed loop edges (−6 dB maximum) / remove them |

Green marks beside rows = source activity; beneath columns = arriving audio;
beneath checked cells = sends. Amber indicates feedback. These softly fading
marks are not calibrated meters; disconnected/unavailable paths stay dark.
**N/A** means that hardware channel is not open; the saved route remains silent.
**MATRIX LIVE** indicates active routing; clicking it does not switch audio.
Original / Edited performs A/B listening. It is not a patch-state sequencer.

For a series Vulture loop: **Main → OUT 3/4 → hardware → IN 5/6 → EQ → limiter →
OUT 1/2**; disconnect Main → EQ to avoid parallel dry audio. For Terra, connect
its input row to each desired processor/output. Each processor remains one
shared instance. See [Routing Matrix](ROUTING_MATRIX.md).

TSR saves include routing, levels, row pan/mono and hardware names. Keep the
whole project folder. Use Matrix imports supported serial chains without changing
their sound; unsupported setups remain unchanged with an explanation. Imported
MIX rows retain their dry/wet settings. Legacy projects retain the old path until Use Matrix,
Clear All or Reset to Default is selected. Legacy serial order, Router
Performance, Insert assignments and Sister source switches are inactive in the
matrix. [Legacy reference](LEGACY_ROUTING.md).

## Ambisonics output

**CFG → SPEAKER SETUP** sets the active count (up to 16), names and hardware outputs.
Inactive SPK columns are hidden; saved routes return when reactivated.
**F9 → AMBISONICS** / **Ctrl+F9** opens Field / Speakers / Motion. Send selected
sources to the Ambisonics destination, choose 3–16 active speakers and enable it.
Direct SPK routes and the decoded field can share speakers and play together.
Muting Ambisonics leaves direct routes playing. [Setup and controls](AMBISONICS.md).

## Final output

Default path: Main → Master EQ → linked limiter → OUT 1/2; OUT gain and the final
hardware guard apply at the device. Matrix connections can bypass EQ/limiter nodes.
FILE OUT records OUT 1/2 before the added SPK/Ambisonics layers and final hardware
guard, not the sum of all outputs.

Click **EQ** in either window for Master / Room EQ and the limiter toggle.
Hover its controls for 600 ms to see help in the bottom status line.
Five bands; Bell / Low Shelf / High Shelf / High Pass / Low Pass / Notch.
Drag a node for frequency/gain; wheel for Q; Shift makes node edits finer.
Selected-band sliders show exact values. Gain ±12 dB; Q 0.30–8.00; passes 12 dB/oct.
The five buttons toggle band bypass; Ctrl-click solos one band's EQ, repeat to
restore previous bypass states. Nodes select the editor independently. ON / BYPASS /
SOLO / SKIP distinguish saved bypass from bands temporarily excluded by solo.
Right-click a node for zero gain, middle-click for band bypass. Type cycles with
left/right click. Global EQ bypass retains settings; RESET requires confirmation.
QWERTY/ARP keep playing; Space stops, Escape closes. MIDI learn supports the three
band sliders and EQ bypass. Project/session state includes EQ; sound presets preserve it.

| Readout | Meaning |
| --- | --- |
| EQ | opens Master / Room EQ |
| GR 0.0 | no current gain reduction |
| GR-x.x | limiter reducing by x.x dB |
| LIM OFF | limiter bypassed |

OUT is after the limiter. Lower pre-limiter stages to reduce gain reduction.

## Windows audio

| Setting/state | Meaning |
| --- | --- |
| Backend Auto | recommended; SDL chooses the Windows backend |
| Backend WASAPI | Windows shared-mode audio; SAVE CONFIG applies in place |
| Backend DirectSound | Compatibility backend; SAVE CONFIG applies in place |
| Backend ASIO | One 64-bit duplex driver; choose driver and buffer, then SAVE CONFIG |
| INPUT/OUTPUT RANGE | FIRST/LAST physical channel numbers; ALL follows the device; SAVE CONFIG applies |
| REC | recording input mode, independent of the enabled I/O range |
| SPEAKER SETUP | active count, names and output mapping; only available speakers appear in Matrix |
| Input/Output SYSTEM DEFAULT | deliberate use of the current system default |
| active | configured endpoint is open |
| closed capture | normal when EXT, external REC, and input monitoring are idle |
| lost / retry-pending | configured endpoint unavailable; no silent substitution |
| fallback-active | system-default output was explicitly approved for this session |

Capture loss leaves tiles, FM, audition, and internal Sister audio available. Output
loss leaves the application responsive. Reconnect the configured endpoint or select a
new one in CONFIG. Finish/cancel recording before changes. Backend/driver/buffer
changes briefly stop audio and reopen devices without closing the app. Failed
changes attempt rollback and stay unsaved. ASIO driver selection links INPUT and
OUTPUT immediately. For other SDL backends, save to activate the backend, reopen
CFG and choose its devices, then save again. F12 shows actual rate/frames/channels.
Driver sharing rules still apply. [ASIO setup](ASIO_AUDIO.md).

## Files and folders

| Item | Contains | Portable rule |
| --- | --- | --- |
| `.tsr` | complete editable project/page state | keep inside its named project folder |
| `samples/` | extractable 16-bit PCM WAV copies | move with the project folder |
| `project-data/` | additional pages, REC BANK, and Mosaic | move with the project folder |
| `project-data/mosaic.tsm` | event layout, notes, regions, loop/mute/solo/repeat settings | move with the project folder |
| `project-data/mosaic-000.wav`, etc. | shared event audio versions, lossless 32-bit float | move with the project folder |
| `sister-state.ini` | Sister/FX/Prism, EQ, routing graph and hardware names | move with the project folder |
| `project-data/sister-tracker.tst` | TrackSister score, recorded volumes, routes and editor state | move with the project folder |
| `manifest.txt` | collection map | move with the project folder |
| `.tsp` | processing recipe, no audio | standalone |
| `.wav` | ordinary audio export/capture | standalone |
| `.flac`, `.mp3`, `.ogg` | automatically decoded import audio | standalone |
| any other non-project file | raw-data import source | standalone |
| `Captures/` | immutable 32-bit float performance archive | intentionally outside projects |

Saving `Name.tsr` creates the movable folder `Name/`. Share or back up that whole folder.

## File browser

| Control | Action |
| --- | --- |
| Locations / Ctrl+L | Choose a drive or mounted share, or type or paste a folder path |
| Up/Down | Move selection |
| Page Up/Page Down | Move by page |
| Home/End | First/last entry |
| Enter/double-click | Open/accept |
| Space in LOAD's file list | Start/stop auditioning the selected audio file without importing it |
| Backspace | Parent directory when file list owns focus |
| Escape | Stop a browser audition/decode first; otherwise cancel the current browser action |

On Windows, choose a mapped drive or enter a UNC folder such as
`\\server\share\modules`. On Linux, Locations lists mounted SMB and NFS
shares and desktop mounts opened through a file manager such as Thunar.
Connect the share in the file manager first if it needs a login, then reopen
Locations. Double-click the folder or press Enter, then open the MOD or XM
from the file list. Escape returns to the previous list.

Save and Export append the proper extension. Replacing a file requires a deliberate
confirmation.

Filenames and paths display their actual letter case. Filename and folder-name
fields accept spaces normally. Browser audition supports recognized audio;
double-click raw data to configure it in Preview. Changing selection or leaving
the browser stops the audition.

**Export selected WAV** starts with the selected tile's name, including a custom
tile rename. It keeps a single `.wav` extension and substitutes filename-safe
characters where needed. You can edit the suggested name before saving.

![Selected tile name in the WAV export dialog](images/export-tile-filename.png)

## Safety

- Space controls the active audition; in Mosaic it plays/pauses the arrangement.
- Mosaic STOP stops at the current position. Double-click STOP returns to the start without stopping shared DSP. Shift+Backspace is the deliberate DSP panic/reset in Mosaic, FX Canvas and the routing matrix outside text and modal editors.
- Escape cancels the active gesture or dialog.
- Keep the limiter on during feedback and Extreme exploration.
- Lower Sister/FX/Fallout levels before the limiter when GR is excessive.
- Use headphones for microphone monitoring.
- Sister Capture refuses a destination that is also a live Sister source.

### Direct output recording

| Control | Action |
| --- | --- |
| **REC FILE** above the virtual keyboard | Record tile or FM playing; remains accessible with FM open |
| **REC FILE** in the bottom-right footer | Start/stop output recording from any main-window workspace, including CDP Portal and Mosaic |
| **PLAY ON SEL** above the sample bank | On: click to audition/release; off: select for editing without changing tile playback. Defaults on each session |
| **REC FILE** in the Mosaic header | Operate that same final stereo output recorder |
| **REC FILE** on the FX/pedalboard page | Record the final stereo master output, including effects; works with Sister power off |
| `Ctrl+Shift+F` in the main window | Start/stop the output file from any main-window panel |

Recording continues through workspace changes and event editing. Click the active
recording button again to finish the timestamped file in `Captures/`; Mosaic keeps
playing. Stop the arrangement first and record its effects tails if desired. The
file contains the routed OUT 1/2 signal and OUT gain, before the hardware guard;
other physical outputs are not summed into it. It needs no tile destination or powered Sister.
| **STOP FILE** in the recording footer | Finish the WAV and keep playback running |
| QWERTY on the canvas | Up to five simultaneous notes; newest voice supplies the playhead |

Files go to `Captures/TAPESISTER-OUT_...wav`. The timer and recording border stay
visible when opening other main-window panels. Sister Machine and effects can
remain off; the recording follows the final audible output.

The FX page's dedicated button changes to **STOP FILE** while recording and
**FILE WAIT** while finishing. Its existing footer shows recording duration.
This button leaves the tap, mono/stereo and tile-destination selectors unchanged.

![Direct master-output recording from the FX page](images/fx-record-file.png)

## Keyboard playback and loop modes

**ARP** opens the keyboard arpeggiator: select up to 24 pitches with EDIT on or
Ctrl-click, choose UP/DOWN/UP-DOWN/ORDER/RANDOM, then PLAY. Teal keys are selected;
gold follows the current gated step. STEP spans 30 ms–1 hour; GATE spans 5–100%.
Both update live. Turn EDIT off to play alongside it. **Shift+Space** controls the configured Performance Transport group (ARP only
by default); ARP STOP always releases only the sequence. Selecting
a new tile keeps its notes and timing running with the new sound, without launching
a separate tile layer. FROM HELD copies the current QWERTY chord. Selection/settings last for
the session. See [Keyboard arpeggio and sequencing](KEYBOARD_SEQUENCE.md).
Hover ARP controls for 600 ms to see their help in the bottom status line.

The virtual keyboard shares **HOLD** between tile and FM playing. Arm HOLD before
playing to latch/repeat notes; click again or press Space to release. Ordinary
clicks/QWERTY/MIDI never arm HOLD. Shift-click toggles one chord note. Sustain
controls key-up; LOOP or saved loop points control repetition.
After changing octave or keyboard range, release a held pitch by clicking its
currently lit key. Held notes remain releasable when switching tile/FM/Sister routes.

The loop MODE button now also offers **START FWD**, **START REV**, and
**START P-P**: play from the sample beginning, then remain inside the saved loop.
[Playback and loop modes](PLAYBACK_LOOPS.md) explains all six choices and TapeHead
compatibility. Zoomed waveforms now connect adjacent sample columns; at high zoom
they draw a continuous line through the sample values.

### FM Unison

Open FM with **Shift+grave**, shape voice 1, then toggle **UNISON** on. Nine detuned
voices and three lower voices sound together. **VOICES 1–6 / 7–12** switches controls;
**Shift+wheel** adjusts pitch by one cent. Toggle off to restore the original source.
APPLY saves the active sound and original source with the tile. Edits render in
the background (**UPDATING**); quiet settings replace the old audio and waveform.
Unison off restores even a silent original. A deleted or different source does
not inherit the previous tile's parked FM patch.

### Mosaic loop range

- **Click a marker, then REPEAT:** select and loop to the next marker in time, or the arrangement end.
- **Click a marker, then Shift-click another:** select the range between them; REPEAT loops that range.
- **Shift-drag ruler:** select time; drag either handle to resize.
- **Shift+L:** set range from selected cards; **L / REPEAT:** toggle looping.
- **Double-click ruler:** exact start/end seconds; Tab switches, Ctrl+A clears a
  field, Enter applies, Escape cancels.
- **Right-click highlighted range:** clear it; Repeat then uses the whole arrangement.
- **Space:** play/pause. Range edits support Undo/Redo and save with the project.
  Escape or focus loss cancels an unfinished drag. Card selection stays independent.

### Mosaic volume lane

**Shift+V** or the far-right **− / +** box hides/shows the volume lane and expands
the canvas. Its envelope stays active. **LOOPS > ADVANCED > MOSAIC ENVELOPE**
sets all loop cards to **BYPASS** (default) or **FOLLOW**, with smooth transitions.
Follow holds the current envelope level when the main playhead pauses.

Left-drag in the right-side lane to draw volume. **R** resets, **S** smooths, the top
arrow matches start to end, **V** matches end to start, and **/** makes a ramp.
REPEAT links endpoint levels. The curve scales with the arrangement length.
Ctrl+Z / Ctrl+Y undo/redo; Escape cancels the current stroke.

### Prism

- **Tab**, then page cycle: Tape → FX → Fallout → **Prism** → Tape.
- **PRISM ON/OFF**: smoothed insert bypass. **Mode** cycles Supersaw, Ensemble, Harmonic, Fifths, Octaves, Cluster and 31-TET.
- **Lenses** 2–24 (default 12); wheel changes one lens. Spread/Drift 0–200%, Body 0–300%,
  Dry Level 0–200%; Focus, Stereo, Wet and Color 0–100%. **Output** trims the wet sum from −12 to +12 dB.
- Click a number in the **01–24 strip** to select an overlapping lens. Numbers
  also accept mute/solo, wheel trim and right-click reset.
- Drag hollow ray points up/down for individual pitch, left/right for pan.
  Wheel trims −24 to +12 dB (Shift-wheel: fine); brightness shows lens level.
  Shift-click mutes, Ctrl-click solos. Right-click resets one lens; right-click
  the mode/preset name restores all lenses to stock. Escape undoes a drag. Full Focus closes
  pitch spread, including hand edits; lens 01 remains the body anchor.
- **01 BODY** is the clean anchor within the wet sum; wheel/Body control it.
  **Dry Level** controls the separate original lane and reaches silence at Wet 100.
- Click either large glass lens/name for the next shape; right-click for previous.
  Convex/concave/meniscus combinations remap pitch; the output glass also remaps pan.
  **Color** blends their filtering, phase or saturation into shifted voices.
- Tape POWER off: ordinary sound and enabled external monitoring → Prism → FX.
- Tape POWER on: selected sources → Prism → PRE FX → tape. DRY 100 / WET 0 monitors
  the direct Prism input; raise Sister WET for heads.
- **REC FILE** captures final stereo OUT. **Ctrl+Shift+M** learns controls.
- [Prism guide and measured performance](PRISM.md).

### Prism Morph Matrix

- **MATRIX >**: 64 cells referencing the same A–Z bank. Wheel/left/right-click
  cycles a cell; middle clears to HOLD; Shift-click sets the sequence end.
- **PLAY**, **STOP/RESET**, **LOOP**, **LENGTH**. STEP is the stay after reaching a state;
  MORPH is the full A-to-B travel time. Both default to four minutes: eight
  minutes total per populated cell. Morph spans 0.05s–60min; Step spans 0–60min
  (right-click for no hold). Neither caps the other. Each timer updates its active
  phase immediately; no Reset needed.
- Click a bank letter to edit a draft while playback continues. **SAVE letter**
  updates its next visit; the current transition stays intact.
- **< PRISM** returns without stopping. Manual fader/CAP takes over; STOP keeps
  the exact blend. Blank or missing states hold. Saved setups load stopped.
- [Controls, screenshot, persistence and validation](PRISM_MORPH_MATRIX.md).

### Prism performance additions

- **PRESETS**: Prism-only Save New; Shift-Save overwrites; arrows audition sounds
  while retaining A–Z. Shift-click an arrow/name restores the full saved setup.
  New rolls fresh; Vary develops; six lock buttons preserve groups. A recalled
  endpoint remains editable through New/Vary and browsing; click CAP to save it.
- **PERFORM A–Z**: hover CAP or TO and wheel to browse silently. Click an empty
  CAP to capture; click a pending saved letter on the silent end to confirm/morph.
  Escape cancels the choice. Right-click CAP recalls for editing; left-click that
  CAP saves the edits. Middle-click clears its letter and unlocks editing, retaining
  all others. Right-click an empty CAP to edit it without recalling a preset.
  The fader/MIDI controls the selected pair; TO uses TIME; the fader takes over.
- **SEQ EDIT + Ctrl-click strip**: append/remove ordered members. SEQ ON plays only
  those members in turn; nonmembers sustain. RESET restarts; CLEAR empties.
- **Up/Down**: ±1 cent; **Shift-Up/Down**: ±1 semitone; **Ctrl+Shift-Up/Down**: ±1 octave.
- **Left/Right**: ±0.01 audible pan; **Shift-Left/Right**: ±0.10;
  **Ctrl+Shift-Left/Right**: hard left/right, including through narrowing glass.
  **GROUP OCT**: whole wet group ±3 octaves. **RATE**: 0.005–40 Hz drift control.
- **CAP colors**: gray EMPTY, green READY, blue EDIT, amber CHANGED (uncaptured edits).
  Amber **CHOOSE** awaits confirmation. Purple **C/L MORPH - SOUND LOCKED** marks performance; right-click CAP to edit.
- **Hover help**: blue text above the bottom capture row explains each control.
  Compact **SUSTAIN** and **REC FILE** sit beside the GR readout; RESET/CLEAR on
  PERFORM affect the sequencer, preserving A–Z.
- **SNAP**: Free / Semitone / 50 Cent / 31-TET for mouse dragging.
- **Nebula at SOURCE/OUT**: coherent amber/gold input; dispersed blue/cyan/violet/magenta output.
  PRISM ON plays one brief transformation, then subtle ambient motion. Sound
  controls and active A–Z/Matrix transitions shape the field behind the optics.
  INI `[Prism]`: `prism_zoya_pose=nebula` (default) or `off`; edit while closed,
  then restart. Legacy `meditation`/`standing` values migrate to `nebula`.
  `off` leaves audio and optical controls active. [Details](PRISM_ZOYA.md).
- **DRAW**: each stroke replaces the previous envelope in its drawn region,
  with recoverable zeroed sections and ordinary undo/redo. Current saves use TSR38.

### JACK and device discovery

- Linux: CFG → BACKEND → JACK, SAVE CONFIG; select TapeSister Master/Input in CFG and save again if needed. No app restart. Patch matrix IN/OUT pairs and connect JACK ports in the patchbay; dedicated Insert endpoints belong to legacy routing.
- CFG SCAN / Insert RESCAN refresh device lists. General buffers include 128 frames; JACK follows its server.
- [Full setup and diagnostics](JACK_AUDIO.md), including REAPER/SunVox and both sides of Insert.

### Matrix and performance workflow

| Action | Control |
| --- | --- |
| Select Matrix source rows | Ctrl-click separately; Shift-click a range |
| Route selected rows together | Click destination header or a selected row's cell |
| Matrix undo / redo | Buttons, Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z in Matrix |
| Compare routing | Original / Edited; Matrix Live is status only |
| Restore original routing | Restore, then confirm; restore is undoable |
| Route Mosaic independently | Mosaic bus row; Mosaic filter for custom card routes |
| Return cards to Mosaic bus | Select cards, then To Mosaic Bus at bottom right |
| Lower keyboard tiles without lowering backing | F11 → Live Tiles gain |
| Edit tile/card EQ | EQ beside S/M/R/L; Space auditions; Apply or Cancel |
| Choose transport group | CFG → Transport, F11, or Ctrl+Shift+Space |
| Play/stop selected transport group | Shift+Space; Space remains workspace-local |

See [Canvas EQ](CANVAS_EQ.md), [Performance Transport](PERFORMANCE_TRANSPORT.md),
and [Matrix editing](ROUTING_MATRIX.md#selection-undo-and-ab).

### Performance mixer shortcuts

- **F11** or **Ctrl+Shift+Space**: open Performance Transport (**Alt+F11** toggles fullscreen).
- **Shift+Space**: play/pause the checked group; Return to Start explicitly rewinds TrackSister and Mosaic.
- Each channel has Play/Stop/Home and a gain fader; double/right-click gain for 0 dB.
- **ARP Clock**: Local or TrackSister 1/4, 1/8, 1/16; Mosaic keeps its tape speed.
- **Always on Top** and mixer settings save with the project.
- **Double-click a TrackSister tile**: open that tile's canvas; **F10** returns.

The main canvas footer shows the current project filename beside Undo and gain
reduction. `*` means unsaved changes. Long names are shortened there; the window
title keeps the full filename in every workspace.

### Impermanent Mandala visualizer

F11 → **VISUALIZE** opens the independent audio-reactive mandala. In that window:
**F** fullscreen, **D** next display, **Q** quality, **Space** freeze, **Esc** exit
fullscreen/close, **I** diagnostics. Pointer movement reveals controls. Project
seed, symmetry and evolution controls are in Performance Transport. **F11 →
EDIT VISUALIZER** opens live palette/shape controls: Bleed and Soak, TapeSister
Gold and the three original palettes, custom RGB/hex colors, five shape choices,
density, size, motion and trails. Undo/redo and Revert Opening support experiments;
save the project to retain the appearance. Done/Close keeps edits.
Closing/freeze never controls musical playback. See [the visualizer guide](IMPERMANENT_MANDALA.md).

The visualizer editor’s **VIDEO** tab accepts local video and offers pause, restart,
loop, blend, zoom, rotation and audio response. Video sound is off.
See [Video through the mandala](MANDALA_VIDEO.md).

## Save and reopen

Save records the Canvas/Mosaic/TrackSister view, including Mosaic scroll, zoom,
card selection and paused playhead position. See [PROJECT_SAVE_STATE.md](PROJECT_SAVE_STATE.md)
for older flat-TSR migration and save/open verification.

Mosaic **Ctrl+Shift+V** or right-clicking empty canvas space places a video change object. Drop a file/folder, right-click to
choose random starts and cuts/dissolves, and Ctrl+R to scatter copies. In the
visualizer VIDEO tab, **MANDALA OFF** shows clean footage. See
[Mosaic video](MOSAIC_VIDEO.md).
