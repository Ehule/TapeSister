# Embedded SunVox engine and effects

Powered by SunVox (modular synth & tracker)
Copyright (c) 2008 - 2026, Alexander Zolotov <nightradio@gmail.com>, WarmPlace.ru

Engine: official [SunVox 2.1.4d developer package](https://warmplace.ru/soft/sunvox/sunvox_lib-2.1.4d.zip).
Original ZIP SHA-256: `abe851de9d65a10e06673bf33257154591a2ff63ad2bb298488a5941cc5f4057`.

The comparison tool also accepts the December 2026 redistribution of
the official developer ZIP, SHA-256
`d434a4fe279f4e5cd9089feb63fbff1b08e568a1f0c8b50595a7171109933377`.
All 402 engine and support files under the six `lib_*` source directories
match the embedded source archive byte for byte. This second ZIP is only
used by the independent comparison tool. The application still builds
the original pinned source archive.

Factory effects: all 235 `.sunsynth` files under `instruments/effects` at
[warmplace/sunvox commit c1fc021](https://github.com/warmplace/sunvox/tree/c1fc021c3a20fde37b62d366c708b05ad60ca047/instruments/effects).
The original names, author prefixes, categories and bytes are preserved.
`EFFECTS.tsv` lists each path, size and SHA-256. The distribution's freeware
redistribution notice is retained as `licenses/distribution.txt`.

`sunvox-2.1.4d.tar.gz` is a source archive containing the unmodified SDK
`lib_sunvox`, `lib_sundog`, `lib_dsp`, `lib_flac`, `lib_mp3`, `lib_vorbis`
directories and the effect directory renamed to `effects`.
Archive SHA-256: `cbe39f7fdbee6ab51ab832b7ea693d027e7d294666f397870281bc2177e71d75`.
No precompiled library or standalone SunVox application is included.

CMake verifies this archive, compiles the headless float32 engine and decoders,
and embeds the patches into the application. The host is `src/ts_sunvox_fx.cpp`;
the extracted build sources receive two bounded allocation changes from
`tools/prepare_sunvox_realtime.py`: event storage is reserved during engine
initialization (including nested engines), and Reverb delay capacity is reserved
for the legal room-size/seed range during module setup. The pinned archive is
unchanged. Logical delay lengths, processing equations and event order are
unchanged; this trades additional per-instance memory for fewer callback allocations.
Other modules and oversized internal event bursts can still allocate. Main-thread loading and independent engines
allow multiple Matrix instances with separate input, controls and DSP history.

The same preparation script splits the non-feedback, nonzero-wet Delay sample
loop into contiguous spans at read/write ring boundaries. This removes per-sample
wrap checks without changing arithmetic, read-before-write order, history, or
control/event handling. Feedback/allpass and zero-wet paths remain upstream.
The compiler retains alias checks; no fast-math or architecture-specific flags
are added. `sunvox_delay_exact` compiles the pristine handler from the archive as
an independent oracle and compares output and delay history. Native paired probes
also compare complete factory-patch PCM, including tails. See
`docs/audits/sunvox-velvet-delay.md` for measurements and reproduction.

The engine and SunDog source notices are MIT. The SDK's additional attribution
requirements and its accompanying notices are copied to `licenses/`, including
Tremor, Ogg, FLAC and dr_mp3. Release bundles include this folder, this provenance
and the original MIT notice. The existing all-pass coefficient adaptation in
`src/ts_texture_fx.c` still uses the same upstream DSP reference.
