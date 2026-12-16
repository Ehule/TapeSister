# Spectral Return

Play a bank of twelve seeded FM sounds, let a photograph shape them, or run an existing source through an image-controlled stereo filter. The pad bank runs independently of Mosaic.

## Play a held chord

1. Open **Spectral** in the FX Canvas (Shift+F9), press Ctrl+Alt+K, or Alt-click **Create** on the main screen. Ordinary Create still uses the usual FM generator.
2. Check the FM bus level. Click a pad or press its letter. The rows are **QWER**, **ASDF** and **ZXCV**. No connection to Hostile Recall is required.
3. Leave **Mode** on **Drone**. Choose a root and scale, or click the keyboard to leave just the notes you want. Try G, B♭ (A#) and D. Drone holds one voice per enabled pitch class with a lower anchor. The moving line changes level and tone while the chord stays put. **Motion** brings back the low sustained note and the two moving parts.
4. Right-click a pad or click its lock badge to keep it. Press **Create** or Enter to replace the seeds of every unlocked pad. Alt-clicking main Create again with this window open also regenerates those pads. **Lock** protects the recipe from batch edits. **Freeze** separately holds a photograph. Use both to keep a particular combination.
5. Click an active pad again to release it. Shift-play to add a layer, or switch **Solo Play** to **Layer**. Ctrl-click selects silently. Space toggles the selected pad, L toggles its lock and Backspace stops the bank. Escape or closing the window leaves playing pads running. Shift+Backspace is the DSP panic.

**Copy Mask to Free** copies the selected root, scale and note choices to every unlocked pad. Root transposes the mask. The first allowed note from the root upward is the anchor. One note must remain enabled. The mask controls fundamentals. FM sidebands and harmonics can extend beyond them. Choose Harmonic, Free or Off for FM. Right-click selectors to step backward. Ctrl+C and Ctrl+V copy and paste an eight-digit hexadecimal seed.

## Bring in a photograph

1. In Hostile Recall load a conventional pool or Spatial Recall pool. Start with a single image. In Network Link enable **Spectral Return**. For the detailed image, also enable **Include a recognizable 384 × 216 color preview on request** and apply. Use local mode on one PC. On two PCs set the Hostile Recall LAN address and allowed TapeSister sender. Use a trusted network. The image data is unencrypted.
2. In TapeSister's **HR Net**, enable the link with the matching Hostile Recall destination and UDP port (default 9011). Run a pad, turn on **Monitor** for a silent preview or enable the filter card. **Color** indicates a complete preview. **Luma** indicates a 48 × 24 brightness map. If the preview is disabled or incomplete the smaller map still works.
3. **Detail** controls the photo used for display and sound, from 12 × 6 to 384 × 216. **View** shows the actual resolution, capped by the incoming picture. Masked notes stay dimly visible. **Overlay** changes only the local stripes.
4. **Archive** at zero gives you the generated sound. At 50% the seed and selected blend share control. Normal at 100% reads the photo alone. Screen, Multiply, Overlay, Darken, Lighten and Difference combine the photo with the seed. Each group of four columns controls a pitch class from C through B. Disabled groups are silent in the synth and absent from the projection.
5. **Sweep** sets the nominal time for one pass, alternating down and up. **Auto** cues the next memory after each pass. Loudness affects sweep speed and brightness affects phrasing. **Project** controls the masked overlay sent back to Hostile Recall, up to 65%. Set it to zero to work with the underlying scene. When layering, the selected playing pad leads the link, otherwise the first playing pad does. Turn Auto off for separately cued pictures.

The link requests small maps up to 12 times a second and optional color at up to four frames per second. If replies stop for 1.2 seconds, unfrozen pads fall back to their seeds. **Freeze** keeps the current image locally while the sweep continues. Stop the pads, disable Monitor and bypass any active Spectral Return filters to stop requests.

## Filter another instrument in any key

In the FX Canvas enable routing and add **Spectral Return** from the effects menu. Connect a source such as EXT or Mosaic to its input, then connect its output to Main. Remove any parallel direct route if you want to hear just the effect. Open **Spectral** from the card to select a pad, photo and sweep speed. **Stop All** silences the pad synth while the filter keeps working.

- **Key Mask Off** is the default. Read the horizontal scan line from left to right as 48 overlapping frequency bands from bass through treble. White lets the signal through and dark areas attenuate it. The scan travels down the picture and back up. There is no pitch selection or tuning in this mode.
- **Key Mask On** uses the selected pad's note groups to weight narrow bands over seven octaves. It emphasizes existing frequencies around those pitches. It cannot retune an unrelated note.
- **Depth** sets the strength of the image. **Smooth** softens changes in brightness from 8 to 500 ms. **Mix** blends the processed and dry signals. For a subtle start try Depth 65%, Smooth 150 ms, Mix 70% and a 20-second sweep.
- Filters share the selected pad's raw incoming or frozen image and scanner, independent of Archive, Overlay and the pad's volume. If the pad is stopped the filter scans on its own. It sends no automatic picture cues or projection by itself. Without an image it fades back to dry.

## Keep a sound

**Save Bank** replaces one machine-local snapshot beside the config file (suffix `.spectral`). It includes all recipes and locks, frozen images and the selected pad's current photo if present. **Recall** stops the pads and restores the snapshot. Release Freeze to rejoin the live pool. Older single-pad snapshots open on pad one in Motion mode. Save the bank separately from the project.

**To Sample Tile** renders the selected sound with the current picture held fixed. Choose 1–32 seconds with **Loop**. This creates a stereo 48 kHz looping sample with a short wrap crossfade in an empty slot. Finish any recording and return to the sample bank first. Capture the bus in real time to keep a changing performance or layered pads.
