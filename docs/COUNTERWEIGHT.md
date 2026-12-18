# Counterweight

Press **F11** and choose **Counterweight** in the Control Center. Start at a comfortable level. The initial key is D1 with open fifths. No samples are required.

## Try a match

Press **M** and then **Shift+D**. Zoya pushes one steel block against the other. The pair disappears, the load comes off the deck and you earn 200 points. **Z** restores the position and score. Press **P** to let Zoya take over. A manual move gives control back to you.

**M** enables matching on the same live board. Switch it off for Free Play. The positions, sound, tilt, playing voices, undo history, tile envelopes and card links stay in place. Existing groups wait for a push or pull. A falling cube can land next to another without clearing it. The timer pauses in Free Play.

Connect like materials along their edges. Bent groups count. Diagonals do not. Each block is worth 100 points, with multipliers of ×1, ×2 and ×3 for consecutive sets. Meet the set quota, release any gates, then **walk Zoya onto the glowing hatch**. She drops onto the next deck and the recorder keeps going.

| Deck | Material goal | Obstacle |
| --- | --- | --- |
| 1 | Three pairs | Learn to push, match and reach the exit. |
| 2 | Three triples | Bring the two pink spheres together to lower the two-light gate for 150 extra points. |
| 3 | Three groups of four | Push or pull Fire next to the fuse. The blast consumes that Fire cube and breaks the barrier for 250 points. |
| 4 | Two groups of five | Clear both types of gate to make room for the sets. |
| 5 and later | Two groups of six | The arrangement, materials, stops and gate combinations vary. |

The raised **X** stops block movement. A closed hatch supports the player but cannot hold a cube. Sphere pairs and Fire used on a fuse earn a separate bonus outside the set quota. **G** toggles a playable overhead view when objects obscure one another. A pink sphere stays on the deck. A fresh push against a cube at the rim sends it over the edge. This action subtracts 100 points down to a minimum of zero, resets the multiplier and sweeps a low-pass filter over Counterweight for about one second.

**T** cycles the normal countdown (30 seconds on deck 1 down to 12 on deck 10), Slow (45 seconds), Rush (8 seconds) and Off. During Match playback the upper right shows the incoming material. Look for a red landing square in the last five seconds. Arrivals wait during a clear or transition, when the deck is full, or after the exit opens. You can also drop a replacement yourself.

Fresh decks have a verified push-only solution. The original C generator uses the reverse-play principle illustrated by [gym-sokoban](https://github.com/mpSchrader/gym-sokoban). It starts from connected material groups, pulls cubes apart, places barriers on actual push destinations and checks the route in the forward direction. A timer drop avoids the verified route while it is intact. Manual rearrangements can produce dead ends. Try Undo, switch off push-only to allow pulls, or use **Shift+R** to retry this deck at its opening score.

## Playing the board

The center rings mark the pivot. Move the amber dot toward the crosshair by moving weights, including Zoya. The balance gauge responds to the sum of the moments about the pivot. The floor rocks past equilibrium and settles. Staying off balance is allowed.

| Control | Action |
| --- | --- |
| WASD or arrows | Walk along the two axes of the isometric grid. Hold to repeat. |
| Shift + direction | Push the adjacent piece one cell. Walking into a piece without Shift taps it. |
| Alt + direction | Pull the piece behind the player into its former position. |
| Ctrl + direction | Press and rub against an adjacent piece without moving it. |
| Click a body or Tab | Select a piece, including Zoya. Adjust its mass with the on-screen minus and plus controls. |
| M | Toggle Match on the live board. |
| G | Toggle the overhead grid. The same keys and click targets work in either view. |
| C | Change between Zoya and the original robot. Mass and sound stay the same. |
| K | Toggle push-only play. Pulling is allowed initially. |
| T | Change the drop clock. The active timer panel is also clickable. |
| Click an empty square | Set the dashed landing target. E chooses the next block material and Enter drops it. |
| Z | Undo a push, pull, drop or weight edit, including the player position at that point. |
| Q or F | Cycle the floor through the ten materials. |
| B | Toggle the player's movement and contact knocks. Scraping, falling loads and the player's mass remain. |
| X | Toggle tilt distortion. Drive rises from zero at 7 degrees to full at 11 degrees and recedes as the deck settles. It affects only Counterweight. |
| V | Choose Auto, Plate, Sub or Bell. The voice choice and player mute are saved with TapeSister preferences. |
| P | Toggle Autopilot. The pace beside it sets seconds per decision. A manual movement takes control. Turning off Autopilot holds the resulting sound. |
| Space or Play | Start or stop this instrument. Stop also finishes an active take. |
| Backspace | Stop this instrument. Shift+Backspace is TapeSister's DSP panic. |
| Shift+R | Retry this deck and clear object links. Keep the sound settings and player links. |
| H or ? button | Show the key guide. |
| Escape or back button | Close the board and finish any take. To leave it running, focus another window or minimize instead. |

Left-click a key, scale, speed or material to cycle forward and right-click to reverse. Pitches follow the selected root and scale. Impacts, rubbing and the motor add unpitched texture. Floor material changes the plate's spectrum, decay, friction and color. The amber curve illustrates resonance. The level bars show the dry instrument.

Steel, Glass, Wood, Concrete and the half-full Water cube are joined by Brass, Copper, Fire, Wind and Space. Brass rings brightly. Copper has a darker, shorter decay. Fire and Wind add filtered noise. Each cube touching Space sends more of the board into a stereo reverb. Press against a Space cube with Ctrl and a direction to swell the tail. Space is also available as a floor.

In Free Play, Autopilot balances the deck, adds loads and moves the existing pieces when all sixteen object slots are full. In Match it follows the verified route and walks to the exit. After an unplanned move it can look for nearby matches and releases, but it cannot guarantee a solution from every hand-built position.

## Working with TapeSister

- **Sound** travels through the existing FM bus, FX Canvas route and SYNTH capture tap. Check FM level and routing in F9 if the meters move but you hear nothing.
- **Auto** starts on the plate when there is no FM preview. Leave Counterweight playing and open FM Logic. When the preview renders, **V AUTO FM** lights up. Each completed edit replaces the FM layer over the tuned plate. It loops up to four seconds of the render, transposed from C4 to the selected root in octave 2. The FM patch keeps its own overtones and pitch movements. Closing FM Logic leaves this layer playing for the session. Choose **Plate**, **Sub** or **Bell** to use a fixed voice. Only the mode is remembered on restart.
- **+ Tile** — Select a tile with audible material near the start on the main canvas. Click a piece in Counterweight, then **+ Tile** and Play. A **T** appears on that piece. The lower left shows its tile number, name and envelope meter when selected. The first four seconds of the tile shape the volume of its tuned sound. Try a rhythmic loop so the change is easy to hear. Click **– Tile** and attach it again to refresh a snapshot after edits.
- **+ Card** — Select an audio card on Mosaic, click a piece in Counterweight, then **+ Card**. A **C** marks the linked piece. Start Counterweight and play Mosaic through that card. **WAIT FOR** shows the assigned card. **LIVE PAN** means Mosaic is processing that connection. Try linking Zoya and walking while a long card loops. Position and mass trim the card's stereo levels. A card follows one piece at a time. **– Card** or Stop restores the original mix. The link leaves card settings, pitch and transport intact.
- **Rec** streams Counterweight, including its internal reverb, drive and falling filter, to a unique stereo WAV in Captures. A one-hour take at 48 kHz needs about 1.38 GB. Switching modes, retrying a deck and taking the hatch keep the recording running. It excludes downstream effects and the rest of Mosaic. Press Rec again to finish. Use TapeSister's program recorder to include other players and effects.
- **To Mosaic** finishes the current take or uses the last completed one. It adds a single EVENT ONCE card at the current playhead of the active scene, with normal Mosaic undo. Switch the event to Loop before extending it for repetition. If the scene is full or busy the take stays in Captures. Above 16,777,216 frames (about 5 min 50 s at 48 kHz), use the archived WAV through the usual import workflow to avoid automatically loading a long take during performance.

Closing Counterweight or replacing the project clears the live layout, score, links and snapshots. A cleared piece stops controlling its card. Undo can restore the link until its slot is reused or the deck changes. Links assigned to Zoya travel with her between decks. Record a performance to keep it. Project files and offline rendering use the resulting audio cards.

## Performance checks

The closed state has no renderer, simulation, sample buffers, recorder worker or running voices. The control thread computes physics, note coefficients and paths. The device callback runs at most eighteen three-mode voices including the player and plate, one optional FM loop and a fixed four-tap reverb. Only a recording starts a disk writer. The window skips minimized redraws, slows down at rest and stops repainting an idle board. Software rendering reuses the settled scene when meters and link indicators update.

For a hardware check open F12 with a familiar arrangement playing. Compare callback load and underruns before opening, during fast Autopilot, while minimized and after closing. Try a card link, record a short take and check its WAV before saving a test copy of the project. Run the controller and audio regression with `ctest --test-dir build -R counterweight --output-on-failure`.
