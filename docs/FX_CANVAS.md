# FX Canvas

The canvas opens maximized with a normal title bar. **Alt+Enter** or **Alt+F11**
toggles fullscreen in the focused window. **F2** opens a compact, draggable
name/color editor, always on top by default. It initially opens beside the card
and keeps your chosen position during the session. Apply commits one undoable
change; Cancel, Escape, or its title-bar close discards the edit.

Open **Mosaic → FX CANVAS** or press **F9** or **Shift+F9**. **Routing** opens
the routing page in the existing inspector. **Sources** reveals individual
tile and track sources. Opening this window leaves the saved signal path in
place. **Use Saved Chain** imports supported legacy routing.
See [Adding effects](DYNAMIC_FX.md) for the new routing controls and project compatibility.

The canvas contains effect instances and input/output endpoints. Samples,
TrackSister patterns and generators continue to live in their existing editors.
Mosaic Bus, TrackSister Bus and Live Tile Bus represent their ordinary audio;
explicit tile/track/card routing overrides appear as individual endpoints.
Inherited track-to-tile routing remains visible under **Routing**.

For timed routing, drag [live input cards](MOSAIC.md#live-input-cards) into
Mosaic. Each appears as a separate source in FX Canvas, even before it is
patched. Connect **IN 1/2 A** and **IN 1/2 B** to different effects and
overlap them on the timeline. These patches open the input. Leave the plain
hardware **IN 1/2** row disconnected unless you want a continuous path.
**LIVE TILES** and **FROM CARD** can supply a performance or one looping
phrase in place of a physical input.

For a [timed dry path](MOSAIC.md#crossfade-between-fully-wet-and-dry),
connect **IN 1/2 D** directly to Main. You can also double-click the
unpatched card in Mosaic and choose **DRY TO MAIN → APPLY**. Both actions
create the same cable. To remove an old continuous dry feed, select only
the plain **IN 1/2 → Main** cable and press **Delete**.

Double-click the incoming card in Mosaic to [draw the crossfade](MOSAIC.md#timeline-routing).
PRE controls what enters an effect. POST controls the entire return of the
directly connected numbered effect. Give each POST path a dedicated board
and keep unrelated cables off its input. The FX Canvas detail shows the
effective mode. A shared destination on the same canvas falls back to PRE.

- Drag an output port on the right of a node to an input port on the left.
  Every destination sums its incoming connections. Fan out to multiple effects
  for parallel branches and reconnect their outputs to combine them.
- Input and output squares follow their card's color, including custom colors
  and bypass dimming. The lower input is the sidechain; its cable is purple.
  Existing delayed feedback
  edges are amber. Use **Routing** to enable or cut feedback.
- Click a cable to select it. **Plain wheel always zooms the outer canvas**,
  inside the graph; over an inspector parameter it edits that parameter. It never changes a cable gain. **Shift+wheel**
  adjusts selected cables together by 0.5 dB per step. The group stops at the
  first gain limit to preserve its balance (subject to integer gain rounding).
  Delayed feedback cables retain their lower safety ceiling. X or Delete removes
  only the explicitly selected cables and added effects.
- To change existing connections, select cables and **Ctrl+Shift-click the new
  destination**. Their source endpoints, individual gains, and colors are kept;
  the cards' other sends and the old destination's downstream chain stay intact.
  The entire reroute is one undo step. Click the lower input to move to a
  compressor sidechain; clicking the card body uses its main input. With cables
  selected, this gesture moves those cables even in a mixed card/cable selection.
  With only source cards selected, it adds connections as before.
- Press **I** or click **INSPECTOR − / +** to hide or show the right-hand
  inspector. The graph expands into the free space. Reopening restores the
  divider width, selected card and parameter page.
- Select an added effect to show its parameters in the inspector. All four Meta FX macros are available in
  the inspector. Sliders release on mouse-up, including outside their controls. Filter also opens its complete editor on double-click. Fixed processors
  retain their existing editors. **Routing** exposes their ordinary routing controls.
- Drag selected nodes to organize them together. Middle-drag pans; wheel zooms
  around the pointer. **Z** frames selected nodes; **Shift+Z**, FIT or Home frames
  the whole graph. Fit includes all endpoints and can zoom below 20%.
  **G** moves the selected modules with the pointer; **S** resizes each card
  and its lettering. With **SNAP TOP**, the upper-left corner stays on the
  fixed 16-unit canvas grid as the card grows. Right-click the Snap button for
  **SNAP MID** to align the left edge and the main audio ports instead. The
  same grid is used at every zoom. Snapped widths span whole cells and heights
  span an even number, so all four edges, the main ports, and the sidechain
  port land on grid lines. As you drag one card, the status line measures the
  nearest facing edges on the left, right, above and below in canvas units.
  For an existing layout, select the cards and press **G**, then **Enter**
  to bring their positions and bounds onto the grid in place.
  Left-click Snap to turn it off, or hold Alt for a free move or centered resize.
  Move right/up to enlarge,
  left/down to shrink (25–400% of default size). Click or Enter confirms; Escape
  or right-click cancels. Losing focus or leaving the canvas cancels an active
  grab/resize. Ports and cables follow the resized geometry.
  Layout, card sizes, pan, zoom and cable style save with the project. Older
  projects without card sizes load at the default size.
  View edits are undoable and never reset processor histories. The project stores processor and I/O positions, plus up to 256 manually
  positioned track, tile or card sources. Additional sources occupy their own lane. Positions
  use stable effect identities so a replacement instance cannot inherit an old
  processor's placement.
- Every processor stays on the canvas, including a completely isolated effect
  or a chain disconnected from Main. Select a cable and press Delete to remove
  that one connection. You can leave any module unpatched. CLEAR CABLES removes all connections and can be undone. Open and named interface
  ports are available to patch. Closed output ports say N/A.
- Use Undo/Redo or Ctrl+Z/Ctrl+Y. Audition keys pass through
  to the instrument. MOSAIC / CLOSE returns to Mosaic without stopping audio.
- **F10** opens TrackSister and returns to the workspace that opened it on the
  next press, including FX Canvas. **Ctrl+S** keeps FX Canvas open: the existing
  save browser, overwrite confirmation and progress appear over the graph.

To hear a dry signal alongside reverb, route the reverb output to Main, select
the dry source cards, then **Alt+Shift-click the reverb**. A Mosaic card using
the Mosaic bus keeps that bus, including its level and downstream effects.
Projects saved with a bus plus parallel sends need this build or later to reopen.

## Consolidate and arrange

Right-click a card, cable, group rug, or empty canvas to open **Canvas actions**.
The menu offers consolidation, grouping, arrangement by name, type or color, name/color
editing, the palette editor, copy/paste, deletion, framing, undo/redo, and the
effect picker. Available actions show their shortcuts; unavailable actions are
dimmed. Right-clicking an already selected card keeps the multi-selection.
Right-clicking empty space also keeps the selection. Use the mouse or Up/Down
and Enter; Escape or clicking outside closes the menu without performing an action.
Middle-drag still pans, and double-clicking empty space still opens the effect picker.

**+ EFFECT** and **Ctrl+N** place new cards in clear space above Main Mix, Master EQ
and Limiter. The area fills in three columns, then grows upward. Adding from a
clicked position uses that point if it fits, or nearby clear space. Placement
checks the full size of existing cards across all movements, including input/output
cards and sources. The new card is selected and brought into view; existing cards
stay where they are.


**Ctrl+Z** undoes editing operations; **Ctrl+Y** or **Ctrl+Shift+Z** redoes them.
Zooming, panning, framing, and resizing the inspector do not enter edit history
or discard redo. Undo/redo keeps the current zoom and pan while restoring effect
settings, routing, card positions/sizes, colors, groups, and other edits. Plain
**Z** frames the selection and **Shift+Z** frames all cards.

**Select input cables** and **Select output cables** select the cables attached
directly to the selected cards. This includes sidechains and the inherited
Mosaic bus. The cables can then be recolored, moved, level-adjusted or deleted
using the usual cable controls.

On a card, **Select input cards** follows every upstream connection, while
**Select output cards** follows every downstream connection. Both follow branches,
sidechains, control links, and implicit Mosaic bus links, selecting each connected
card once and excluding the starting card. They switch to All Movements so connected
cards outside the movement filter are included. Feedback loops terminate safely;
cards in the loop can be both upstream and downstream. Selection changes no routing.

| Shortcut | Selected cards or selected group rug |
| --- | --- |
| **Ctrl+Shift+P** | Open the consolidate popup and choose Pedalboard or Meta FX. |
| **Ctrl+R** | Arrange on a regular grid by name, using natural alphanumeric order (2 before 10). |
| **Ctrl+Shift+R** | Arrange by card/effect type, then by name. |

The popup offers Pedalboard (native and SunVox effects, up to 20 stages), Meta FX
(up to eight native effects), and Cancel. Enter chooses Pedalboard; Escape or
closing the popup cancels without changing the selection or adding an undo step.
**Ctrl+Alt+P** remains the palette editor shortcut.

Consolidation follows cable order, regardless of selection order or placement.
All outside inputs must enter the first effect, and all outside outputs must
leave the last effect. Internal cables must have unity gain and neutral pan and
width. Multiple sources entering the first effect and multiple outputs leaving
the last are supported. Inputs and output gains, effect settings, bypass states,
and boundary cable colors are retained. Double-click the new card to edit it;
Ctrl+Z restores the original cards and connections. As with replacing an effect,
the new container constructs fresh DSP history; existing reverb/delay tails are
not transferred into its children.

A failed consolidation displays a notification explaining the reason and leaves
the patch unchanged. Separate inputs, parallel branches, intermediate sends,
feedback, sidechains, external modulation mappings, compressors, and nested racks
cannot be represented by these serial containers. Meta FX also cannot retain
SunVox effects, captured transient/filter states or filter locks; use a Pedalboard
for those native states or SunVox chains. Pedalboard storage holds up to 20 stages.
Pedalboard stages share a bypass fade time; Meta FX stages use 12 ms fades.
Selections with incompatible fade times or filter MIDI mappings are rejected
with an explanation as well.

Right-click the selection and choose **Arrange cards**. Pick Vertical, Horizontal
or Grid, then Name, Type or Color. In Grid, scroll over Columns or use its plus
and minus buttons. Set **Edge gap** with its wheel or −/+ buttons. Each step
is 16 canvas units and zero places the borders together. In a grid the gap runs
between adjacent card edges within a row and between the bounds of successive
rows. With **SNAP MID**, the audio ports share a horizontal line in each row.
Separate groups also leave room for their rug borders. Click Arrange or press
Enter to commit. Escape cancels.
**Group matching cards** creates movable canvas groups for two or more cards
with the same name, type or displayed color. Cards with unique values stand alone.

Arrangement starts at the selection's top left and uses each card's actual
width and each row's tallest card. With snapping enabled, legacy free-size
cards adopt whole-cell bounds when you arrange them. Unselected objects stay
where they are. Each arrangement is one undo step and saves with the project.

## Negative Space

Earlier projects open at **Influence 100%**. Keeping that setting writes
the original card format. A lower setting stores a version 2 card and needs
a build with Influence. Save a copy if sharing with an earlier build.

Press **F9**, choose **+ Effect → Negative Space**, connect the right socket
to **OUT 1/2** and double-click the card. **Edit Carve** in the inspector
opens the same editor. Start with the output level low.

| Try this | A · upper socket | B · lower socket | What you hear |
| --- | --- | --- | --- |
| Generate a storm | Choose **Storm**, leave A empty | Choose **White** or **Pink** | Moving clusters of resonances in fresh stereo noise |
| Play noise with an instrument | Choose **Input** and patch a live input, tile or bus to A | Select a noise color | A controls the bands and their motion |
| Carve one recording out of another | Set **Input** and patch the shape into A | Select **External** and patch the material into B | Only the parts of B that the shape admits |
| Listen to the material | Choose **Open** | Choose any medium | The medium with the aperture open |

The default is **Input + White**. For the carved signal alone, use **Mix 100%**
and remove any separate dry cables from the sources to OUT. Lowering Mix
brings back A. Bypass passes A. External never substitutes noise for a missing
B. If the shape is rich in bass but the medium is a cymbal with no bass, those
lows will be missing. The amber marks show the aperture. The grey bars show
the available material and the green bars show what passes, before mix and
output gain. Noise colors run from bass-heavy Brown and Pink through White
to brighter Blue and Violet.

- **Influence** controls how much the shape removes from the medium.
  At 100% you hear the full carving. At 0% you hear the medium through the
  existing analysis window. At 50%, a band the shape would silence passes at
  half amplitude. The shape keeps listening as you move the slider, including
  while Freeze holds a mask. **Invert** reverses the shape before Influence.
  The amber display follows the resulting mask.
- To leave a little of a storm around a voice, keep **Mix** at 100%, select
  **Pink**, and lower **Influence** slowly to 80%. Noise can continue when A
  goes quiet. Choose **External** and connect B to use your own recording.
  An empty B stays silent. Lowering **Mix** brings the original A signal back.
- **Resolution** sets how narrowly the filter follows separate peaks.
  **Erosion** reduces that detail along the repeating curve. Raise Erosion
  to try the built-in swell or drag across the graph to draw. High points
  make the shape coarser. Drawing at zero depth turns Erosion fully up.
  **Reset** restores the swell. Set Erosion to zero for a fixed resolution.
  **Cycle** ranges from half a second to two minutes and runs on the audio
  clock. The Modulator can also move Resolution, Decay and Erosion.
- **Exposure** controls how quickly bands open. **Decay** leaves an imprint
  as the sound recedes. **Contrast** emphasizes stronger peaks as you turn it
  up. **Storm Root** moves the built-in resonances. Try 73 Hz with Pink,
  a 20-second cycle and a short, steep rise near the end of the curve.
- **Freeze** holds the current shape while the medium keeps moving.
  You can change medium, contrast and erosion during the hold. **Release**
  resumes analysis. Changing the shape source releases the hold. **Invert**
  opens the gaps, so a silent shape can pass the entire medium.
- Drag a slider, use the wheel, hold Shift for smaller wheel steps, or
  right-click a slider to restore its default. Escape returns to the canvas.

The wet path uses overlapping 2,048-sample Hann windows with a 512-sample hop.
At 48 kHz this gives about 43 ms of wet latency and 23.4 Hz between analysis
bins. Erosion widens the shape bands without changing the window or timing.
Very close frequencies can share a band. The external path scales B's complex
bins, preserving its stereo phase. The dry path stays immediate. Settings and
the 32 curve points travel with each card. Live analysis buffers and cycle
position start fresh on load. A saved freeze waits for the first audible shape.
Use a new project copy when sharing with an older build.

## Attraction and Where They Meet

Press **F9**, choose **+ Effect → Attraction**, patch the card to **OUT 1/2**
or a monitored chain and double-click the card. Start audio at a comfortable
level. The card opens on **Live Inputs** with the pull released.

1. Click **90 BPM** to recall the study. It selects **Study Pair**, sets
   A to 110 Hz and B to 111.50 Hz, and releases the pull. The tones line up
   1.5 times a second. Their difference creates the beat. Project tempo
   stays unchanged.
2. Click **Attract**. B glides toward A for 12 seconds. The beat slows
   through roughly 45 BPM halfway and disappears at unison. Watch the
   pitch traces and listen for the steady tone. **Release** fades back
   to the free pitches. Esc returns to the canvas and leaves audio running.
3. Set **Min Gap** to 0.50 Hz and attract again. The pulse settles at
   30 BPM. Choose **Both** to move the two pitches toward each other.
   **Pair A** and **Pair Gap** tune the two internal oscillators.
4. Choose **Live Inputs** to switch back to wired audio. Connect one
   steady note to the upper input (A) and a second to the lower diamond
   (B). Both inputs carry stereo audio. Remove parallel dry routes when
   listening in isolation. Leave room for the sum of the two signals.

**Interval** sets the desired pitch of B relative to A in semitones
(-12 to +12). **Range** limits how far B may start from that target in Hz.
**Min Gap** stops the approach short by the selected number of Hz and
leaves an already closer pair alone. **Strength** scales the correction.
**Glide** sets the time from 0.1 to 60 seconds. Drag, wheel, Shift+wheel
for fine steps or right-click to restore one setting. A Modulator can
drive Strength, Glide, Min Gap, Mix or Output. The live readout shows the
effective values, while the controls keep the saved settings.

**Carve** uses the relative phase to open the low, middle and high bands
at one, three and four times the beat. It fades away near unison and for
wide separations. **Mix** blends the processed result with the two wired
inputs. **Bypass** returns their unshifted sum and fades out the study
oscillators. The inspector also provides Output and Bypass Fade.

Use one stable fundamental per input, approximately 32–2000 Hz. The
tracker needs several similar periods before it engages. Missing or
unstable pitch releases the pull. Chords, transients, strong overtones
and noise can prevent a lock or make it follow a harmonic. The graph
shows the estimated wet pitches before Mix, Output and Bypass. It keeps
the last 16 seconds while the editor is open. Projects save the settings
and cabling. Reopening starts the glide again if Attract was engaged.

## Sample a passage's behavior

1. Select 50 ms to 60 seconds on the current Sample tile. Try two attacks
   followed by a long pause and a softer third hit. Without a selection,
   the sampler reads the whole tile if it fits.
2. In FX Canvas route another sound through an added effect. Add a
   **Modulator**, open it and select an unused lane. Click **SAMPLE BEHAVIOR**
   beside Parameter Assignments. The selection and its PCM stay intact.
3. **LISTEN** plays the displayed curve on a quiet 220 Hz guide through
   a preview voice. **ACCENTS** emphasizes attacks, **LEVEL** follows
   relative energy, **BALANCE** pans using the right channel's energy share.
   Silence and mono center the balance. **STOP** ends the guide only.
4. Drag the trim handles, **REVERSE** time or **INVERT** values. **RESET**
   restores the full selection. Cancel or Esc leaves the lane untouched.
   Use the left pair of arrows to choose an effect or pedal and the right
   pair to page through its available controls. Drag a graph onto a named
   parameter, for example **OUTPUT**. That installs a one-shot lane and
   retriggers the card. Use Ctrl+Z to undo the drop.
5. Play the second sound and **RETRIGGER**. Set **LOW** and **HIGH** for
   a safe range, then toggle the assignment's **ON** for comparison.
   Double the duration to stretch the gesture, adjust **SMOOTH**, switch
   to **LOOP** or drag the last points to give it another ending.
   Save the project to recall the points and the assignment.

On an assigned lane, the arrows browse its current destinations. Dropping
changes the shared curve for **all** assignments on that lane and keeps
their ranges. Use another lane for a separate gesture. Each parameter still
has a single owner. The sampler stores the committed curve, not the open
preview or a link to the original tile.

Analysis runs on demand on the controller with approximately 10 ms bins.
Accents use positive RMS changes above 8% of peak RMS with a short decay.
Each graph keeps the largest deviations from straight segments up to the
existing 64 points. Dense or very fast patterns can lose detail. Shorten
the selection for greater precision. The guide uses one preview voice
and at most 3.84 MB of fixed stereo storage. The existing 150 Hz audio
control path handles the result once dropped.

Run `ctest --test-dir build-pr -V -R 'behavior_tests|modulation_tests|modulation_controller_tests'`.
For a generated comparison set `TS_BEHAVIOR_TAKE` to a fresh WAV path
and run `tapesister_modulation_tests` directly. The first second plays a
110 Hz tone through the sampled level curve and the second bypasses it.
Run `tapesister --diagnostic-performance 6 behavior-keep` with a scratch
capture directory for a live KEEP of three generated accents on the guide.
No source recordings are required.

## Modulation curves

Choose **+ EFFECT → MODULATOR**, then double-click its card to open it; adding it keeps you on the canvas. Four curve lanes
open initially; **+ ADD LANE** expands the card to sixteen lanes. A lane can
control several parameters, each with its own low/high range. The card supports
64 assignments in total. Text entry shows a blinking caret and supports arrows, Home/End, Delete, and Ctrl+A. Curve and assignment edits use the shared canvas undo
history and save with the project.

![Native modulation editor](screenshots/fx-modulation.png)

| Control | Behavior |
| --- | --- |
| **DRAW** | Drag across the graph to draw a curve. Strokes interpolate between pointer events, preserve untouched sampled points, and include the release position. Audio publication is coalesced to UI frames and flushed on release. |
| **POINTS** | Drag a point; double-click empty graph space to insert one; right-click an interior point to remove it. |
| **SINE / TRI / SQUARE / RANDOM** | Replace the selected curve. Random uses the current point count. Square has editable, near-vertical edges. Generated points and the next random seed are saved, so loading never rolls a new shape. |
| **POINT COUNT − / +** | Immediately add or remove points on the current curve (2–64). The wheel also changes the count. The last detailed shape is retained: reducing to two points and increasing again recovers it. A new drawing stroke or generated shape becomes the new reference. |
| **SMOOTH** | Drag to round the transitions between points without overshooting their values. Shift-drag gives finer adjustment. |
| **LOOP / ONE SHOT** | Repeat the curve, or run once and hold its final value. Loop endpoints are joined when drawing, moving an endpoint, randomizing, or switching to Loop. |
| **FREE / TEMPO** | Set cycle duration in seconds (0.05–14,400) or quarter-note beats (1/16–1,024). Free timing also exposes **FREQ** in Hz (1/14,400–20); in **LINKED** mode frequency and seconds are reciprocal. **UNLINKED** keeps them independent: duration × frequency sets cycles across the visible window. Drag, wheel, or double-click either value; Shift gives finer adjustment. Shaded levels show their logarithmic position. Tempo follows F11's master tempo, including the tracker clock when it is the enabled master source. |
| **< M1 >** | Switch among the project’s Modulator instances without leaving this window. |
| **INFLUENCE** | Blend all assignments from their authored parameter values (0%) to the curve ranges (100%). Available in the FX inspector and as another Modulator’s destination. |
| **AUDIO KEY / A / R** | Blend an audio envelope into Influence. Connect audio to the lower input port and increase Audio Key; A/R control attack (1–1,000 ms) and release (10–10,000 ms). |
| **RETRIGGER** | Restart this card's lanes from their first point. Tempo timing controls duration; it does not quantize this command or automatically retrigger at markers. |
| **+ ASSIGN** | Choose an added effect or an individual pedal inside an added Pedalboard, then choose an available continuous parameter. |
| **LOW / HIGH** | Drag the value, use its slider, or scroll over it. Wheel steps are 1%; Shift+wheel uses 0.1%. Each endpoint moves independently. Inverting the endpoints reverses that assignment. Cutoff is shown in Hz and output in dB; other ranges use normalized percentages. |
| Assignment **ON / X** | Bypass or remove that assignment. Click its destination or parameter to change it. |
| Lane square / top **ON** | Bypass one lane or the entire card. Double-click a lane name to rename it. |
| **Esc / BACK** | Return to the window that opened the editor; Esc first cancels an open picker or text entry. |

The ordinary audio path goes through the effects. Dashed lilac cables are
parameter assignments. Adding or connecting a Modulator never opens its editor;
double-click its card to edit. Control cables support click/box selection,
right-click **Cable color**, and Delete; deleting one removes the assignments represented
by that cable. Shift+wheel changes audio cable gain, not control assignments.

The Modulator’s lower audio input is a detector only: it produces no audio
output. Audio Key defaults to 0%, preserving ordinary curve playback. At 100%,
silence removes the Modulator’s influence and a full-scale peak permits full
influence; intermediate levels scale it. The source may be another effect’s
output, including a transient shaper. Influence can also be assigned by another
Modulator. Control chains run in dependency order and direct/indirect control
loops are rejected. Audio detector feedback is causal through the envelope and
next control tick (up to about 6.7 ms at 48 kHz).

In unlinked free timing, generated templates repeat analytically. Editing points
or drawing captures the displayed window into the existing 64-point budget, so
individual cycles can differ. Dense generated patterns lose fine detail when
captured for drawing. Linking again preserves the current window in that same
point budget. Tempo mode keeps its existing beats-per-window behavior.

Inherited card-to-Mosaic-bus cables are selectable and deletable. Disconnecting
creates an explicit silent route, matching F9. Select cards and use **TO MOSAIC
BUS** in the inspector to restore bus routing; equivalent controls are available
for tracks and tiles. These operations share F9’s route data and undo history.

Supported targets include native pedal controls, continuous Character Filter
controls, added compressor controls, Meta FX macros, and host Mix/Output for
SunVox effects. SunVox's internal controllers, the fixed legacy Pedalboard,
and Fallout's internal modulation are outside this first version. Fallout keeps
its existing local LFO/envelope behavior. One external assignment owns each
parameter; already assigned parameters are omitted from the picker.

Assignments use stable effect and child-pedal identities, so moving a pedal
does not change its target. A deleted or replaced target remains visibly missing
and inactive until repaired or undone. Copying a selected Modulator together
with its targets reconnects the copies; copying it alone drops external links.
The authored parameter value remains intact and returns through the processor's
smoothing when its assignment is bypassed or removed.

Lanes advance on the audio clock when assigned to an enabled, awake effect.
Unassigned lanes and targets suspended by Gallery do not advance. A one-shot
holds its last value until retriggered; engine Stop freezes progression. Pause
keeps the existing tails/engine behavior. Closing the editor changes neither
the sound nor the clock. Control targets update at 150 Hz, independently of UI
redraws, with existing DSP smoothing; modulation does not rebuild the routing
graph or allocate memory in audio processing.

Validation includes native editor interaction and a captured SDL screenshot,
random-curve project round trips, stable pedal identities, missing targets,
bypass restoration, tempo/one-shot/sleep behavior, and sample-for-sample Matrix
span comparisons with modulation active. For a local DSP cost comparison, run
`tapesister_modulation_tests benchmark`; its eight neutral pedals/four lanes/eight
assignments exercise parameter publication and processing, not UI drawing or a
complete live project. Real cost also depends on the destination DSP.

Manual listening check: route a playing card through an added Pedalboard,
assign a slow curve to its Filter cutoff, invert a second assignment, and compare
lane/card bypass. Then save/reload, reorder the pedal, switch Gallery movements,
and use Pause/Stop and Retrigger while checking F12 and listening for clicks.

## Text labels

Ordinary box selection includes visible text labels and movement headings along with cards. Shift adds to the selection; G, S, drag, and Delete operate on the selected objects together. Ctrl-drag remains a cable-only selection. Escape cancels a box or movement; Undo/Redo restores grouped edits.

Press **T** at the pointer, or choose **TEXT LABEL** from the add menu (double-click
empty space, right-click then **Add effect**, or **+ EFFECT**). Type a label and press Enter to save.
**Shift+Enter** inserts a new line; Escape cancels. The editor supports arrow keys,
Home/End, Backspace/Delete, Ctrl+A and Ctrl+V. Labels accept up to 255 printable
ASCII characters, including line breaks, matching the canvas font.

Click a label to select it. Drag or **G** moves it; **S** resizes it (25–400%).
Click/Enter places a G/S edit; Escape/right-click cancels. **Double-click or F2**
edits the text. **X or Delete** removes the selected label. Labels have no audio
ports and deleting them cannot remove effects or cables. Up to 64 labels, their
positions and sizes save with the project; edits share the Matrix undo history.
They remain visible across movement filters so they can describe shared routing.

## Rug groups

Select cards and/or text, then **Ctrl+G** to create a lightly shaded rug.
This shortcut belongs to the focused window: in FX Canvas it groups objects;
in Mosaic it opens Gallery. If grouping is unavailable, Ctrl+G stays in FX Canvas.
Drag its title, border, or empty background to move every member, including
members hidden by a movement filter. Cards and labels remain individually
editable; their movement and scaling stay within the rug. **Alt+G** dissolves
the selected rug (or the rugs of selected members), retaining object positions.
Escape cancels a drag; Ctrl+Z restores a group edit.
Selections, deselection, and group color/opacity edits refresh immediately,
including when the cable geometry stays unchanged. The cable raster cache
tracks the rug background as well as its cables.

An object belongs to one rug. Regrouping selected objects transfers their
membership; rugs do not nest. They may overlap visually, with smaller rugs drawn
last and winning background/title hit tests. Shift-drag still box-selects inside
a rug, and Ctrl-drag selects cables. Right-click a rug and choose **Name / color**,
or select it and press F2,
for its name, color, and opacity. Empty rugs can be selected and ungrouped.

Up to 64 rugs and their memberships save with the project. Full project recall
preserves them. Pasted modules and modules imported from another project start
ungrouped to avoid adopting unrelated rug identities. Grouping has no effect on
audio routing, modulation ownership, or DSP processing.

![FX Canvas rug groups](screenshots/fx-canvas-groups.png)

## Pane widths

Drag the grip between the graph and inspector to resize the panes. Release to
keep the width, press Escape to cancel, or double-click the divider to reset it.
The position is saved with the project and survives closing/reopening the FX
window. Older projects use the original width.

Pane resizing keeps text size, graph zoom, pan and module positions unchanged.
The inspector's labels wrap and its sliders expand to use the space. Fit and
zoom operate within the resized graph. Pane width is separate from routing
Undo/Redo and A/B, and dragging the divider does not acquire the audio lock.
The inner Meta FX chain keeps its full-width view.

## Canvas controls and SunVox audit

Reviewed the official [SunVox manual](https://warmplace.ru/soft/sunvox/manual.php),
particularly **Control**, **Keyboard shortcuts**, and **Modules**. These desktop
editing gestures apply to the FX workspace; Z, Shift+Z and M follow Mosaic.

| Gesture | FX Canvas behavior |
|---|---|
| Double-click empty space | Effect picker; choosing a type places it at that world position |
| Right-click a card, cable, rug, or empty space | Open Canvas actions; Escape cancels |
| + EFFECT or Ctrl+N | Open the effect picker; Escape cancels |
| Left-drag empty space | Box-select intersecting modules |
| Shift+click | Add/remove a module or cable; mixed selections are supported |
| Ctrl+click a module | Also add/remove that module |
| Ctrl+left-drag empty canvas | Select cables crossing the box, including spline bends |
| Shift+box-select / Ctrl+Shift+box-select | Extend module / cable selection |
| Ctrl+A | Select all visible nodes, including endpoints |
| Drag a selected module | Move the selection together; release to place, Escape to cancel |
| G / S | Grab / resize selected modules; click or Enter confirms, Escape cancels |
| Ctrl+C / Ctrl+V | Copy / paste independent effects with settings and internal wiring |
| Shift+drag a module onto another | Connect/disconnect that route using Matrix validation |
| Alt+Shift+click destination | Add a unity send from each selected source card. Existing dry paths, sends and their levels are preserved. Clicking an existing connection again keeps its gain. |
| Ctrl+Shift+click destination | Move selected cables to its input; with only cards selected, connect every selected source. One undo reverses the whole operation |
| Drag output port to input port | Connect; the lower input port receives sidechain audio |
| Middle-drag / wheel | Pan / zoom around the pointer, regardless of cable selection |
| Shift+wheel | Adjust all selected cables by the same dB amount within gain limits |
| Z / Shift+Z | Frame selection / frame all |
| M | Bypass selected added effects; gray blocks remain patched |
| X / Delete / Backspace | Remove explicitly selected added effects and/or cables; fixed buses and endpoints are protected |
| Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z | Shared Matrix undo/redo |
| Double-click Meta FX | Enter its chain; Escape or BACK TO FX returns |
| F2 / right-click then Name / color | Edit name and color; with multiple selected cards, apply color to the selection with names disabled |
| F2 on selected cables / right-click then Cable color | Edit cable color, or the selected cable group; colors save with the project and support Undo/Redo |
| E (KEYS off) | Open/focus FX Canvas from Mosaic or an effect editor; press E again in FX Canvas to return to Mosaic |
| F | Toggle FLOW in the outer FX Canvas |
| Grave (backtick) in FX Canvas | Return directly to Mosaic |
| Escape in FX Canvas | Return to Mosaic; active gestures/dialogs cancel first |

Cable rerouting selects the moved cables at their new endpoints. Select only one
cable per source when moving to one input: two parallel cables cannot retain
independent gains/colors at the same endpoint. If a source already connects to
the new input, or the final graph would introduce a cycle, the entire move is
refused with an explanation and the existing routing stays intact. Existing
delayed feedback cables retain their delay and gain when moved between processor
inputs; bulk rerouting never inserts feedback delays or clamps cable gains.
Delete continues to disconnect the explicit selection directly.

Deleting an added effect asks **Retain links?** **Yes** connects its upstream
sources to its downstream destinations, including cards in other Gallery
movements. For example, samples → distortion → compressor becomes samples →
compressor. **No** disconnects the deleted effect's inputs and outputs; the
compressor's remaining chain stays connected. Cancel leaves the graph alone.
Only explicitly selected cables are deleted. Each confirmed operation is one
undo step. Retained cable gains multiply through the removed effect and add to
existing parallel links. Unsupported feedback rewrites or gains above the limit
are rejected atomically; choose No or Cancel instead.

Select an added FX card and use **REPLACE**, beside Remove in its parameter panel,
to choose another native, Meta or SunVox effect. Its identity, audio connections,
position, name, color and common mix/gain/bypass settings stay in place. The new
effect starts with its default type-specific settings. Compressor sidechain
inputs are removed when the new type has no sidechain; Undo restores them.
Fixed engine buses/processors are not replaceable cards.

Card properties offer a palette and RGB sliders. An empty name restores the
original source/type label; Reset restores the original label and automatic
type color. Names/colors are saved with the project and copied with effects.
They affect FX Canvas presentation, not sample filenames. Both card-name and
text-label editors show a blinking insertion cursor.

**Flow Color** in **Name / Color**, or **Flow color...** in the canvas menu,
sets one dot color across the project. **Reset** then **Apply** restores the
cable colors. **F** toggles the moving dots. Long active cables show more dots
so the direction stays visible when zoomed into the middle of a route. The dots
move slowly on screen at every zoom and additional dots fade in as you zoom in.

Delete protects fixed buses and hardware endpoints. Their selection still supports
positioning, resizing and framing. Cable selection does not select either endpoint.
Fixed processors retain their existing power controls.
Generators, sample editing and pattern operations remain in their source editors.

Copy/paste includes added effects, Meta FX racks, and SunVox instances. The copies
have new identities and independent DSP state, with the same saved parameters,
card sizes, internal audio/sidechain routes and explicitly delayed feedback edges.
Connections to anything outside the copied group are omitted. Fixed processors,
buses and hardware endpoints are not copied. Pasted modules are selected and
slightly offset; press G to place the branch. The whole paste or mixed deletion
is one undo step. If there is insufficient capacity, nothing is pasted. A copied
feedback branch requires Matrix feedback to be enabled in the destination project.

## Project routing and fresh sessions

Routing and added effects belong to the saved project. Quitting without saving
and restarting begins with default routing. Loading a saved project restores its
graph, effects, node positions, zoom and cable style. General settings saves no
longer write the live graph into `tapesister.ini`; startup also ignores graph data
from older settings files. Hardware port names and audio-device settings persist.
The standalone configuration codec remains compatible with existing files.

## Entering a Meta FX

Double-click a Meta FX node to enter its internal chain. The breadcrumb names
that rack; BACK TO FX or Escape returns to the outer graph. Its four macros can
be adjusted directly without replacing the running processors. Double-click a
stage or click RACK EDITOR for the complete stage, mapping, A/B, preset and file
controls. Existing `.tsmfx` files remain compatible.

This first internal view displays the existing eight-stage serial rack. Parallel
branches are fully supported on the outer canvas. Packaging arbitrary parallel
subgraphs, nested racks, and editing internal connection topology are subsequent
extensions; the canvas does not silently flatten a branched graph into a chain.

The canvas uses Mosaic's dark background, purple panels and colored module
accents. Audio cables are teal, sidechains purple, and delayed feedback amber.
Selected modules have an amber border; bypassed effects are gray. STRAIGHT /
SPLINES switches the cable path used for both drawing and selection.

Node titles wrap across two lines when space permits. The inspector shows the full
selected name or cable endpoints and level. Selecting a node emphasizes its cables;
selecting a cable highlights that path. The FX window draws its bitmap lettering
at the display resolution so small strokes remain visible on a laptop screen.

Cables and arrowheads also draw directly at the display resolution. Enlarging
the window gives curves finer detail instead of enlarging their stair steps.
Stroke width follows display density independently of canvas zoom; a narrow
antialiased edge surrounds the solid stroke without filtering the rest of the
interface. Direction arrows follow each curve, including returning connections.
Clicking retains the existing generous selection distance, and wire box
selection follows the same curve used for drawing. Meta FX chain cables and
selection outlines use the same fine strokes.
Quiet cables reuse their rendered image until the view or connections change.
[Rendering validation and performance notes](validation/fx-canvas-strokes.md)
describe the scaling checks and dense-graph benchmark.

The screenshots below are native application captures. The [laptop overview](screenshots/fx-canvas/laptop.png) shows the inspector and shortcuts at 1366 × 699 and 70% zoom.

![FX Canvas](screenshots/fx-canvas/canvas.png)
![Inside a Meta FX](screenshots/fx-canvas/inside.png)
![Mosaic access](screenshots/fx-canvas/mosaic.png)

## Texture processor levels

Resonator previously averaged six .35-excited combs, leaving its fully wet output
about 17 dB below the test input. A fixed **+12.04 dB wet makeup** follows that
network. Feedback, excitation, damping and dry/bypass behavior are unchanged.
This is a fixed calibration, not an adaptive gain rider or compressor.

Dispersion measures unity RMS at 100% wet after settling. Its dry/wet phase
interference is intentional, so no blanket boost is applied. The normal OUTPUT
control remains available.

Factory Meta FX presets now store visible makeup in their final stage's OUTPUT
control. New/cycled presets receive these trims; saved and custom rack controls
are loaded literally. Serial processing remains equivalent to the same individual
processors. Re-select a factory preset to get its revised output trim.

| Factory rack | Final-stage output trim |
|---|---:|
| Arc | 0 dB |
| Pale Cloud | +4 dB |
| Shimmer Ash | +2 dB |
| Iron Choir | +6 dB |
| Spring Dust | +5 dB |
| Glass Thread | +2 dB |
| Broken Halo | +4 dB |
| Slow Weather | +3 dB |
| Charcoal | 0 dB |
| Resonant Room | +5 dB |

`cmake --build BUILD --target tapesister_fx_gain_probe` builds a reproducible
noise/two-tone RMS and peak report: 48 kHz, ten seconds per condition, measured
across the final five seconds. This is signal-dependent calibration, not a claim
that all sources or macro settings have identical perceived loudness. The regular
Meta FX DSP gate checks steady broadband level, stereo isolation, bypass, preset
bounds, serial equivalence, persistence and lifecycle behavior.

## SunVox processing blocks

The SunVox editor's **BLOCK** button cycles through 64, 256 and 1024 frames.
256 is the default for a newly selected factory or imported patch. Each instance
saves its own choice; older projects without this setting retain 64 frames.
Audio Health lists the patch name and processing block for each SunVox instance.

| Block | Added delay per instance at 48 kHz | Use |
| --- | --- | --- |
| 64 | 1.33 ms | Low latency and exact legacy block behavior |
| 256 | 5.33 ms | Balanced CPU cost and response |
| 1024 | 21.33 ms | Heavy sustained processing where more latency is acceptable |

Larger blocks amortize SunVox graph traversal and module dispatch. They do not
change sample rate, effect quality settings, module count, or render audio ahead
of live input. Wet and dry/bypass are delayed together. Delay accumulates through
serial instances; parallel branches are not globally latency compensated.
Parameter and note changes are applied at the instance's next processing boundary.
Some patches can respond differently to block boundaries, so old project recall
is not silently migrated.

Changing BLOCK warms a replacement instance before the existing short lifecycle
crossfade, restarting its internal state/tail without an unfilled-buffer gap. Set this before a performance.
Undo/redo restores the setting. Projects using 256 or 1024 require this version
or newer; 64-frame instances omit the new save key and remain readable by the
previous SunVox integration.

The callback benchmark accepts an optional last `SUNVOX_BLOCK` argument (0 keeps
saved settings), with `-` for no PCM dump:

```sh
build/tapesister_audio_benchmark song.tsr 600 400 48000 1024 4 - 256
```

Compare 64, 256 and 1024 serially with the same project and device layout. The
headless fixture excludes UI/device scheduling; hardware stability must also be
checked with Audio Health during real playback.

Very large effect blocks with a much smaller device buffer concentrate work into
fewer callbacks. If callback peaks worsen, use a smaller effect block or a larger
device buffer. The initial Keter measurements are recorded in
[the validation data](validation/keter-live-fx.json).

## Live navigation and active sources

Gallery movement headings become editable text objects automatically when an
older project is first displayed in FX Canvas. Their initial names and positions
are retained. Double-click a heading or select it and press F2 to edit; drag or G
moves it, S resizes it, and Delete removes it. These edits support Undo/Redo.
Save the project to retain the conversion, including deleted headings, on reopen.

Heading edits are independent of Gallery names. Their movement identities keep
them associated with the correct VIEW filter, including CURRENTLY PLAYING.
Existing free text is preserved; converted headings have their own storage and
do not consume the 64 free-text slots. New movements receive a heading when they
first have source cards in FX Canvas.

Editors remember their entry workspace: Escape from a pedalboard, Sister Machine,
Prism or Fallout returns to the window that opened it. A board opened from FX
Canvas returns there; one opened with Tab from Mosaic returns to Mosaic. E returns
to FX Canvas when KEYS is off and no text field owns the key. Press E again in the
outer FX Canvas to return to Mosaic, carrying the card selection back. Holding E
does not repeatedly switch windows. Both Linux and Windows accept the E letter
or its physical key position; text editing and modified shortcuts keep their keys.
Space plays or pauses Mosaic, with effect tails preserved, in Mosaic, FX Canvas
and the routing matrix. Shift+Backspace deliberately suspends the shared DSP
engine and returns the Mosaic playhead to the start in those views. Text editors,
active dialogs and TrackSister retain their own keys. Escape only navigates or
cancels; plain Backspace has no transport function.

VIEW → CURRENTLY PLAYING shows playing source cards and their downstream routing,
including both movements during a Gallery crossfade. Their colors gently pulse
green. Positions, routing and transport stay unchanged; returning to ALL MOVEMENTS
restores the complete map. This view follows audio-published activity rather than
inferring playback from the visible playhead.

Opening FX Canvas from Mosaic transfers its selected cards. Returning transfers
selected cards only when all selected card identities belong to the currently
active Gallery canvas. A selection spanning movements, or belonging to another
movement, clears the Mosaic selection without switching movements.

## Hostile Recall Send

Add **Hostile Recall Send** from the effects list. Cable a TrackSister lane to it and set the **TapeSister In** node in Hostile Recall to the send card's number. A visual tap preserves a lane's existing audible route, including an inherited tile route. The card has one input and no output. Its ID is stored in the TapeSister project.

A direct tracker cable supplies a **Hit** on every note start, including a silent note, and **Level** follows signal amplitude and cable gain. A directly connected, audible Mosaic card supplies a hit when its voice starts, even with a long fade-in; mute and solo are respected. Starting playback or seeking into a card recalls it once. Editing a continuing voice does not supply another start cue. Gallery crossfades and card audition use the same path. Mosaic cards and audio effects also supply processed level and audio onset cues. Sustained tones do not continuously retrigger; audio cues have a 200 ms refractory interval. Explicit Mosaic starts and tracker notes remain independent and suppress a duplicate onset from the same attack. Give the kick and snare separate send cards to control visuals independently. For example, patch kick Hit to reconstruction, snare Hit to pool advance and snare Level to scatter in Hostile Recall.

### Network Link

Open **HR NETWORK** at the bottom of FX Canvas or press **Ctrl+Alt+N**. The default is `127.0.0.1:9011`. For two PCs, enter the Hostile Recall computer's actual IPv4 address (for the example direct Ethernet setup, `192.168.50.2`) and port `9011`, then Apply. The destination is saved beside the active TapeSister INI in a separate `.hr-network` file; it is not a project or sound preset. The Local button restores loopback. Existing environment variables `TAPESISTER_RECALL_HOST` and `TAPESISTER_RECALL_PORT` override the saved destination at launch; an Apply immediately changes the running session and saves the new values.

In the vvvv Hostile Recall Network Link dialog, select the local interface and the TapeSister sender IP (example `192.168.50.1`). Set Input to TapeSister or Both. Allow scoped inbound UDP on the Hostile Recall PC. **Send test** transmits a zero-numbered OSC send that should illuminate Hostile Recall's receiver without triggering a visual event, even when the transport is stopped or no send cards are loaded. Test always uses the applied destination.

The TX lamp and packet/error counts report local UDP submission, **not** confirmation of reception. Active send IDs and matrix state distinguish missing routes from transport errors. The ordinary audio callback continues collecting hits and levels; socket work stays on the interface thread. Startup prints the Network Link revision and destination. The existing numbered OSC packet layout and receive protocol are unchanged.

### Live bands and KEEP ALL

Cable a sound to the lower Modulator input. Choose **4 BANDS** to put Low,
Body, Edge and Air on the four visible lanes, or select one band for one lane.
The original points remain available under **CURVE**. Assign the lanes to
parameters as usual. Try Low on Negative Space decay and Air on resolution
with a descending range. Start with Audio Key at zero. That separate full-band
control scales the influence of the entire card.

The stereo followers have centers near 76, 285, 1080 and 4170 Hz. The A and R
knobs set the response. **KEEP ALL** converts the rolling history (up to 15 s)
of all live band lanes on this card to editable curves and retriggers playback.
Undo restores the lane settings. The rolling audio analysis is temporary.
Save the project after keeping a phrase to preserve it without its source.

### Play and record a gesture

Choose **GESTURE** in a Modulator. Drag the XY field. The selected lane
follows X and the next lane follows Y, so assign them first to hear the move.
Shift-drag for one lane on the vertical axis. Release to loop up to 15 seconds.
Escape during a stroke cancels it. **OVERDUB** blends the prior shape at
equal weight over the new duration. **REVERSE** flips the selected curve.
Change Seconds or Beats afterwards to stretch playback.

For a knob, select **LEARN + RECORD**, move an unassigned control in a
different FX Canvas editor and press **KEEP KNOB**. The first supported
change selects the destination. Pedal identities survive reordering.
A recorded gesture and its new assignment undo together. Edits to the
original knob itself keep their usual history.

### Rhythm and independent restarts

Open **RHYTHM**. Wheel or left/right click the hit count, step count,
rotation and chance, then stamp **EUCLID**, a bounded **WALK**, or a
sample-and-**HOLD** pattern into the selected lane. The dice roll when you
stamp. The saved points repeat exactly. Set Beats to change the cycle length.
**3:5:7** fills the first three visible lanes with three, five and seven
even pulses over four beats. Try a descending output range, pan and grain density.

**TRIG** cycles through free play, a lower-input attack (Key), a tracker note
or Mosaic hit (Hit), an explicit Mosaic marker launch (Cue), and transport
restart (Home). A trigger restarts that lane at the next control tick.
Use Key to isolate one track by cabling it to the lower input.

### Ten live instruments

Open **+ EFFECT** and look in the right column. Each voice uses the normal
inspector, Modulator assignments, Mix, Output and Bypass Fade. These are
new native algorithms inspired by ppooll. They require no Max runtime.

| Card | A starting point |
| --- | --- |
| Partial Choir | Feed a microphone or Terra. Eight stereo band envelopes sing an open minor chord. Sweep Root and move Release with a gesture. |
| Chord Grain | Move the read position in a two-second live buffer. Each grain draws from a weighted chord. Unison, fifth, minor, major and suspended are available. |
| Wavesets | Select groups of cycles between rising left-channel zero crossings. Stereo reads stay paired. Try unequal rhythms on Repeats and History. |
| Tile Scan | Scan 24 slices of the last two seconds or switch to a bank of tiles. Speed and window set the loop. Adjacent sounds crossfade as the index moves. |
| Beast | A reading oscillator bends the speed of a second head rewriting a filtered wavetable. Feed short pulses. Increase Rewrite slowly. |
| Beauty | Four delay loops exchange two pairs of damped feedback signals. Try one impact and move Time while the tail decays. |
| Ring Mod | Feed the upper and lower ports with two sounds. External sets the blend between an internal sine carrier and the lower input. Try a drone against a drum loop. |
| Plucked String | Tap PLUCK or feed the card a short sound. Turn FOLLOW HITS on to excite the string from tracker notes and Mosaic hit events. Sustain and damping shape the decay. |
| Shuttle | Feed two seconds of live audio or load a tile. Set one speed below zero. The two read heads exchange their signed speeds on rising crossings. Exchange sets how often swaps are allowed. |
| Spectral Morph | Feed two sounds. HOLD A and HOLD B independently sustain their eight-band envelopes. Morph blends those shapes onto a harmonic oscillator bank. Sweep Root or map it to a gesture. |

For **Chord Grain**, **Shuttle** or **Wavesets**, press **LOAD TILE** to snapshot the current Sample selection or the beginning of the tile if nothing is selected.
For **Tile Scan**, press **LOAD TILES** to read up to 24 occupied slots
starting with the current page, continuing across pages in slot order.
Each sound contributes its first two seconds at most. The source tiles
are untouched. Route the card to an output. **LIVE** returns to the
rolling input. These temporary sample copies and delay memories last for
the engine's lifetime. Reload them after reopening a project and use CAP
to keep a take. Card controls and modulation are saved in the project.

**Beast** has a 4,096-frame stereo table. **LOAD** seeds it from the start of the active selection and repeats short material. **HOLD** stops the write head. **KEEP** copies the current table to a free Sample tile. Save the tile with the project or use SAVE + TILE on a selected patch. Load it into Beast again to recover that shape. The table stores one cycle, so the reading pitch sets its playback speed.

In **Beauty** the four Loop controls adjust the four base times separately. The return coefficient tops out at 0.97. **CLEAR TAIL** discards the delay history of only this card. It leaves the incoming signal and every other tail running. The buttons that hold live sound operate in performance memory. CAP OUT keeps an exact take.

### Selective scenes and image control

Assign several knobs across cards to one lane. Open **SCENES**. Turn
Influence down to hear the underlying controls. Dial in a texture in the
individual editors and click **SET A**. Change the knobs and click **SET B**.
Each button reads the authored values of enabled assignments on this lane
into its Low or High endpoints. Bring Influence back up and drag the top
fader between the two sounds. **PLAY** returns control to the original
curve or band. Assignments on other lanes and other cards keep playing.

Load a picture in Spectral or use its Hostile Recall link. Drag across the
lower display to select part of the current 48-column scan. **LIGHT** uses
the average brightness, **CONTRAST** uses the difference between darkest
and brightest, and **CHANGE** follows changes in mean brightness with a
short release. Each lane can watch a different region. If the picture is
absent these assignments release their targets. The scene, region and mode
are saved with the project. Live incoming pictures remain external.

### Canvas instruments

Choose **+ EFFECT → MY INSTRUMENTS → STARTERS**. Each **ADD** places three
audio cards in a row with one Modulator above them. Feed a tile or a live input
into the left card, except in Afterimage where it feeds the Modulator’s lower input. Connect the right card to Main. Lower your source's direct
send to Main if you want to hear just the processed path. The starting sounds
are ordinary editable cards. Double-click the Modulator to explore its lanes.

| Starter | Signal path | Try this |
| --- | --- | --- |
| Snowstorm Choir | Partial Choir → Chord Grain → Beauty | Feed it a breath, static or a Terra chord. Draw the width and grain density together on the XY pad. |
| Three Five Seven | Wavesets → Chord Grain → SunVox Echo | A four-beat cycle ducks the input three times, raises grain density five times and opens Echo's Wet control seven times. Stretch one lane to eight beats. |
| Afterimage | Partial Choir → Dispersion → Beauty | Feed the lower input of its Modulator. Press KEEP ALL after playing, then explore the four corners under SCENES → PERFORM XY. |
| Iron Garden | Tile Scan → Beast → Beauty | Let the live input fill for two seconds or press LOAD TILES on the first card. Move the scan between two textures while the oscillators drift. |

**To make your own**, Shift-click the added cards you want, including their
Modulators. Right-click and choose **Canvas instruments**. Type a name and
press **SAVE PATCH**. Each save creates a new entry under **MY PATCHES**.
Open it in any project on this machine. **ADD** gives the whole selection
new identities, with internal audio, key and modulation links, saved curves,
card positions, names, colors and settings. The new cards stay selected.
Press **G** to move them or **Ctrl+Z** to remove the addition in one step.
Copy and paste keep their own clipboard.

Only the chosen added cards travel. Fixed processors, groups, hardware
routing, outside assignments and live DSP memory stay behind. For a feedback
patch, enable feedback in the destination first. Check any HR Send settings
before feeding the recalled patch. Save the destination project as usual.

**SAVE + TILE** also writes the first 15 seconds or less of the active
Sample tile or its current selection. To keep a performance alongside
a patch, capture the take first and select that recording in Sample.
**TO TILE** imports the reference into a free Sample slot independently
of **ADD**. Use **LOAD TILE** or **LOAD TILES** to supply the sample
readers again. Each reference holds a single sound.

Files live in the TapeSister **Instruments** preferences folder in a
numbered C folder for each revision. To move a patch between Linux
and Windows, copy its whole folder under an unused C number with five
digits. Each folder has a Patch.tsfx and optionally a Reference.wav.
Use a build with the new card types on both machines.

### One input, many speeds

On any live frequency lane drag ATTACK or RELEASE to give just that lane its own response. Shift makes a fine adjustment. LINK TO CARD A/R rejoins the common pair. Several lanes can listen to one band. Silence releases a live assignment to the authored knob position. A kept curve still plays through silence.

Use GESTURE → LEARN ONLY, move a free knob on another card, then BIND KNOB to keep the assignment and preserve the existing curve. LEARN + RECORD also replaces the curve with your movement.

### Four corners of a patch

In a Modulator open **SCENES → PERFORM XY**. The first four lane names and assignment ranges become performance controls. Click **PIN** to leave a lane out. A lane set to **OUT** keeps its current driver. Lanes 5–16 remain independent.

1. Drag the short faders. Shift-click the first corner button to store the fader positions. Right-click its name to rename it, for example *Breath*. Repeat for *Metal* and the other two corners. The stored positions are relative to each lane’s assignment ranges. The surface starts with X, Y and their inversions.
2. Click a corner name to recall it, or move freely inside the pad. **PLAY** returns included lanes to their curve or live band. The Gallery transport and the audio cables stay where they are.
3. Arm **RECORD**, draw for up to 15 seconds and release. The movement replaces the pinned lanes with looping curves. Ctrl+Z undoes the whole pass. Use **BACK** and close SCENES to edit points. Save the Modulator with its targets to keep the names, corners and curves in My Instruments.

### Afterimage

In **+ EFFECT → MY INSTRUMENTS → STARTERS**, add **Afterimage**. Route the rightmost Beauty card to Main. Connect the sound you want to follow to the **lower input of the Modulator**. Leave Partial Choir’s audio input free. Play a phrase and press **KEEP ALL** in the Modulator. You can now unplug the source. The four held curves play the **SING PAIR** controls of Partial Choir, two tones per band. Open **SCENES → PERFORM XY** to move between Breath, Metal, Dusk and Halo. **PLAY** returns to the captured movement.

Partial Choir and Chord Grain now have a **TUNING** slider in the inspector. Move it right for CUSTOM, then use the inspector page arrows. Each of eight notes can be placed from 24 semitones below to 36 above the root. The wheel moves one step at a time. Right-click resets individual entries. The project and MY INSTRUMENTS retain both the table and the switch.

- **Partial Choir** gives each partial a level. SING PAIR adds a sustained excitation on top of the normal band response. Leave all four at zero to follow only the audio. Set a sustained level and listen with no source, or assign each level to a captured gesture.
- **Chord Grain** chooses from relative weights each time a new grain begins. Zero removes a note. Setting all eight to zero lets current grains die away. The chord selector shifts the entire custom set by up to one octave either way.
- **Wavesets** accepts the same two-second Sample snapshot as Chord Grain. The reader converts the tile’s rate, then finds rising crossings and repeats short groups of waves. **LIVE** returns to the input. Keep a take before closing a project if the exact recording matters.

### Three related movements

Open **RHYTHM** and click **LORENZ XYZ** or **ROSSLER XYZ** above the graph. The first three lanes on the current page receive a linked, bounded trajectory. They start together using the first lane’s duration. Map them to pan, release and grain position. Shift-click to use the displayed seed again. Click normally to choose a new one. Edit any point or change a lane’s timing afterwards.

### Tune a patch to a picture

Choose a scale or a custom mask in Spectral. Select **Partial Choir** or **Chord Grain** in FX Canvas and click **SNAP TO SPECTRAL** in its inspector. It takes a copy of the pitch choices now. Partial Choir uses the closest octave of that root and snaps the eight intervals to permitted pitches. Chord Grain assumes the source plays the selected root and centers Shift. Its result depends on the tuning of the source. The default pad uses G minor pentatonic.

In **CUSTOM**, each partial has a **LEVEL**, **PAN** and **FADE** assignment. Spread scales the pans together. Fade scales the common release from one quarter to four times its duration. A Modulator can move these values independently.

## Ecology 14 · Instrument cards

Select added processors and their Modulators. Press **Ctrl+I** or right-click
**Fold as instrument**. A single compact card lists the signal paths. Click
a row to use its inspector, double-click a processor to open its own editor,
or patch the exposed input, key and output ports. Internal wires are hidden.
Drag the title to move the complete patch. Click the title then F2 to name it.
Double-click the title to open or fold the wiring. Alt+G ungroups the patch.

Folding is an undoable layout change. It retains the running instances, their
parallel branches, feedback delays and project positions. Fixed sources and
outputs stay outside. Right-click a folded title and choose **Canvas instruments**
to save its members together. The project remembers the fold. A library copy
gets fresh identities and its original internal layout. It opens for editing
unless it carries a performance surface, which also preserves the fold.

## Ecology 15 · Control links

To play several cards from one knob, choose a Modulator lane, open **GESTURE**
and press **FOLLOW**. Move a continuous knob in another card or pedal, then
press **LINK**. Return with **GESTURE**. Add destinations with **+ ASSIGN**.
Each destination has its own range. Try reversing one. **CURVE** restores the
original points. Instrument cards can be open or folded.

A link reads the effective value from the previous control tick. This lets a
second instrument respond to an already moving knob. Missing or bypassed sources
release their targets. A replaced SunVox patch has its own identity. Copy the
source together with the Modulator to retain the link in a new instrument.
An omitted source stays unbound until you learn a new one.

Assign **RATE 01** through **RATE 16** on a second Modulator to vary individual
lanes from quarter speed to four times speed. The center retains their authored
duration. The lane picker lists the lanes that exist on that card.

**RHYTHM → STEP HIT** advances one point in the existing shape per TrackSister
note or Mosaic hit. **STEP CUE** advances on explicit Mosaic marker launches.
Each holds the selected value between events. Retrigger to start at point one.
Click the active button again to resume timed playback.

## Ecology 16 · Living Buffers

Add **Living Buffer** in the right column of + Effect. Wire a live input, a
tile or a submix into it. Add two **Buffer Head** cards, draw a direct
audio cable from the buffer to each and send each head to Main. Try +1x and
−0.5x with different WINDOW sizes. The writer also has a through output.
Leave it off Main for heads only.

* INPUT sets the write gain. RETURN layers up to 98% of a previous pass
  at PERIOD (50 ms to 60 s). With zero return this is a rolling recorder.
  Each writer reserves a minute of stereo audio, about 22 MiB at 48 kHz.
* HOLD stops writing while all heads keep playing. RUN resumes. CLEAR
  drops all recorded frames. KEEP on a held buffer copies the available
  history, oldest first, into a forward-looping stereo tile. Save the project
  to preserve that tile. Live tape and head positions reset on reopen.
* Each head selects a slice with BACK and WINDOW (25 ms to 15 s), refreshed
  on each wrap, and plays at SPEED (−2x to +2x). BACK at 100% reaches the
  oldest usable window, with space to finish a pass while recording.
* SHARED follows one direct, nonzero, non-feedback writer cable. Its level
  scales playback. Additional sources contribute to the dry mix only. With
  no direct writer or with two competing writers, LOCAL samples the mixed
  input into a private two-second history. Put a mixer before the writer to
  share a combined recording.

## Ecology 17 · Module Browser

Use **Ctrl+K** or **+ Effect → Explore**. Type words in any order. Results
include the native effects and voices, all installed SunVox factory effects,
starter instruments and your saved Canvas patches. For example, “sunvox echo”
also finds a starter that uses Echo. Click SUNVOX to narrow the results to
factory modules, and PIN to share a favorite with the SunVox shelf.

Use arrows, Page Up / Down or the wheel to choose. **Tab** or double-click
renders two seconds of the selected patch. **Shift+Tab** plays the source
dry. Click PLUCKS to change the source to the Sample editor selection or
the start of its current sample. The preview uses a separate graph with
temporary connections to open inputs, keys and outputs. It goes to the main
monitor and stays out of the recording taps. DSP must be running. A standalone
Modulator drives a filter during the audition. Cards needing a live performance
or an external service can be silent. Complex patches may take a moment to render.

**Enter** adds the result as one undoable edit. Esc stops the audition and
closes the browser. Previewing alone creates no cards, tiles or undo entries.
Backspace erases a letter and Ctrl+Backspace clears the query.

## Ecology 18 · Performance surfaces

Right-click an instrument title or the background of a group containing FX
cards and choose **Performance surface**. A surface has eight positions.
With **Design** selected, choose a position and a control. The arrows below
select the card and, where applicable, its X and Y parameters. A knob edits
one continuous card parameter. An XY pad edits two different parameters on
one card. A switch changes its bypass state. Meter and Wave show its stereo
output. Use Empty to remove one control or Quick Set to fill unused slots.

**Tab** switches between Design and Play. Drag a knob vertically or turn
the wheel over it. Click and drag anywhere on an XY pad. Changes go through
the normal Canvas live edit path. **Esc** goes back to the Canvas, where
Ctrl+Z can undo the last gesture.

The layout belongs to the group and saves with the project. To reuse it in a
different project, right-click the title, choose Canvas instruments and save
the complete group. Recalling it creates a new instrument with its own
assignments. A missing or replaced card displays UNLINKED. Choose a new
card in Design to reconnect it. Relative modulation speed multipliers and
controls inside pedalboards remain available through Modulator assignments.

### First performance

1. Open FX Canvas, press Ctrl+K and type **Afterimage**. Use Tab to hear
   the patch and Shift+Tab to compare the plucked source. Press Enter to add.
2. With the four cards still selected, press Ctrl+I. Connect a tile or live
   input to the Modulator key and the Beauty output to Main.
3. Right-click the instrument title, choose Performance surface, then Quick
   Set and Play. Move the first XY pad while feeding the key. Try switching
   out one card while its downstream effects keep playing.
4. To collect a fragment, add a Living Buffer after Beauty and connect a
   Buffer Head to Main. Hold a passage, run a head backwards and use KEEP
   on the writer to turn the recording into a reusable tile.


## Ecology 19 · ppooll acts

Open **Ctrl+K → PPOOLL** or **+ Effect → PPOOLL ACTS**. Preview with **Tab**,
insert with **Enter**, and double-click **flop** or **kafka2** to open its
performance controls. See the [act inventory and routing guide](PPOOLL_ACTS.md)
for coverage, sample loading and shared tape playback.
