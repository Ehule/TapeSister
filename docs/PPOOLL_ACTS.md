# ppooll acts in FX Canvas

Open **+ Effect → PPOOLL ACTS** or **Ctrl+K → PPOOLL**. Type a name such as
**flop**, **kafka** or **rm@**. **Tab** auditions the selection, **Shift+Tab**
plays the dry input, and **Enter** inserts an independent card. **Pin** keeps
an act beside your SunVox favorites in **Pinned**. Type **core** or
**community** to narrow the list. The default view shows playable entries.
**All 177** also shows dimmed entries that still need implementation.
Those entries will never create substitute cards.

The reference is the top-level acts in ppooll 9.0.3 and the v9 contributions
collection. This inventory includes 140 core and 37 community entries, including
utilities and visual acts. It excludes in-progress and fix folders. The 36
playable native adaptations comprise 13 new audio card types, 14 entries
using existing audio engines, and 9 Modulator setups. The last two groups
share engines, so the browser count measures available names. These are
TapeSister implementations with their own controls and sound. They do not
load Max, read Max presets or promise sample-identical output.

## Play a region with flop

1. Choose a tile or highlight part of one in Sample. Switch **Plucks** to
   **Sample** in the browser, preview **flop**, and press **Enter**. The
   selected audio is copied to this card. A single selection can be up to
   ten minutes long. Route the output to a bus.
2. Double-click the card. Drag on the waveform to mark a region. Use the
   wheel on Pitch for semitone steps. **Edit End** changes the second
   control between length and the end of the interval.
3. Choose **Saw** for forward playback, **Tri** to travel back and forth,
   or another lookup curve to reshape the read position. Reverse inverts
   the direction. Smooth modes take new region settings at the next wrap.
   Quick modes follow the sliders. Choose a raw loop, an envelope or
   overlapping reads. **Keep Time** uses a half-second cycle at zero pitch.
4. Enable **One Shot** and press **Trig** to restart the region. Use
   **Load Tile** to change the material and **Live** to follow a cable.

For a shared tape, patch one **buffer_host** (Living Buffer) directly to
several **flop** cards in Live mode. Hold the writer to work on a fixed
recording. Each reader keeps its own region and transport. A single direct,
non-delayed Living Buffer cable selects the shared history. Without that
connection, Live uses a local two-second rolling input.

## Play the three heads of kafka2

Search **kafka** for the community act **kafka2**. The engine builds on
TapeSister’s [existing Kafka work inspired by Bahiamansa](CREDITS.md).
Connect a source and an output. Open the card to set the first head's delay,
the second head's full-tape scrub and the third head's shorter span. The first
two heads have separate feedback controls. The second and third use the ten
forward and reverse rates from the Sister Machine engine. Mix and Output
affect the full card. Duck follows the card input.

Each instance has its own 40-second stereo tape and independent head state.
**Capture** toggles writing and hold. **Clear** drops only this card's
history. The engine uses a fixed backing store of about 22 MiB at 48 kHz
per card, plus working memory. There is no connection to global Sister
Machine transport or memory.

## Recall and control

Project and instrument files retain act identity, settings and connections.
Audio in a loaded tile, recorded tape, current play position and live holds
are performance state. Keep recordings as tiles and reload tile audio after
opening a project. Configure Modulator or a group Surface to move the primary
sliders, Kafka levels, feedback, Wow, Drop and filter settings or the flop
ramps. Double-click a control act to assign a destination. Its browser
audition uses a temporary filter so you can hear the motion.

## Playable inventory

| Act | Collection | Implementation | What to try |
| --- | --- | --- | --- |
| `arpanner` | Core | Existing audio engine | Stereo auto pan / motion rate and depth. |
| `bandfollower` | Core | Modulator setup | Four independent band envelopes / connect a key and map the lanes. |
| `beast` | Core | Existing audio engine | Rewriting oscillator / seed it from a tile or a cable. |
| `beauty` | Core | Existing audio engine | Four coupled delays / tune each return separately. |
| `brown` | Core | New audio card | Brownian noise / clock, step size and DC rejection. |
| `buffer_host` | Core | Existing audio engine | Living Buffer / shared rolling tape. Add independent readers. |
| `chaos` | Core | Modulator setup | Lorenz attractor / three related modulation paths. |
| `chebyshev@` | Core | New audio card | Harmonic waveshaper / blend neighboring polynomial orders. |
| `chorus@` | Core | New audio card | Stereo modulated delay / rate, depth and feedback. |
| `distort@` | Core | New audio card | Bit reduction, sample hold and hard clipping. |
| `eq@` | Core | Existing audio engine | Editable stereo EQ / open the equalizer for band controls. |
| `euclid` | Core | Modulator setup | Four Euclidean pulse lanes. Preview drives a filter. |
| `flop` | Core | New audio card | Loop or trigger a tile, a Living Buffer or live input. Double-click to edit the region. |
| `frack` | Core | Modulator setup | X/Y gesture lanes / open Surface to play and record. |
| `gg.rainer` | Core | Existing audio engine | Grain cloud / single pitch, dense overlapping grains. |
| `kk.rainer` | Core | Existing audio engine | Grain cloud / scattered octaves and variable position. |
| `kompressor` | Core | Existing audio engine | Stereo compressor with sidechain and editable dynamics. |
| `limi` | Core | New audio card | Stereo peak limiter / threshold, release and makeup. |
| `modul.ator` | Core | Modulator setup | Draw a looping curve and map its range to another card. |
| `morph` | Core | Existing audio engine | Two spectral inputs / hold either side and blend. |
| `noize@` | Core | New audio card | Interpolated noise / clock, cutoff and resonance. |
| `overdrive@` | Core | New audio card | Soft drive with asymmetry and a tone filter. |
| `prdelay@` | Core | New audio card | Independent left and right delays with crossed feedback. |
| `pulse@` | Core | Modulator setup | Tempo pulse lanes with different periods. |
| `random@` | Core | Modulator setup | Stepped sample and hold / four independent patterns. |
| `rm@` | Core | Existing audio engine | Ring mod / internal oscillator or external carrier on B. |
| `spectral_sins` | Core | Existing audio engine | Partial Choir / eight resonating bands with tuning and decay. |
| `svf2@` | Core | New audio card | State-variable filter / low, band, high and notch. |
| `transientshaper` | Core | Existing audio engine | Transient processor / reshape the attack and body. |
| `walk` | Core | Modulator setup | Four seeded step walks. Preview drives a filter. |
| `abl.crackle@` | Community | New audio card | Sparse impulses / density, intensity and color. |
| `abl.wander@` | Community | Modulator setup | Smooth random movement / map lanes to any card. |
| `choppa@` | Community | Existing audio engine | Wavesets / repeat slices between positive zero crossings. |
| `kafka2` | Community | New audio card | Independent 40 s tape / delay, scrub and span. Double-click for all three heads. |
| `lpg@` | Community | New audio card | Low-pass gate / follow transients, decay and VCA balance. |
| `rc_cocolase` | Community | Existing audio engine | Shuttle / two reversible readers. Load a tile or connect live audio. |
