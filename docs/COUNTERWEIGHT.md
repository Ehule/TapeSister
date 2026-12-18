# Counterweight

Press **F11** and choose **Counterweight** in the Control Center. Start at a comfortable level. The initial key is D1 with open fifths. No samples are required.

## Try a match

Press **M** and then **Shift+D**. The robot pushes one steel block against the other. Both disappear, the load comes off the deck and you earn 200 points. **Z** restores that position and its score. **P** lets the robot solve from the current position. Move manually at any time to take over.

Join blocks of the same material along their edges. A bent group counts. Diagonals do not. Each level has three sets. Level 1 needs pairs, level 2 needs triples, and level 3 onward needs groups of four with rotating layouts and materials. Each block is worth 100 points. The first set pays ×1, the next ×2, the last ×3. The next level loads after a short pause while playing. **Shift+R** retries the current level at its opening score.

Free Play opens by default. **M** switches between the two boards, keeping each layout and its links while the window stays open. They share sound settings. Free Play lets you drop weights and find a balance by ear. In Match, a cleared piece stops controlling its card. Undo can restore the connection until the next level.

## Playing the board

The center rings mark the pivot. Move the amber dot toward the crosshair by moving weights, including the robot. The balance gauge responds to the sum of the moments about the pivot. The floor rocks past equilibrium and settles. Staying off balance is allowed.

| Control | Action |
| --- | --- |
| WASD or arrows | Walk along the two axes of the isometric grid. Hold to repeat. |
| Shift + direction | Push the adjacent piece one cell. Walking into a piece without Shift taps it. |
| Alt + direction | Pull the piece behind the robot into its former position. |
| Ctrl + direction | Press and rub against an adjacent piece without moving it. |
| Click a body or Tab | Select a piece, including the robot. Adjust its mass with the on-screen minus and plus controls. |
| M | Switch between Match and Free Play. |
| Click an empty square | In Free Play set the dashed landing target. E chooses the next block material and Enter drops it. |
| Z | Undo a push, pull, drop or weight edit, including the robot position at that point. |
| Q or F | Cycle the floor through steel, glass, wood, concrete and water. |
| B | Toggle the robot's movement and contact knocks. Scraping, falling loads and the robot's mass remain. |
| X | Toggle tilt distortion. Drive rises from zero at 7 degrees to full at 11 degrees and recedes as the deck settles. It affects only Counterweight. |
| V | Choose Auto, Plate, Sub or Bell. The voice choice and robot mute are saved with TapeSister preferences. |
| P | Toggle Autopilot. The pace beside it sets seconds per decision. A manual movement takes control. Turning off Autopilot holds the resulting sound. |
| Space or Play | Start or stop this instrument. Stop also finishes an active take. |
| Backspace | Stop this instrument. Shift+Backspace is TapeSister's DSP panic. |
| Shift+R | Restart this board or level and remove its links. Keep the current sound settings. |
| H or ? button | Show the key guide. |
| Escape or back button | Close the board and finish any take. To leave it running, focus another window or minimize instead. |

Left-click a key, scale, speed or material to cycle forward and right-click to reverse. Pitches follow the selected root and scale. Impacts, rubbing and the motor add unpitched texture. Floor material changes the plate's spectrum, decay, friction and color. The amber curve illustrates resonance. The level bars show the dry instrument.

Autopilot finds paths through vacant squares and scores reachable pushes, pulls and walks, including the robot's final weight. In Free Play it introduces another weight near balance or after a run of moves. At twelve objects plus the robot it keeps playing the existing layout. Match prioritizes completed sets and brings like materials closer. A trapped robot stops Autopilot. Undo or reset to free it.

## Working with TapeSister

- **Sound** travels through the existing FM bus, FX Canvas route and SYNTH capture tap. Check FM level and routing in F9 if the meters move but you hear nothing.
- **Auto** starts on the plate when there is no FM preview. Leave Counterweight playing and open FM Logic. When the preview renders, **V AUTO FM** lights up. Each completed edit replaces the FM layer over the tuned plate. It loops up to four seconds of the render, transposed from C4 to the selected root in octave 2. The FM patch keeps its own overtones and pitch movements. Closing FM Logic leaves this layer playing for the session. Choose **Plate**, **Sub** or **Bell** to use a fixed voice. Only the mode is remembered on restart.
- **+ Tile** — Select a tile with audible material near the start on the main canvas. Click a piece in Counterweight, then **+ Tile** and Play. A **T** appears on that piece. The lower left shows its tile number, name and envelope meter when selected. The first four seconds of the tile shape the volume of its tuned sound. Try a rhythmic loop so the change is easy to hear. Click **– Tile** and attach it again to refresh a snapshot after edits.
- **+ Card** — Select an audio card on Mosaic, click a piece in Counterweight, then **+ Card**. A **C** marks the linked piece. Start Counterweight and play Mosaic through that card. **WAIT FOR** shows the assigned card. **LIVE PAN** means Mosaic is processing that connection. Try linking the robot and walking while a long card loops. Position and mass trim the card's stereo levels. A card follows one piece per board. **– Card** or Stop restores the original mix. The link leaves card settings, pitch and transport intact.
- **Rec** streams this instrument's dry stereo output to a unique WAV in Captures. It excludes downstream effects and the rest of Mosaic. Press Rec again to finish. Use TapeSister's program recorder to include other players and effects.
- **To Mosaic** finishes the current take or uses the last completed one. It adds a single EVENT ONCE card at the current playhead of the active scene, with normal Mosaic undo. Switch the event to Loop before extending it for repetition. If the scene is full or busy the take stays in Captures. Above 16,777,216 frames (about 5 min 50 s at 48 kHz), use the archived WAV through the usual import workflow to avoid automatically loading a long take during performance.

Closing Counterweight or replacing the project clears the boards, scores, links and snapshots. A new Match level clears that board's links. Record a performance to keep it. Project files and offline rendering use the resulting audio cards.

## Performance checks

The closed state has no renderer, simulation, sample buffers, recorder worker or running voices. The control thread computes physics, note coefficients and paths. The device callback runs at most fourteen three-mode voices including the plate plus one optional FM loop. Only a recording starts a disk writer. The window skips minimized redraws, slows down at rest and stops repainting an idle board. Software rendering reuses the settled scene when meters and link indicators update.

For a hardware check open F12 with a familiar arrangement playing. Compare callback load and underruns before opening, during fast Autopilot, while minimized and after closing. Try a card link, record a short take and check its WAV before saving a test copy of the project. Run the controller and audio regression with `ctest --test-dir build -R counterweight --output-on-failure`.
