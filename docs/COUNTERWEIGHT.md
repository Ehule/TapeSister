# Counterweight

Press **F11** and choose **Counterweight** in the Control Center. Press **P** for a self-playing board, or **Shift+D** to push the steel block in front of the robot. Start at a comfortable level. The initial key is D1 with open fifths. No samples are required.

## Playing the board

The center rings mark the pivot. Move the amber dot toward the crosshair by moving weights, including the robot. The balance gauge responds to the sum of the moments about the pivot. The floor rocks past equilibrium and settles. Staying off balance is allowed.

| Control | Action |
| --- | --- |
| WASD or arrows | Walk along the two axes of the isometric grid. Hold to repeat. |
| Shift + direction | Push the adjacent piece one cell. Walking into a piece without Shift taps it. |
| Alt + direction | Pull the piece behind the robot into its former position. |
| Ctrl + direction | Press and rub against an adjacent piece without moving it. |
| Click a body or Tab | Select a piece, including the robot. Adjust its mass with the on-screen minus and plus controls. |
| Click an empty square | Set the dashed landing target. Q chooses the material and Enter drops it. |
| Z | Undo a push, pull, drop or weight edit, including the robot position at that point. |
| F | Cycle the floor through steel, glass, wood, concrete and water. |
| P | Toggle Autopilot. The pace beside it sets seconds per decision. A manual movement takes control. Turning off Autopilot holds the resulting sound. |
| Space or Play | Start or stop this instrument. Stop also finishes an active take. |
| Backspace | Stop this instrument. Shift+Backspace is TapeSister's DSP panic. |
| Shift+R | Restore the initial layout and remove links. Keep the current floor, key and levels. |
| H or ? button | Show the key guide. |
| Escape or back button | Close the board and finish any take. To leave it running, focus another window or minimize instead. |

Left-click a key, scale, speed or material to cycle forward and right-click to reverse. Pitches follow the selected root and scale. Impacts, rubbing and the motor add unpitched texture. Floor material changes the plate's spectrum, decay, friction and color. The amber curve illustrates resonance. The level bars show the dry instrument.

Autopilot finds paths through vacant squares and scores reachable pushes, pulls and walks, including the robot's final weight. It introduces another weight near balance or after a run of moves. At twelve objects plus the robot it keeps playing the existing layout. A trapped robot stops Autopilot. Undo or reset to free it.

## Working with TapeSister

- **Sound** travels through the existing FM bus and SYNTH capture tap. Check FM level and routing in F9 if the meters move but you hear nothing.
- **Tile** takes a snapshot of up to the first four seconds of the current sample, including a rendered FM or Spectral tile. Its amplitude envelope drives the selected body's tuned modes. Unassign releases the snapshot. Editing the original will not change this sound.
- **Link Card** connects a selected Mosaic card to the selected body. Its position and mass trim stereo levels during playback. Card settings, transport and pitch stay intact. A card follows one object at a time. Unlink or stop to restore its normal mix. Existing recordings retain their original pitch.
- **Rec** streams this instrument's dry stereo output to a unique WAV in Captures. It excludes downstream effects and the rest of Mosaic. Press Rec again to finish. Use TapeSister's program recorder to include other players and effects.
- **To Mosaic** finishes the current take or uses the last completed one. It adds a single EVENT ONCE card at the current playhead of the active scene, with normal Mosaic undo. Switch the event to Loop before extending it for repetition. If the scene is full or busy the take stays in Captures. Above 16,777,216 frames (about 5 min 50 s at 48 kHz), use the archived WAV through the usual import workflow to avoid automatically loading a long take during performance.

This first version is a live instrument. Closing it or replacing the project clears the board, links and snapshots. Record a performance to keep it. Project files and offline rendering use the resulting audio cards. There is no saved board, automation replay, gamepad or separate challenge mode in this version.

## Performance checks

The closed state has no renderer, simulation, sample buffers, recorder worker or running voices. The control thread computes physics, note coefficients and paths. The device callback runs at most fourteen three-mode voices including the plate. Only a recording starts a disk writer. The window skips minimized redraws, slows down at rest and stops repainting an idle board.

For a hardware check open F12 with a familiar arrangement playing. Compare callback load and underruns before opening, during fast Autopilot, while minimized and after closing. Try a card link, record a short take and check its WAV before saving a test copy of the project. Run the controller and audio regression with `ctest --test-dir build -R counterweight --output-on-failure`.
