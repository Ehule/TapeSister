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
utilities and visual acts. It excludes in-progress and fix folders. There are **150 insertable
cards**, including 121 audio and monitoring cards, 27 Modulator setups
and two utilities. The remaining 27 are listed for reference. Counts refer to named acts. Some
share a TapeSister engine. These native adaptations have their own parameter
ranges and sound. They do not load Max or Max presets.

## Find and organize a card

Use **Left** and **Right** to move between the nine families, or click
the family name to show all families again. **Up** and **Down** select
a card. A search matches names, descriptions and controls. Exact act
names sort first. Pin the ones you use most.

- **_act_overview** opens the full index from a card on the canvas.
- **notepad@** stores 256 ASCII characters with the project. The first
  line appears on the card. Double-click to edit, Ctrl+Enter to save,
  or Escape to cancel.
- **bildsynthi** uses the current Spectral image row as a frequency
  mask. Open Spectral from the panel to load a picture. With no image,
  the filter passes the input with the normal spectral delay.

### Coverage since PR 314

| Stage | Additions | Insertable |
| --- | --- | --- |
| 19 | Original set including kafka2 and flop | 36 |
| 20 | 15 sources and percussion cards | 51 |
| 21 | 15 filters, dynamics and resonators | 66 |
| 22 | 15 rooms, echoes and community effects | 81 |
| 23 | 16 sample and live players | 97 |
| 24 | 11 two-input cards | 108 |
| 25 | 8 spectral processors and monitors | 116 |
| 26 | 17 Modulator setups | 133 |
| 27 | 8 first-order spatial and trajectory cards | 141 |
| 28 | 6 instruments, test sources and recorders | 147 |
| 29 | 1 image filter and 2 utilities | 150 |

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

## Working with a sample

Choose **Sample** in the browser before pressing **Enter** to take a copy
of the selection. In the performance panel, **Load Tile** replaces it
and **Live** returns to the input. **simproov** and **frantz@** also offer
**Load Bank** for up to 24 tiles, two seconds per tile. A single selection
can be up to ten minutes. Reload this performance memory after opening a
project. Capture the result if you want the sound to travel with the project.

Most live players alternate two short recording windows. **karma@**
overdubs its own continuous loop. **pHARM4@** runs four pitch shifters.
In **hardplay** and **xgroove@**, Speed is stationary at 50% and forward
at the original speed at 75%. Double-click a card for the six controls.

## Two-input cards

Route a stereo pair to the regular input **A**. Send a second pair to the
sidechain inlet **B**. For example, patch a drone into **A** of **equalAmp**
and percussion into **B** to animate the drone in eight frequency bands.
**selector@** switches each channel at halfway. **op@** offers add,
subtract, multiply, protected divide, minimum, maximum and absolute
difference in that order. The spatial and mixer cards operate on two
stereo inputs and one stereo output in this version.

## Watching and holding spectra

**scope@**, **analyze@** and **sonogram@** pass audio through. Open a panel
to see the trace, peak frequency, centroid, flatness or scrolling history.
**gizmo@** and the spectral processors use 512-sample windows with a
128-sample hop. Allow for 512 samples of delay on the wet path.

Feed **pr.spectfreeze** a sustained sound, then raise Freeze past halfway.
Rate can retrigger the capture. **pr.spectplay** records the most recent
128 frames. Lower Record past halfway to loop those frames. Speed is
stationary at 50% and forward at 75%. At 48 kHz the history spans 341 ms.

## Control acts

These cards open editable Modulator setups. Assign a lane to a target
before playing. Preview uses a temporary filter. **2Dsliders**, **nodes@**,
**snap@** and **trackpad_faders@** open the four-lane Surface. **kaos@**
and **rec_events** open Gesture for recording paths. **banger**, **period**
and **mc.random@** open Rhythm. Use the key input for **peakfollow@**,
**signaltocontrol** or the first pair of **envM** envelopes.

Random patterns are seeded and editable. Snapshots affect the assigned
controls. Recorded gestures preserve the control path within the lane
resolution. Neither captures an arbitrary Max session.

## A first-order soundfield on stereo cables

**spat.ambipanning@** handles encoding and stereo decoding in one card.
Assign **spat.ambicontrol@** to Azimuth, Elevation, Distance and Width.
For separate stages, use AmbiX first order with the following routing.

1. Feed the source to two **spat.ambiencode@** cards in parallel. Keep
   all parameters identical apart from Pair. Set the first to 1 + 2
   for W and Y, and the second to 3 + 4 for Z and X.
2. Keep both feeds fully wet, with no panning or level changes. Connect
   W Y to A, and Z X to B on **spat.ambidecode@** or **spat.ambimonitor@**.
   The monitor displays a power-weighted direction and height.
3. For **spat.ambitransform@** and **spat.abba@** use two copies in the
   same way. A-format uses LFU, RFD, LBD, RBU. FuMa uses W X Y Z.
   The converter follows the ppooll axis convention. **spat.uhj2b@** is
   experimental, uses a short quadrature filter and leaves Z silent.

Start with the signal well below full scale. The field converters are
linear so the four channels retain their level relationships. Extreme
gain, depth and width can push signals well over full scale, especially
with opposite-polarity inputs to **spat.uhj2b@**. Monitor after the
decoder and lower both feeds together if necessary.

## Playing and recording

**TSSSF** offers 25 mouse keys and a tuning blend. Strike a key again to
retrigger it. **gutterSynth** runs eight mutually coupled delays. **sev@**
can trigger sparse partials at each clock pulse. **demosound@** offers
test signals. **buffub** writes into a private region up to two seconds long.

**rec@** starts stopped. Click **Rec**, then **Stop** and **Keep** to copy
a take to a tile. It automatically stops after 60 seconds. Clear the take
before starting again when full. This version records to performance
memory and relies on TapeSister to save or export the tile.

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
| `2Dsliders` | Core | Modulator setup | Drag a surface for X and Y plus both inversions. Assign each lane to a parameter. |
| `_act_overview` | Core | Utility | Double-click to browse all 177 acts, filter by family and insert a card. |
| `analyze@` | Core | Spectral | Monitor the loudest bin, spectral centroid and flatness. Audio passes unchanged. |
| `animator@` | Core | Filter or dynamics | Four moving band levels. Sweep the phase spacing or offset the right channel. |
| `arpanner` | Core | Audio | Stereo auto pan / motion rate and depth. |
| `autocount@` | Core | Modulator setup | Stepped counters. Choose a mapped range and edit the curve to change the steps. |
| `bandfollower` | Core | Modulator setup | Four independent band envelopes / connect a key and map the lanes. |
| `banger` | Core | Modulator setup | Stagger four tempo triggers. Shift a lane in Rhythm to change its delay. |
| `beast` | Core | Audio | Rewriting oscillator / seed it from a tile or a cable. |
| `beauty` | Core | Audio | Four coupled delays / tune each return separately. |
| `benjolino` | Core | Source | Two oscillators clock a shift register through a resonant low-pass filter. |
| `bildsynthi` | Core | Spectral | Filter with the active Spectral image. Open Spectral to load a picture and scan it. |
| `brown` | Core | Audio | Brownian noise / clock, step size and DC rejection. |
| `buffer_host` | Core | Audio | Living Buffer / shared rolling tape. Add independent readers. |
| `buffub` | Core | Sample or live | Overdub live input onto a private copy of a region. Write at zero protects the recording. |
| `chaos` | Core | Modulator setup | Lorenz attractor / three related modulation paths. |
| `chebyshev@` | Core | Audio | Harmonic waveshaper / blend neighboring polynomial orders. |
| `chorus@` | Core | Audio | Stereo modulated delay / rate, depth and feedback. |
| `cll_cltl@` | Core | Spectral | A moving dot sweeps a spectral window. Degrade steps the signal ahead of the FFT. |
| `clocker@` | Core | Modulator setup | Four elapsed-time ramps, starting together on transport Home. Draw events along them. |
| `cloud` | Core | Source | Eight moving sine voices wander between stereo pitch and amplitude distributions. |
| `control@` | Core | Modulator setup | Four assignable manual controls. Use the knob reader to link one parameter to another. |
| `delayloops` | Core | Delay or reverb | Three panned delay lines. Push one feedback fully up to close its input and loop. |
| `demosound@` | Core | Source | Calibration source. Choose sine, triangle, pink noise, white noise or a click train. |
| `distort@` | Core | Audio | Bit reduction, sample hold and hard clipping. |
| `envM` | Core | Modulator setup | A bank of one-shot envelopes. Key edges and hits retrigger separate pairs. |
| `eq@` | Core | Audio | Editable stereo EQ / open the equalizer for band controls. |
| `equalAmp` | Core | Two inputs | Match eight bands of input A to the amplitudes in B. Floor protects quiet bands. |
| `euclid` | Core | Modulator setup | Four Euclidean pulse lanes. Preview drives a filter. |
| `feedbacker` | Core | Filter or dynamics | A level follower drives a filtered feedback loop. Return pushes it toward a howl. |
| `fffb@` | Core | Filter or dynamics | Eight parallel band-pass filters with variable spacing, alternating pan and gain. |
| `flop` | Core | Loop player | Loop or trigger a tile, a Living Buffer or live input. Double-click to edit the region. |
| `fmrm` | Core | Source | FM carrier and modulator. Raise Ring to multiply the incoming sound. |
| `forbiddenP` | Core | Spectral | Shift, invert and hold the peaks of a spectral mask. Noise can excite the filter. |
| `frack` | Core | Modulator setup | X/Y gesture lanes / open Surface to play and record. |
| `freeverb@` | Core | Delay or reverb | Eight damped combs and four diffusers per side. Raise Freeze past halfway to hold. |
| `frequenzteiler` | Core | Source | Four saw subharmonics. External follows positive input crossings. |
| `gg.rainer` | Core | Audio | Grain cloud / single pitch, dense overlapping grains. |
| `gizmo@` | Core | Spectral | Shift spectral peaks in pitch. Detune the stereo channels or add slow pitch drift. |
| `gverb@` | Core | Delay or reverb | A four-line stereo room with early reflections and adjustable predelay. |
| `hardplay` | Core | Sample or live | Play a region forward or backward. Shuffle jumps between chunks on the next wrap. |
| `kaos@` | Core | Modulator setup | A gesture pad with correlated X and Y motion. Draw a new path or take over by hand. |
| `karma@` | Core | Sample or live | Loop and overdub the live input. A loaded sample is a read-only starting layer. |
| `kk.rainer` | Core | Audio | Grain cloud / scattered octaves and variable position. |
| `kompressor` | Core | Audio | Stereo compressor with sidechain and editable dynamics. |
| `LFFO` | Core | Source | Shaped oscillator with smooth drift and clipping. External multiplies a cable. |
| `limi` | Core | Audio | Stereo peak limiter / threshold, release and makeup. |
| `matriarch@` | Core | Two inputs | Position two independent stereo pairs with separate width and output gain. |
| `matrix@` | Core | Two inputs | A stereo output matrix. Route the two mono sums independently and flip polarity. |
| `mc.mod` | Core | Source | Stereo oscillator with phase tilt, per-cycle jitter and folding. Raise Ring for AM. |
| `mc.random@` | Core | Modulator setup | Eight stepped random control lanes. Reseed a lane with Hold in Rhythm. |
| `mcpanner` | Core | Two inputs | Pan input channels independently to new random positions with adjustable glide. |
| `mixer@` | Core | Two inputs | Two stereo faders, balance per pair and a link between faders. |
| `modul.ator` | Core | Modulator setup | Draw a looping curve and map its range to another card. |
| `morph` | Core | Audio | Two spectral inputs / hold either side and blend. |
| `mubugrain@` | Core | Sample or live | Scatter overlapping grains around a position and soften them through a low-pass. |
| `multitap` | Core | Delay or reverb | Eight taps. Spread the echoes unevenly or freeze the feedback loop. |
| `munger@` | Core | Sample or live | Randomize grain lengths, positions and stereo placement with independent voices. |
| `nodes@` | Core | Modulator setup | Move between four corner nodes. Each lane carries the weight of one corner. |
| `noize@` | Core | Audio | Interpolated noise / clock, cutoff and resonance. |
| `normalize` | Core | Filter or dynamics | Lift quiet sounds toward Breakpoint. Threshold limits the boost near silence. |
| `notepad@` | Core | Utility | Double-click to write a short patch note. The first line appears on the card. |
| `op@` | Core | Two inputs | Add, subtract, multiply, divide, minimum, maximum or difference. Rescale and clip. |
| `oscbank@` | Core | Source | Eight weighted partials with variable harmonic stretch and frequency scatter. |
| `overdrive@` | Core | Audio | Soft drive with asymmetry and a tone filter. |
| `paf@` | Core | Source | Phase-aligned formant synthesis with variable bandwidth and vibrato. |
| `peakfinder` | Core | Two inputs | Detect peaks on the left or from B. Gate or duck the delayed stereo signal. |
| `peakfollow@` | Core | Modulator setup | Map the level of the sidechain to controls with adjustable rise and decay. |
| `period` | Core | Modulator setup | Four different repeating periods, locked to tempo. Edit each rhythm independently. |
| `pHARM4@` | Core | Sample or live | Four overlapping pitch shifters. Center is unison. The outer limits are two octaves. |
| `pr.6groov` | Core | Sample or live | Sequence up to six slices. Shuffle selects a new slice on a clock edge. |
| `pr.spectfreeze` | Core | Spectral | Capture one advancing spectrum. Scan earlier frames or clock the captures with Rate. |
| `pr.spectplay` | Core | Spectral | Record a moving spectral loop. Stop Record and scrub the rate forward or backward. |
| `prdelay@` | Core | Audio | Independent left and right delays with crossed feedback. |
| `pulse@` | Core | Modulator setup | Tempo pulse lanes with different periods. |
| `pulsegen` | Core | Source | Trigger a decaying resonant impulse. Set Rate to zero for manual strikes. |
| `quant` | Core | Two inputs | Quantize bipolar signals into 1 to 25 steps per octave. Hold on a clock or B edges. |
| `random0_1-` | Core | Modulator setup | Seeded sequences of zeros and ones. Use as switches or map them to two values. |
| `random@` | Core | Modulator setup | Stepped sample and hold / four independent patterns. |
| `rec@` | Core | Recorder | Capture up to 60 seconds. Press Stop and then Keep to transfer the take to a tile. |
| `rec_events` | Core | Modulator setup | Record a gesture, keep its timing and loop the resulting editable control lanes. |
| `rez@` | Core | Filter or dynamics | Eight tuned resonators. Scatter moves individual partials away from the harmonic series. |
| `rm@` | Core | Audio | Ring mod / internal oscillator or external carrier on B. |
| `scope@` | Core | Spectral | Watch the waveform without changing the audio. Trigger locks on rising zero crossings. |
| `selector@` | Core | Two inputs | Select A or B for each side. Turn Link down to switch them independently. |
| `signaltocontrol` | Core | Modulator setup | Convert key edges into a pulse, decay, ramp and held level for mapped controls. |
| `simproov` | Core | Sample or live | Four simultaneous loops with independent levels. Load a bank or split one sample. |
| `sinsE` | Core | Source | Staggered sine envelopes. Strike to restart all partials. |
| `sinus` | Core | Source | Stereo sine pair with an adjustable octave grid, fine tuning and tremolo. |
| `snap@` | Core | Modulator setup | Store up to four snapshots of mapped controls. Move the surface to recall or blend. |
| `sonogram@` | Core | Spectral | Scroll through the last 208 spectra. Blend linear and logarithmic frequency scales. |
| `spat.abba@` | Core | First order | Convert A-format, AmbiX and FuMa in pairs. Use two identically set cards for four outputs. |
| `spat.ambicontrol@` | Core | Modulator setup | An editable four-lane orbit. Map to azimuth, elevation, distance and source width. |
| `spat.ambidecode@` | Core | First order | Decode first-order AmbiX to two virtual speakers. Connect W Y to A and Z X to B. |
| `spat.ambiencode@` | Core | First order | Encode the stereo input. Use two copies with Pair low and high for W Y and Z X. |
| `spat.ambimonitor@` | Core | First order | Monitor the soundfield on a compass and listen to a stereo decode. A is W Y, B is Z X. |
| `spat.ambipanning@` | Core | First order | Encode and decode a stereo source in one pass. Map Azimuth to an orbit. |
| `spat.ambitransform@` | Core | First order | Rotate, tilt or reflect an AmbiX field. Pair selects W Y or Z X. |
| `spat.uhj2b@` | Core | First order | Experimental horizontal UHJ decode to AmbiX pairs with a short Hilbert filter. |
| `spectral_sins` | Core | Audio | Partial Choir / eight resonating bands with tuning and decay. |
| `svf2@` | Core | Audio | State-variable filter / low, band, high and notch. |
| `TFF` | Core | Filter or dynamics | Four harmonic resonances with independent band levels and a common tuning. |
| `threekomp` | Core | Filter or dynamics | Three linked stereo compressors with separate thresholds below 200 Hz and above 2 kHz. |
| `timeline@` | Core | Modulator setup | Draw four long breakpoint lanes. Each lane loops over a different timeline. |
| `trackpad_faders@` | Core | Modulator setup | Use the four on-screen faders on the surface with a mouse or trackpad. |
| `transientshaper` | Core | Audio | Transient processor / reshape the attack and body. |
| `TSSSF` | Core | Source | Play 25 keys. Blend equal and just ratios, then filter the saw and pulse oscillators. |
| `vbap@` | Core | Two inputs | Pan two sources across a stereo speaker pair with rotation and bounce. |
| `w_filter` | Core | Filter or dynamics | Cascade up to four low, band, bell, notch or high filters. Gain centers at unity. |
| `walk` | Core | Modulator setup | Four seeded step walks. Preview drives a filter. |
| `wavelets` | Core | Source | Windowed wave trains with a resonant high-pass. Trigger from the panel or hits. |
| `waveshapers@` | Core | Filter or dynamics | Morph between soft clipping, sine, fold, polynomial, rectifier and hard clipping. |
| `wrapfilter` | Core | Filter or dynamics | Wrap loud excursions before a resonant cascade. Flavour sweeps low to high. |
| `x_filter` | Core | Filter or dynamics | Input level moves a cascaded low or high cut. Raise Ripple for a resonant edge. |
| `xgroove@` | Core | Sample or live | Shape the start and end of a repeating region with an adjustable envelope. |
| `abl.crackle@` | Community | Audio | Sparse impulses / density, intensity and color. |
| `abl.modalres@` | Community | Filter or dynamics | Excite eight damped modes. Morph from a harmonic string toward an inharmonic plate. |
| `abl.wander@` | Community | Modulator setup | Smooth random movement / map lanes to any card. |
| `avdog@` | Community | Source | Swept struck resonator with coupled excitation and saturation. |
| `choppa@` | Community | Audio | Wavesets / repeat slices between positive zero crossings. |
| `chucker@` | Community | Sample or live | Jump through stepped slices of the sample, changing the held sample rate. |
| `colloquial` | Community | Filter or dynamics | Saturate and flutter a narrow-band signal. LoFi lowers sample rate and bit depth. |
| `cstone@` | Community | Sample or live | Read a 32-row wavetable with two moving oscillators and crossfade between them. |
| `djrone` | Community | Two inputs | Crossfade two decks with three-band isolation. Cue sweeps the EQ from A to B. |
| `djrone_buff` | Community | Sample or live | Varispeed a region through a bit crusher, saturation and a low-pass filter. |
| `efx.stap@` | Community | Delay or reverb | Trace a moving fragment of a clipped, sine-shaped recording at reduced resolution. |
| `efx.step@` | Community | Delay or reverb | Scale-quantized resonant comb, short diffuser and level compensation. |
| `efx.stnp@` | Community | Delay or reverb | Randomly retune resonant, overdriven echoes and filter the repeat path. |
| `efx.sttp@` | Community | Delay or reverb | Resonate the input before a stepped, all-pass diffused delay. |
| `efx.stxp@` | Community | Delay or reverb | Read a resonant recording through overdrive, sine folding and decimation. |
| `ellipsis@` | Community | Delay or reverb | Two moving heads read one filtered loop. Spread the heads apart with Pan. |
| `erbe@` | Community | Delay or reverb | Modulated reverb. Crossfade the predelay between forward and reversing windows. |
| `feedbliss` | Community | Delay or reverb | Filtered random motion bends the feedback delay around Offset. |
| `fNw` | Community | Delay or reverb | Four resonant paths shuffle their tuning as they feed each other. |
| `frantz@` | Community | Sample or live | Retune a tile bank, step through it on a clock and change sampling resolution. |
| `gongue@` | Community | Source | Metallic gong modes. Excite with a strike or a live cable. |
| `gutterSynth` | Community | Feedback instrument | Eight tuned delay voices interact in a feedback matrix. Strike or feed the input. |
| `kafka2` | Community | Three-head tape | Independent 40 s tape / delay, scrub and span. Double-click for all three heads. |
| `kocyu@` | Community | Delay or reverb | Two coordinate pairs steer a cross-coupled pair of filtered, stepped delays. |
| `lk.stutz@` | Community | Sample or live | Repeat short stereo fragments. Offset the rates and speeds between channels. |
| `lpg@` | Community | Audio | Low-pass gate / follow transients, decay and VCA balance. |
| `oer_prcs` | Community | Sample or live | Drift through a recording while a moving resonant filter follows the playback head. |
| `r_seqh` | Community | Sample or live | Six-step slice sequencer with probabilistic rests and reversals. |
| `rc_cocolase` | Community | Audio | Shuttle / two reversible readers. Load a tile or connect live audio. |
| `rndloop` | Community | Sample or live | Pick a new loop within the position spread on clock pulses. |
| `romb` | Community | Delay or reverb | Cut lows and highs inside a modulated four-line room. Trail stretches the tail. |
| `sev@` | Community | Instrument | Trigger a probabilistic partial cluster with detuned stereo echoes. |
| `snare@` | Community | Source | Tuned snare body with a filtered noise tail and a short click. |
| `ultrasound@` | Community | Filter or dynamics | Excite a capped high resonance with signal and noise. Track follows input level. |
| `velour@` | Community | Filter or dynamics | Transient-triggered sine and sinc clusters over a stepped input texture. |

## Reference only

These entries are dimmed in **All 177**. They cannot be inserted or auditioned.

### Video and Jitter

`jit.2oscbank`, `jit.3m@`, `jit.blobs`, `jit.brcosa@`, `jit.buf`, `jit.buffer@`, `jit.copyprot.act`, `jit.display@`, `jit.grab@`, `jit.lcd@`, `jit.op@`, `jit.player`, `jit.slide@`, `jit.videoplanes`, `jit.videoplanesP`, `jit.world@`, `jit.ndi@`.

### Other acts

`amxd@`, `gamepad@`, `INmulti`, `link@`, `midikeys`, `SDIFter`, `tetris@`, `vst@`, `www`, `tst_ingp`.
