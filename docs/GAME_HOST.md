# Game host boundaries

The desktop app owns its devices and project. F11 boards publish to the FM bus.
FX Canvas owns per-card filters and tracks. Both retain their existing recorder taps.
Only the detached host owns a separate 48 kHz stereo device, private library and
empty Mosaic scene. The same bootstrap runs the board integration tests.

Keep rendering and bank generation off the audio callback. Close boards first to
detach tracks, finish scores, drain writers and join workers before device teardown.
The game host currently shares the SDL translation unit because board controls
use internal editor helpers. It does not launch the editor. This is a source
boundary, not a stable plugin ABI. A future city renderer should load separately
and publish position updates independently of drawing.

Current scores link to project sources by ID. A WAV preserves a performance
independently of later edits. Never assume a linked score embeds its samples.

## Detached Counterweight

Build with SDL enabled and `cmake --build build --target counterweight`.
Run Counterweight in build/games with the adjacent assets folder and the same
platform runtime libraries as TapeSister. For a separate install use
`cmake --install build --component Counterweight --prefix board`. Supply SDL2
and compiler runtimes on the target machine. No TapeSister executable is needed.
The detached host has a private, transient tile bank and scene. Space toggles
audio, P runs Autopilot, C changes avatar, U opens materials, F2 records.
Drop a .cwscore on the board to load it. A new launch rolls fresh FM materials.
