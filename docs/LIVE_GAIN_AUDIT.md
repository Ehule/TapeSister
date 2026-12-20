# Live CPU and gain audit

## First pass after PR 281

The stereo recorder and physical device can have different headroom. An
overloaded floating-point program can still sound controlled at the interface.
Watch **F12 → OUT** when making a take. For a hot sum, reduce the source
cables feeding the sum, or route through the limiter before the recording tap.
If only **HW** rises, check direct sends and spatial returns first.

These are synthetic callback observations on Linux at 48 kHz with 256-frame
buffers and a dummy device. The same three aligned sources feed the normal
FX Canvas path. The hot case uses three 0.5 peaks at 0.8 gain each.

| Test | Stereo OUT peak | Device peak | Guard |
| --- | ---: | ---: | ---: |
| Quiet sources at quarter OUT | 0.120 | 0.120 | 0 dB |
| Hot sources at quarter OUT | 0.300 | 0.300 | 0 dB |
| Hot sources at unity OUT | 1.200 | 0.980 | 1.76 dB |
| Same mix through the −1 dB limiter | 0.891 | 0.891 | 0 dB |

The older clamped Main path can distort before OUT. In the hot quarter-OUT
test its left peak was 0.200 with a −16.4 dB residual. The floating-point
path produced 0.300 with residual below −95 dB. Audition a copy before
changing Main headroom on a saved patch. The audit preserves both paths.

The 16 stereo fixture WAVs matched the pre-change files byte for byte.
The regression also checks a channel 8 tone with outputs 1 and 2 masked,
a disconnected speaker meter, DSP stop and the held peaks after reset.
From the build directory run CTest with
-R 'routing_matrix_headroom|audio_health|counterweight|dynamic_fx'.
Pass an existing output directory to tapesister_program_headroom_tests
to save the WAVs.

## Cost of the meters

The callback resolves active speakers once per buffer and keeps detached
meters running while they decay. It reports peaks once per buffer. The
controller converts to dB and writes logs. The optional profiler stays off.

Median CPU microseconds per callback for a quiet three-source mix in a local
Release build with timing enabled, six runs per revision, 60 warm-up and
520 measured buffers per run, alternating revisions in pairs. The budget
is 5,333 microseconds. The harness uses process CPU time, so these numbers
cannot establish a worst-case deadline or real driver stability.

| Device channels | PR 281 merged | With meters |
| ---: | ---: | ---: |
| 2 | 387 | 394 |
| 4 | 383 | 381 |
| 8 | 390 | 373 |
| 16 | 391 | 395 |

The changes were small and varied in direction. No general speedup is
established. The default Counterweight plate measured −15.8 dBFS stereo
RMS versus −21.3 dBFS for the welcome clip on this build. These are
separate equal-duration renders through the same callback. They describe
the starting point before instrument calibration. RMS alone cannot predict
perceived loudness.

## Counterweight follow-up

Setting a fresh instrument to 32 brought the native plate to −21.5 dBFS
against the unchanged −21.3 dBFS welcome clip. Turning off the separate FM
editor trim left the plate at −21.4 dBFS. An explicit saved level of 62
round-tripped through the FX graph. Hybrid meters now measure the board take
after blending. Tests compare held peaks with the recorded samples at 44.1,
48, 96 and 192 kHz across mode changes, silence and extreme inputs.

For a repeatable local comparison use **tapesister_counterweight_tests --cost**
in a Release build. The fixture holds Level at 62 and renders 665,600 frames
per path at 48 kHz. It prints timing and energy. Compare the same machine
and toolchain, alternating builds. The following are medians of six Linux
runs per build in an isolated harness with that workload, in ns/frame.

| Board path | Before | After |
| --- | ---: | ---: |
| F11 | 122.3 | 106.5 |
| Instrument | 136.0 | 113.5 |
| Filter | 46.8 | 35.0 |
| Hybrid | 157.1 | 141.0 |

At that fixed level the generated stereo float buffers matched byte for
byte on all four paths. These measurements cover the board DSP alone.
The F12 callback includes every other source and the full FX graph.

## Rehearsal on the performance machine

1. Save a copy. Record driver, sample rate, buffer, enabled channels, build
   and routing. Start from the usual listening level for the welcome clip.
2. Reset F12. Try a quiet passage and the busiest crossfade with board,
   Mosaic and live input. Check both peaks. Mark any audible dropout.
3. Try a short profile at that transition. Note the busiest effects and
   interface edits, then stop profiling. Reset again for the full set.
4. Run the complete 45-minute Gallery set with the usual hardware returns
   and visuals. Save the session and report before closing. Listen to a KEEP
   across the transition. Compare the recording with the monitored pass.
5. Investigate over-budget callbacks, driver dropouts, audible discontinuities,
   unintended OUT overs and sustained guard action before a show. Repeat the
   same transition after each change. A passing dummy-device test cannot
   certify the performance computer, its converters or the analog return.
