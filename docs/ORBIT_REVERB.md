# Orbit Reverb

Open **FX Canvas → + Effect → Orbit Reverb**. It sits next to Reverb.
Patch a live input, Mosaic bus, tile or other source into Orbit and route
its output to the destination. For a parallel send with a separate dry path,
set Mix to 100% in both positions. Double-click the card or use **Edit Orbit**.

Orbit is an original stereo interpretation of the twelve Eventide Space effect
families. It runs in TapeSister on the CPU. It needs no plug-in, firmware or
external hardware. The original TapeSister Reverb and its projects keep their
existing behavior.

## Playing the card

- A new card starts on **071 Splitter Verb**. Type a number from 1 to 100
  and press Enter. Up and Down load adjacent programs. Left and Right browse
  banks of ten. The numbered shortcuts at the bottom left jump to the bank
  starting with that number. Click a preset to load it.
- The twelve algorithm buttons recall programs 001 through 012. Loading
  a program replaces both knob positions and the hold and sync settings.
  Duplicate the card first to keep several edits available at once.
- **A** recalls and edits the chart position. **B** recalls and edits a
  second position designed for TapeSister. Slide **Morph** between them.
  At intermediate settings, sliders edit the last selected position.
  The small mark under each slider shows the other position. Both positions
  share the same algorithm. A star beside the title marks an edited program.
- Drag or use the mouse wheel. Hold Shift while scrolling for fine adjustments.
  Right-click a control to restore its preset value. **Reset** recalls the
  current program. **Bypass** uses the card's ordinary transition time.
  Escape cancels a number in progress or returns to the canvas.
- The inspector exposes the A controls, output, bypass fade and morph.
  A Modulator can address those A knobs, Mix, Output or Morph. For a single
  expression gesture, assign a lane to **A/B Morph**. If a map targets
  a knob number, the assignment follows that knob when changing algorithms.
- **Live** lets the tail decay. **Infinite** admits new sound while the tank
  sustains. **Freeze** stops new input to the tank. **Freeze A** holds only
  the first DualVerb tank. A program loaded frozen captures half a second
  from the first audible input. Project recall saves settings and positions,
  including hold mode. Delay memory and captured audio are transient.
- Programs with note-based times start at the fixed times printed or derived
  from the chart. **Sync** scales starred time controls to the master clock.
  Values on screen are at the original BPM. Very slow tempos stop at each
  control's maximum. TremoloVerb offers aligned or quarter-cycle stereo pulses.

## The twelve starting programs

| Number | Algorithm | What to listen for |
| --- | --- | --- |
| 01 | Hall | Separate low and high decay multipliers and three-band level shaping |
| 02 | Room | Discrete early reflections blended into a short diffuse field |
| 03 | Plate | Dense diffusion, transducer distance, low and high damping |
| 04 | Spring | Dispersive reflections, fractional spring count and input tremolo |
| 05 | DualVerb | Two four-line tanks with independent delay, size, tone, resonance and decay |
| 06 | Reverse | Overlapping reversed windows, rising reflections, late dry tap and forward tail |
| 07 | ModEchoVerb | Modulated reverb into a filtered, recirculating echo |
| 08 | Blackhole | Forward or inverse gravity, moving delay taps and feedback around the tank |
| 09 | MangledVerb | Wobbling tail through three-band EQ, soft clip or overdrive and output trim |
| 10 | TremoloVerb | Seven wet-level waveforms, variable rate, depth and stereo phase |
| 11 | DynaVerb | Input or wet detection with gating, expansion, compression and dynamic reversal |
| 12 | Shimmer | Two overlapping pitch shifters, delayed trails and band-shaped feedback |

## Preset translation

The [Space numerical chart](https://www.eventideaudio.com/downloads/space-preset-settings)
is the reference for the 100 numbered positions in
[src/ts_orbit_presets.inc](../src/ts_orbit_presets.inc). The
[Space preset guide](https://s3.amazonaws.com/com.eventide.downloads/Product%2BManuals/SpacePresetGuide.pdf)
helps identify abbreviated titles and performance gestures.
[Eventide's Space documentation](https://www.eventideaudio.com/downloads/?product=Space)
describes the control functions. The chart supplies one snapshot.
B positions are editable interpretations. The signal paths, parameter curves,
switching, feedback protection and time limits are TapeSister's own.
No listening comparison with a physical Space was used to tune this version.

- Paired level displays map to a continuous crossfade with both sides at
  full level in the middle. DualVerb exposes two additional sliders for the
  second size and resonance. Signed pitch values are in cents.
- **021 Echospace of God** has a 37.8 s tail and 529 ms echo.
  **049 1985 Damage** uses Hall. **060 Sift Plate** uses 190 ms predelay.
- **067 Ghost Plate** follows the chart's Plate assignment. The descriptive
  guide calls it Reverse. **071 Splitter Verb** uses the chart's triangle
  at 10.4 Hz on A and the guide's square pulse on B.
- **085 A Bit Shakey** starts dry because the listed mix, depth and decay
  are zero. Select B or raise Morph for a 16.8 Hz tremolo without a pedal.
- **095 AmedeoBlackDrone** starts in Infinite. **097 Amedeo-Bass Shim**
  shifts both channels down 2,410 cents with a 1,000 ms pitch delay.

## Implementation and checks

The wet path uses an eight-line feedback delay network, or two independent
four-line networks, plus algorithm-specific filters, diffusers, taps and
modulators. Two engines per card allow a 62.5 ms program crossfade. Knob
changes glide over 20 ms. Delay lines are allocated during staging and
reset by invalidating the readable history. Rendering never clears a large
buffer on a preset change.

The matrix format stores a versioned Orbit record beside each Orbit effect.
Legacy type IDs are unchanged. Use a current build to reopen projects
containing Orbit. Tests cover the complete bank, stereo output, timing,
freeze, rapid switching, modulation, both rack formats and editor gestures.
Run the focused checks with
`ctest --test-dir build -R 'orbit|fx_canvas_controller' --output-on-failure`.
