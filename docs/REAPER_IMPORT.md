# REAPER project import and first-order ambisonics (foundation)

This is an isolated foundation, not an exposed REAPER import command. Existing mono/stereo sample ownership, routing, DSP and project storage are unchanged. No audio is opened or rewritten by the RPP scanner.

## Existing constraints
- `TsSample` owns exactly one or two channels (include/tapesister/sample.h).
- The strict WAV reader rejects unsupported channel counts. The compressed-audio importer can reopen a multichannel decoder as stereo, which is not an ambisonic decoder.
- Mosaic events already store start, duration, first/last sample frame, gain, pan, fade times, color, name and routing. The current fades are linear. These are useful for preserving a linear arrangement.
- A stereo proxy alone does not preserve the four-channel soundfield.

## Foundation API
`ts_rpp_scan` inventories direct track media items, including original one-based track identity/name, positions, lengths, source offsets, paths, manual/automatic fade lengths, shape IDs, static item controls and source type. The callback receives flags for malformed or complex items, multiple takes, unsupported sources and take transformations. It does not resolve files or interpret track FX, automation, tempo maps, take FX, crossfade precedence or REAPER's track mixer. It is intentionally a limited, line-oriented parser; it rejects overlong lines, an unbalanced project or missing root, and callers must discard a partial scan on failure. Multiple takes are flagged rather than choosing an active take incorrectly.

`ts_foa_stereo_frame` implements a non-destructive pair of coincident virtual cardioids for explicit FuMa WXYZ or AmbiX ACN/SN3D WYXZ input. FuMa W is multiplied by sqrt(2) to match SN3D. Azimuth, elevation and spread control the virtual microphones. Horizontal monitoring cannot convey elevation through Z; tilt can audition that component. This is not ATK's UHJ or binaural decoder, and output can exceed unity. Preserve headroom.

## Next integration stages
1. Preflight RPP in a new Gallery canvas without editing the original project. Resolve relative media paths from the RPP directory; provide a missing-media relink dialog for relocated archives and Windows/Linux paths. Do not truncate arrangements silently at card/source limits.
2. Probe each real media file before decoding. Never infer ambisonic format solely from four channels. Offer an import-wide default (legacy ATK/FuMa for this user's archive), per-file override (FuMa, AmbiX SN3D, or ordinary four-channel/unknown), and a preview. Unknown or unsupported formats need an explicit decision.
3. Preserve original multichannel media as immutable assets with source format, path/asset identity, channel count and sample rate. Initially create a derived stereo virtual-microphone proxy before the ordinary stereo DSP chain, linked to the original. Persist the association and decoder parameters in project storage; package or relink the original on project relocation. Never overwrite source files or silently discard channels. Re-decoding should be a worker-side operation, not filesystem I/O in the audio callback. True four-channel processing, B-format export, quad and HRTF decoders are later work.
4. Materialize ordinary editable Mosaic audio cards (and appropriate Canvas source tiles) at original timeline positions and durations, with consistent colors per original track and initial vertical separation. Preserve source offsets, shared source reuse, supported gain/pan/mute, loop intent and fade lengths when representable. Resolve actual active take, play rate/pitch behavior, auto fades, overlapping playback, and missing assets explicitly. Preserve unsupported-item warnings and distinguish approximate fades from exact REAPER curves. Do not import effects or automation. Keep track identity as metadata without imposing permanent track lanes.
5. Validate with a real archived RPP, four-channel impulse fixtures for each component, repeated clips, nonzero trims, overlaps, fades, mixed mono/stereo/FOA, relocated files, save/load, project packaging, QWERTY audition and routing. Test Linux and Windows; verify original media is unchanged and no regressions in the realtime engine.

## References
- https://www.ambisonictoolkit.net/publications/2016/07/24/atk-reaper-1.0.0b9.html
- https://www.ambisonictoolkit.net/documentation/reaper/
- https://github.com/docEdub/Reaper-Docs/blob/master/State%20Chunk%20Definitions

## Validation status
A CTest target with synthetic parser and decoder cases is registered. This draft was prepared through repository file access; a complete native build and real project import have not been run. Do not merge as a finished importer.
