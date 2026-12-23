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
utilities and visual acts. It excludes in-progress and fix folders. There are **81 insertable
cards**, including 72 audio and monitoring entries and 9 control setups. The
remaining 96 are listed for reference. Counts refer to named acts. Some
share a TapeSister engine. These native adaptations have their own parameter
ranges and sound. They do not load Max or Max presets.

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

## Sources and percussion

Search for **source** in the ppooll tab and audition with Tab. A source can
play directly into a bus. Start at low monitor gain. Double-click to see
its output trace. The first six controls can be mapped independently. Use
the bottom row for mix, gain and bypass time. Right-click to reset a slider
to that specific act’s default.

For external processing, feed **fmrm** or **mc.mod** and raise Ring. The
External controls on **LFFO** and **frequenzteiler** use the incoming signal
for multiplication or pitch tracking. In **snare@**, **gongue@** and the
other clocked percussion cards, set Rate to zero for manual strikes.
Use Trigger on the panel or send hit events. No sequence is required.

## Tone and dynamics

Try **snare@ → abl.modalres@ → threekomp**. Raise decay, then sweep the
material control to pull the upper modes out of tune. The compressor uses
linked stereo detection in each of three bands. **feedbacker** has a
bounded internal return. Start with Return low and raise it slowly.
**fffb@** and **rez@** each use eight bands in this version. **TFF** has
four harmonic filters. **waveshapers@** morphs between six curves.

## Echoes, loops and rooms

In **delayloops**, each pair of time and feedback controls owns its
own line. Set a feedback to 100% to hold that line. **freeverb@** and
**multitap** freeze above 50%. Feed them some sound first.
**ellipsis@** has two heads, with reverse below center and unity at 75%.
**erbe@** can reverse the lead-in to the room. The five **efx.st** cards
each have their own signal path and share the card's stereo memory.

## Recall and control

Project and instrument files retain act identity, settings and connections.
Audio in a loaded tile, recorded tape, current play position and live holds
are performance state. Keep recordings as tiles and reload tile audio after
opening a project. Configure Modulator or a group Surface to move the primary
sliders, Kafka levels, feedback, Wow, Drop and filter settings or the flop
ramps. Double-click a control act to assign a destination. Its browser
audition uses a temporary filter so you can hear the motion.

## Playable inventory

| Act | Collection | Card | What to try |
| --- | --- | --- | --- |
| `animator@` | Core | Filter or dynamics | Four moving band levels. Sweep the phase spacing or offset the right channel. |
| `arpanner` | Core | Audio | Stereo auto pan / motion rate and depth. |
| `bandfollower` | Core | Modulator setup | Four independent band envelopes / connect a key and map the lanes. |
| `beast` | Core | Audio | Rewriting oscillator / seed it from a tile or a cable. |
| `beauty` | Core | Audio | Four coupled delays / tune each return separately. |
| `benjolino` | Core | Source | Two oscillators clock a shift register through a resonant low-pass filter. |
| `brown` | Core | Audio | Brownian noise / clock, step size and DC rejection. |
| `buffer_host` | Core | Audio | Living Buffer / shared rolling tape. Add independent readers. |
| `chaos` | Core | Modulator setup | Lorenz attractor / three related modulation paths. |
| `chebyshev@` | Core | Audio | Harmonic waveshaper / blend neighboring polynomial orders. |
| `chorus@` | Core | Audio | Stereo modulated delay / rate, depth and feedback. |
| `cloud` | Core | Source | Eight moving sine voices wander between stereo pitch and amplitude distributions. |
| `delayloops` | Core | Delay or reverb | Three panned delay lines. Push one feedback fully up to close its input and loop. |
| `distort@` | Core | Audio | Bit reduction, sample hold and hard clipping. |
| `eq@` | Core | Audio | Editable stereo EQ / open the equalizer for band controls. |
| `euclid` | Core | Modulator setup | Four Euclidean pulse lanes. Preview drives a filter. |
| `feedbacker` | Core | Filter or dynamics | A level follower drives a filtered feedback loop. Return pushes it toward a howl. |
| `fffb@` | Core | Filter or dynamics | Eight parallel band-pass filters with variable spacing, alternating pan and gain. |
| `flop` | Core | Loop player | Loop or trigger a tile, a Living Buffer or live input. Double-click to edit the region. |
| `fmrm` | Core | Source | FM carrier and modulator. Raise Ring to multiply the incoming sound. |
| `frack` | Core | Modulator setup | X/Y gesture lanes / open Surface to play and record. |
| `freeverb@` | Core | Delay or reverb | Eight damped combs and four diffusers per side. Raise Freeze past halfway to hold. |
| `frequenzteiler` | Core | Source | Four saw subharmonics. External follows positive input crossings. |
| `gg.rainer` | Core | Audio | Grain cloud / single pitch, dense overlapping grains. |
| `gverb@` | Core | Delay or reverb | A four-line stereo room with early reflections and adjustable predelay. |
| `kk.rainer` | Core | Audio | Grain cloud / scattered octaves and variable position. |
| `kompressor` | Core | Audio | Stereo compressor with sidechain and editable dynamics. |
| `LFFO` | Core | Source | Shaped oscillator with smooth drift and clipping. External multiplies a cable. |
| `limi` | Core | Audio | Stereo peak limiter / threshold, release and makeup. |
| `mc.mod` | Core | Source | Stereo oscillator with phase tilt, per-cycle jitter and folding. Raise Ring for AM. |
| `modul.ator` | Core | Modulator setup | Draw a looping curve and map its range to another card. |
| `morph` | Core | Audio | Two spectral inputs / hold either side and blend. |
| `multitap` | Core | Delay or reverb | Eight taps. Spread the echoes unevenly or freeze the feedback loop. |
| `noize@` | Core | Audio | Interpolated noise / clock, cutoff and resonance. |
| `normalize` | Core | Filter or dynamics | Lift quiet sounds toward Breakpoint. Threshold limits the boost near silence. |
| `oscbank@` | Core | Source | Eight weighted partials with variable harmonic stretch and frequency scatter. |
| `overdrive@` | Core | Audio | Soft drive with asymmetry and a tone filter. |
| `paf@` | Core | Source | Phase-aligned formant synthesis with variable bandwidth and vibrato. |
| `prdelay@` | Core | Audio | Independent left and right delays with crossed feedback. |
| `pulse@` | Core | Modulator setup | Tempo pulse lanes with different periods. |
| `pulsegen` | Core | Source | Trigger a decaying resonant impulse. Set Rate to zero for manual strikes. |
| `random@` | Core | Modulator setup | Stepped sample and hold / four independent patterns. |
| `rez@` | Core | Filter or dynamics | Eight tuned resonators. Scatter moves individual partials away from the harmonic series. |
| `rm@` | Core | Audio | Ring mod / internal oscillator or external carrier on B. |
| `sinsE` | Core | Source | Staggered sine envelopes. Strike to restart all partials. |
| `sinus` | Core | Source | Stereo sine pair with an adjustable octave grid, fine tuning and tremolo. |
| `spectral_sins` | Core | Audio | Partial Choir / eight resonating bands with tuning and decay. |
| `svf2@` | Core | Audio | State-variable filter / low, band, high and notch. |
| `TFF` | Core | Filter or dynamics | Four harmonic resonances with independent band levels and a common tuning. |
| `threekomp` | Core | Filter or dynamics | Three linked stereo compressors with separate thresholds below 200 Hz and above 2 kHz. |
| `transientshaper` | Core | Audio | Transient processor / reshape the attack and body. |
| `w_filter` | Core | Filter or dynamics | Cascade up to four low, band, bell, notch or high filters. Gain centers at unity. |
| `walk` | Core | Modulator setup | Four seeded step walks. Preview drives a filter. |
| `wavelets` | Core | Source | Windowed wave trains with a resonant high-pass. Trigger from the panel or hits. |
| `waveshapers@` | Core | Filter or dynamics | Morph between soft clipping, sine, fold, polynomial, rectifier and hard clipping. |
| `wrapfilter` | Core | Filter or dynamics | Wrap loud excursions before a resonant cascade. Flavour sweeps low to high. |
| `x_filter` | Core | Filter or dynamics | Input level moves a cascaded low or high cut. Raise Ripple for a resonant edge. |
| `abl.crackle@` | Community | Audio | Sparse impulses / density, intensity and color. |
| `abl.modalres@` | Community | Filter or dynamics | Excite eight damped modes. Morph from a harmonic string toward an inharmonic plate. |
| `abl.wander@` | Community | Modulator setup | Smooth random movement / map lanes to any card. |
| `avdog@` | Community | Source | Swept struck resonator with coupled excitation and saturation. |
| `choppa@` | Community | Audio | Wavesets / repeat slices between positive zero crossings. |
| `colloquial` | Community | Filter or dynamics | Saturate and flutter a narrow-band signal. LoFi lowers sample rate and bit depth. |
| `efx.stap@` | Community | Delay or reverb | Trace a moving fragment of a clipped, sine-shaped recording at reduced resolution. |
| `efx.step@` | Community | Delay or reverb | Scale-quantized resonant comb, short diffuser and level compensation. |
| `efx.stnp@` | Community | Delay or reverb | Randomly retune resonant, overdriven echoes and filter the repeat path. |
| `efx.sttp@` | Community | Delay or reverb | Resonate the input before a stepped, all-pass diffused delay. |
| `efx.stxp@` | Community | Delay or reverb | Read a resonant recording through overdrive, sine folding and decimation. |
| `ellipsis@` | Community | Delay or reverb | Two moving heads read one filtered loop. Spread the heads apart with Pan. |
| `erbe@` | Community | Delay or reverb | Modulated reverb. Crossfade the predelay between forward and reversing windows. |
| `feedbliss` | Community | Delay or reverb | Filtered random motion bends the feedback delay around Offset. |
| `fNw` | Community | Delay or reverb | Four resonant paths shuffle their tuning as they feed each other. |
| `gongue@` | Community | Source | Metallic gong modes. Excite with a strike or a live cable. |
| `kafka2` | Community | Three-head tape | Independent 40 s tape / delay, scrub and span. Double-click for all three heads. |
| `kocyu@` | Community | Delay or reverb | Two coordinate pairs steer a cross-coupled pair of filtered, stepped delays. |
| `lpg@` | Community | Audio | Low-pass gate / follow transients, decay and VCA balance. |
| `rc_cocolase` | Community | Audio | Shuttle / two reversible readers. Load a tile or connect live audio. |
| `romb` | Community | Delay or reverb | Cut lows and highs inside a modulated four-line room. Trail stretches the tail. |
| `snare@` | Community | Source | Tuned snare body with a filtered noise tail and a short click. |
| `ultrasound@` | Community | Filter or dynamics | Excite a capped high resonance with signal and noise. Track follows input level. |
| `velour@` | Community | Filter or dynamics | Transient-triggered sine and sinc clusters over a stepped input texture. |
