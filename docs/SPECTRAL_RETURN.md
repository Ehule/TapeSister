# Spectral Return

A seeded, image-played FM instrument on the FM bus. It runs independently of Mosaic. You can layer it with a score, route the bus through the FX Canvas or capture the synth output.

## First performance

1. In the matching Hostile Recall build, load a still pool or open a Spatial Recall pool. For a first listen try a single picture on screen, TapeSister input and full influence. Wait for the picture to appear.
2. In Hostile Recall's Network Link enable **Spectral Return** and apply. On one PC use local mode. For two PCs choose the Hostile Recall PC's LAN address and the permitted TapeSister sender. In TapeSister's **HR Network** set the matching destination IP and UDP port (default 9011).
3. In the FX Canvas (Shift+F9), click **Spectral**. Ctrl+Alt+K also opens it. Set the FM output to an audible level. Choose a root and scale or tap individual keys. Click **Run**. Look for **RX LIVE**. A numbered HR Send, microphone, audio cable and Mosaic clip are all optional.
4. Listen to the same mask with **Archive Mix** at zero and at 50%. Set **Project** to zero to hear the effect of the original picture without adding stripes to it. Raise Project to let the previous composite change the next sound.
5. **Space** toggles the instrument while its window has focus. **Escape** or closing the window leaves the performance running. Reopen it to stop. Shift+Backspace is the global DSP panic.

## How to play it

- **Root** transposes the mask. **Scale** cycles minor pentatonic, natural minor, major, Dorian, Phrygian, root and fifth, and octaves. Clicking keys makes a custom selection. At least one must remain on. The anchor is the first enabled pitch class from the root upward. Indicators above keys show sounding choices.
- **Seed** generates a new tile and note sequence. Right-click goes back. Ctrl+C copies the eight hex digits and Ctrl+V pastes them. Right-click steps other selectors backwards too.
- **Archive Mix** interpolates between the seed and a blend of that tile with the returned brightness map. Use Normal at 100% to play just the image through the mask. Screen, Multiply, Overlay, Darken, Lighten and Difference combine both inputs. The 48 columns are grouped four per pitch class, C through B. Disabled groups are zeroed before playback and projection.
- **Sweep** sets the nominal seconds to scan the 24 rows, alternating down and up. Energy in each group weights note choices and amplitudes. Texture changes overtone balance and FM depth. The low anchor sustains under two slower moving parts. **FM** selects harmonic ratios, free ratios or no modulation. The mask constrains note fundamentals. Harmonics and FM sidebands can extend beyond those pitches.
- **Auto** sends a Next memory cue after each sweep. Measured synth level changes the speed and visual focus. Brightness affects phrasing and can steer associative selection. Even a black frame advances. Turn Auto off for a separately cued performance. Hostile Recall can still respond to its other inputs.
- **Project** sets the level of the masked spectral image mixed into Hostile Recall, capped at 65%. **Volume** is the instrument's level before the shared FM gain. **Hold** freezes the incoming map while the scanner and outgoing link keep running. Turn Auto off as well to stop sending picture changes.
- **Save** replaces one local snapshot next to the config file (suffix `.spectral`). **Recall** loads the settings and holds the saved input if present. Stop and run again with that held input to restart a particular sound. Release Hold to follow the pool. A live performance depends on the order and timing of pictures. Capture the audio to preserve the complete performance. The snapshot is separate from projects and never auto-starts the instrument.

## Link behavior

Run works locally with the seeded tile if Hostile Recall is absent. **WAIT HR** indicates that there is no fresh reply. Unheld input falls back to the tile after 1.2 seconds. Check Network Link, the selected input, and the allowed sender if this persists. A stopped instrument sends no requests.

While running, TapeSister sends the 48 × 24 masked grid, level, brightness, sweep count and control flags to the HR Network destination up to about 12 times per second. Hostile Recall replies to that UDP source port with a delayed 48 × 24 brightness map of the composited output. The map can reveal shapes. Use a trusted network. These packets are unencrypted. Both operations run outside the audio callback.
