# Master Performance EQ

Master EQ adapts TapeSister to a room or sound system. Use it to remove excess low
end, roll off subsonic material, tame a resonance or harsh range, or make a broad
tonal adjustment. Click **EQ** in the main or Sister window to open the native
**Master / Room EQ** page. Opening the page does not change limiter state.

The compact **ROUTER F9** button beside OUT opens the [routing matrix](ROUTING_MATRIX.md).
The default path is Main → EQ → limiter → OUT 1/2. EQ and limiter are routable
nodes: direct hardware connections can bypass them. Global OUT gain and the
final linked hardware guard still apply. Legacy serial routing keeps EQ/limiter
after the Router stages.

Hover a button, graph node, or slider for **600 ms** to see help and shortcuts
in the bottom status line. Moving away restores the operation message. Fresh
messages take priority for 2.4 seconds over help for the same control.

Band/type buttons use compact widths. Limiter, OUT and Router have separate hit
areas on the bottom row. File recording uses one REC label in the header and its
persistent footer; it does not draw REC over the input-channel count or logo.

![Master / Room EQ](images/master-performance-eq.png)

## Live frequency spectrum and presets

**SPEC ON** overlays a teal live spectrum beneath the amber EQ response curve.
Both use the same logarithmic frequency axis. The **left** scale measures the EQ
curve's gain in dB; the **right** scale measures the audio spectrum in dBFS, from
0 to -96. The spectrum is tapped **after EQ and before the limiter and OUT** so
changing listening volume does not move the trace. Global EQ bypass lets you
compare the unfiltered mix with the filtered mix.

The analyzer combines the power of both channels, preserving visibility of wide
or opposite-phase stereo. It uses a 4096-frame Hann-windowed FFT with quick attack
and a falling trace, normally refreshed at 10 Hz. Peaks are per-bin amplitudes,
not an overall output meter. Low sample rates take longer to gather a full frame.
**SPEC OFF**, closing the EQ, covering it with another panel, or minimizing/hiding
the main window suspends capture and analysis. Reopening starts a fresh capture.
Spectrum display state is temporary and does not change saved EQ settings.

Standalone **FX Canvas EQ** cards and EQ slots in both the original pedalboard
and independent canvas pedalboards also show a live **POST EQ / DBFS** spectrum.
It measures that card or child's output, before the next effect in its chain.
**SPEC ON/OFF** is available in their EQ editor. Reordering slots preserves the
observed child identity; switching EQs starts a fresh capture. Closing, hiding,
or minimizing the EQ window suspends observation, while minimizing the main
workspace alone leaves a visible EQ editor updating.

An original-pedalboard EQ assigned to multiple heads combines their spectral
power. Each head is captured separately, so different audio paths cannot be
interleaved into a false frequency trace. Analysis runs on the UI thread at
10 Hz; the audio thread only copies bounded captures for the visible editor.

![Live post-EQ spectrum with the filter response](images/master-eq-spectrum.png)

**PRESETS** opens eight starting shapes. Selecting one enables EQ, clears band
solo, and uses the existing smooth filter transitions. Limiter, OUT, tiles,
effects and playback retain their settings. All bands remain editable; the label
changes to **CUSTOM** after changing a preset's band settings. The resulting
bands save with the project/session through the existing EQ fields.

| Preset | Starting shape |
| --- | --- |
| Flat | Neutral bands, EQ enabled |
| Rumble Cut | 30 Hz high-pass |
| Less Boom | 30 Hz high-pass, -3 dB shelf at 150 Hz, broad -2 dB at 250 Hz |
| Warm | +2 dB low shelf at 180 Hz, -2 dB high shelf at 5.5 kHz |
| Presence | 35 Hz high-pass, -1.5 dB low shelf at 180 Hz, broad +2 dB at 2.5 kHz |
| Air | +2 dB high shelf at 9 kHz |
| Soften Highs | -3 dB high shelf at 3.5 kHz, broad -1.5 dB at 6.5 kHz |
| Telephone | 350 Hz high-pass, 3.5 kHz low-pass, broad +2 dB at 1.4 kHz |

These are starting points to adjust by ear. The spectrum shows TapeSister's
internal signal; it does not measure the room acoustically. Escape or clicking
outside the preset list dismisses it without loading a preset. In MIDI-learn
mode, preset loading is inactive.

![EQ preset picker](images/master-eq-presets.png)

## Program EQ mode

Click **FIVE BAND** at the top of the Master EQ or an effect EQ editor to switch
to **PROGRAM EQ**. Each instance remembers both sets of controls. The existing
EQ ON / EQ BYPASS switch controls the complete response. For a first listening
pass, click **ZERO GAINS**, play a passage, and compare EQ ON with EQ BYPASS.
ZERO GAINS also engages a bypassed Program EQ. It retains the frequency
selections and bandwidth. EQ BYPASS shows the dry response at 0 dB.

The model follows the front panel of the solid-state Lindell LiNTEC. Its four
gain dials read from 0 to 10. Drag or wheel a dial, Shift-wheel for finer
changes, or right-click to zero it. Click a frequency switch to advance one
position. Right-click goes back. The wheel also steps through frequencies.

| Control | Settings or effect |
| --- | --- |
| LF boost and LF attenuation | Separate dials on one coupled bass filter, with a shared 20, 30, 60, 100 or 150 Hz selector. Their balance sets the bass lift and the depth and position of the dip above it. |
| HF boost | Bell at 1, 1.5, 2, 3, 4, 5, 8, 10, 12, 14 or 16 kHz. |
| HF width | 0 is sharp and 10 is broad. At maximum boost the sharp peak is about 9 dB higher. |
| HF attenuation | Independent shelf at 4, 8, 12, 16 or 20 kHz. |

Both EQ views show frequency from 3 Hz to half the current sample rate
(24 kHz at a 48 kHz sample rate). The amber curve shows output gain relative
to dry input. Hover over it to read frequency and gain. Program EQ uses a
closer dB scale at zero gains and expands it as needed. The teal spectrum uses
the right-hand dBFS scale and starts at the first non-DC bin of the 4096-point
FFT (11.7 Hz at 48 kHz). Below that frequency only the EQ response is drawn.

The amber graph includes the insertion response with the four gains at zero.
The calibration follows the green trace in a Plugin Doctor screenshot of the
engaged LiNTEC. Read against the displayed 0 dB line, the trace is about
−5 dB at 5 Hz, −1.1 dB at 10 Hz, −0.5 dB at 20 Hz and −0.2 dB through
the mids. It reaches approximately 0 dB at 10 kHz and +0.3 dB at 20 kHz.
The quick descent above approximately 21.5 kHz coincides with the end of the
displayed measurement band. Its origin is uncertain, so the fit uses the smooth
response through 20 kHz. The screenshot gives magnitude only.
The filter is linear and uses the same coefficients for the graph and stereo
audio. Transformer saturation and level-dependent harmonics are outside this
model.

To hear the bass interaction, select **60 Hz** and set **LF BOOST** and
**LF ATTEN** to **2.5** each. At 48 kHz this adds about 2.8 dB at 60 Hz
and removes about 2 dB near 1.1 kHz, relative to ZERO GAINS. Lower just
LF ATTEN to hear how the dip fills in. The HF boost, width, and independent
HF attenuation can all be used while the bass pair is active.

The active controls use the Audio Precision plots in Hugh Robjohns’ review of
the [Pulse Techniques EQP-1A](https://www.soundonsound.com/reviews/pulse-techniques-eqp-1a).
The bass filter is fitted to the separate maximum boost and cut sweeps and
the combined 2.5/2.5 sweep. Both dials enter its coefficients. The 150 Hz
LiNTEC position extends the 100 Hz fit proportionally. The HF peak and shelf
approximate the published sharp, broad, and full attenuation sweeps.
Intermediate dial positions use modeled tapers. These measurements describe
the Pulse Techniques hardware. The LiNTEC screenshot supplies the zero-gain
response, and UA’s documentation supplies a control-behavior reference.

Master A/B captures store the mode and its controls. Between two Program
captures, dial amounts interpolate and frequency switches step through their
positions. Between modes the topology switches at the midpoint with the usual
short filter fade. Master and pedalboard Program dials support MIDI Learn.

Hardware references include Lindell's [product page and front-panel photograph](https://lindellaudio.com/en/products/lintec),
the [owner's manual](https://rad.imgix.net/5a414aa8-4cf5-453e-a96d-9239800a8725/LindellAudio-LiNTEC-OwnersManual.pdf)
and [Social Club Sound’s hardware sweep starting at 5:58](https://www.youtube.com/watch?v=Xv5FxEXUpPw&t=358s).
The hardware photograph shows 8 kHz where the written specification lists
6 kHz. [Universal Audio’s EQP-1A manual](https://help.uaudio.com/hc/en-us/articles/7183176266260-Pultec-Passive-EQ-Collection-Manual)
documents the classic boost/attenuation interaction. Its model-specific
insertion gain is separate from the LiNTEC reference.

## Signal order

**Master → EQ → Limiter → Output**

In the existing implementation this is the completed stereo master mix, including
Master FX and all live source routes, followed by five EQ bands, the existing
linked-stereo look-ahead limiter, and the existing smoothed OUT attenuation.
Hardware output, the final L/R meter, FILE OUT, and Mosaic's OUTPUT recording tap
observe this final result. Internal dry/SYNTH/tile captures, source taps, and sample
exports keep their existing earlier tap points: room correction is not baked into
source material. EQ does not feed back into Sister, Master FX, or Fallout memory.

The page offers the existing limiter toggle and OUT fader, with limiter ceiling
and gain-reduction readouts. Ceiling/look-ahead/release remain INI settings.
OUT still attenuates after the limiter; lowering it changes listening level, not
limiter drive. Keep levels sensible at the source and effect stages. Stacking
boosts or using resonant Q can increase gain beyond one band's ±12 dB range.

## Controls

| Control | Action |
| --- | --- |
| Numbered graph nodes | Select a band for editing |
| Five numbered band buttons | Toggle that band's bypass without changing the selected editor |
| Ctrl-click a band button | Solo that band's EQ; repeat to restore the previous bypass states |
| Drag a node | Horizontal: frequency; vertical: gain |
| Shift-drag a node | Fine frequency/gain changes |
| Wheel over a node | Change Q; Shift makes changes finer |
| Frequency / Gain / Q sliders | Set the selected band's value; exact value is displayed |
| Wheel over a slider | Fine value adjustment; Shift-wheel is finer |
| Right-click a slider | Restore that parameter's neutral default |
| Right-click a node | Set its gain to 0 dB |
| Middle-click a node | Bypass that band |
| Filter type button | Left-click forward; right-click backward |
| EQ ON / EQ BYPASS | Compare EQ with the original master; settings are retained |
| RESET EQ → CONFIRM RESET | Return all five bands to neutral bells and bypass EQ |
| X / Escape / EQ again | Close the page |
| Space | Existing global stop |

Frequency runs from 20 Hz to the lower of 20 kHz or 45% of the output sample rate.
Gain spans −12 to +12 dB; ordinary wheel steps are 0.5 dB and Shift-wheel steps are
0.1 dB. Q runs from 0.30 (broad) to 8.00 (narrow/resonant). Filter choices are Bell,
Low Shelf, High Shelf, High Pass, Low Pass, and Notch. Passes are fixed at
12 dB/octave. Gain does not apply to passes or notch; the UI shows `GAIN --`.

The buttons show `ON`, `BYPASS`, `SOLO`, or `SKIP` (temporarily excluded by solo).
Solo applies only the chosen band's EQ to the master, bypassing the other filters;
it does not isolate an audible frequency range. Solo can audition a bypassed band
without overwriting its saved bypass state. Ctrl-click another button to move solo,
or Ctrl-click the soloed button to restore the full EQ. A plain bypass click exits
solo and toggles that band's saved state; clicking the soloed band bypasses it.
The other bands retain their settings. Global EQ bypass still takes priority.

![Band 3 soloed, band 2 bypassed, other bands temporarily skipped](images/master-eq-band-solo.png)

The amber curve combines all active bands, including the current solo choice. It displays approximately ±17 dB;
stronger cuts/boosts meet the graph boundary. Nodes show each band's frequency and
gain, rather than its contribution after the other bands. When EQ is bypassed,
the remembered curve dims and a flat amber line shows the active response.
There is no automatic loudness matching or makeup gain.

Reset requires two clicks; another mouse edit cancels confirmation. It does not
change the limiter, OUT, source settings, or effects. Physical QWERTY notes and the
arpeggiator/sequencer continue while editing. File dialogs and confirmations keep
ownership of input. The page uses TapeSister's existing pixel typography, panel
primitives, controls, and palette rather than a separate UI toolkit.

## MIDI learn and saved state

Open the page, then enter the existing MIDI-learn mode. Select a band and map its
Frequency, Gain, or Q slider. In learn mode the numbered row only selects the band,
so learning never toggles its sound. EQ bypass, limiter, and OUT also use existing learn.
Continuous parameters retain the existing controller pickup behavior. Target IDs
are `main.eq.band.N.0` (frequency), `.1` (gain), `.2` (Q), for N=1–5, plus
`main.eq.bypass` for the toggle. Frequency and Q mappings are logarithmic.

Projects save the enabled state and all five bands in `sister-state.ini`, schema
version 22. `MasterEq.SoloBand` stores 0 for no solo or 1–5 for the soloed band;
older files without it default to no solo. Reset clears solo too. Session settings
save the same explicit `MasterEq.*` keys in
`tapesister.ini`. Older projects/configurations without those fields start flat
and bypassed. EQ edits participate in the project's dirty-state check. Band states
are control data only; filter histories and ramps are never serialized. Sister,
Master FX, and Fallout sound presets preserve the current room correction.

## DSP and verification

Five stereo, double-precision biquads use the
[Audio EQ Cookbook equations](https://www.w3.org/TR/audio-eq-cookbook/).
Each band's old/new filters keep fixed stable coefficients and crossfade over
40 ms with smooth endpoints. Faster edits coalesce into the next transition.
Global bypass ramps over 20 ms while the wet filters stay warm. Coefficients are
calculated on the device-locked control thread; the sample callback performs no
allocation, coefficient trigonometry, file I/O, or new locks. EQ adds no buffering
or look-ahead latency. Existing limiter latency remains unchanged.

Spectrum capture is a fixed-size, single-producer/single-consumer mailbox. The
audio callback only copies samples while requested; it drops analyzer samples
when the mailbox is full. The UI owns the FFT work and releases each capture
after reading it. No analysis runs in the audio callback, and enabling the
analyzer leaves output samples bit-for-bit identical. Old partial or queued
captures are rejected after visibility or sample-rate changes.

`test_master_eq.c` checks rendered and analytical responses for all six types at
8/44.1/48/96 kHz, exact flat/bypass output, stereo matching, rapid extreme edits,
transition continuity, finite output and silence decay, rate changes, solo/restore, limiter
protection, OUT mute, persistence, malformed state, and preset isolation.
The native controller tests cover page interaction/scaling, modal ownership,
MIDI pickup, band bypass/solo and independent selection, project dirtiness, all four QWERTY/ARP routes, global stop, and equality
between FILE OUT's queued frames and hardware output.

The screenshot is emitted by the native SDL controller fixture through the actual
`ts_ui_render` framebuffer, using modest room-correction settings. Regenerate it
with `TS_TEST_MASTER_EQ_PPM=/tmp/master-eq.ppm` when running
`tapesister_keyboard_hold_tests`, then convert the PPM to PNG without resizing. Set `TS_TEST_MASTER_EQ_SOLO_PPM` to
emit the solo example as well.

Real-world validation still needs Windows/WASAPI and physical MIDI hardware,
small-buffer device changes, sustained live manipulation, and listening on the
intended PA—especially low-frequency/high-Q transitions, bypass comparisons,
limiter drive, and long recordings.
