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

## Transfer a performance

In either host use F2 → WAV + Score, then Finish + Save. The WAV is the stereo
board tap before downstream effects. Use Ctrl+Shift+S with the board focused
after finishing a score to export a separate .cwsession in Captures. Drop that
file directly on an open Counterweight board in either app, then select Replay.
Use Materials → Keep to turn the restored textures into editable TapeSister
tiles or cards. This does not replace your project. Wait for any pending bank
render to finish before importing.

A session pairs the recorded moves with the **current** 12 material textures,
gains, recipe, key, scale, octave, tone, BPM, hit mode, level and resonance.
You can deliberately change the sounds before exporting. The portable file
does not carry project IDs, live links, external audio, FX chains or changes
to timbre over time. The WAV remains separate. Keep imported materials before
rebuilding a bank from recipes because project-only sources cannot regenerate.
Existing v1 and v2 .cwscore files retain their original behavior.

## Optional desktop loading

Under [Games] in tapesister.ini, set counterweight=no and restart to prevent
F11, score drops and FX Canvas from opening a board or starting a bank worker.
Existing unbound cards pass input through and remain editable in the graph.
Use counterweight=yes (default) to restore access. The core remains compiled
in for project compatibility. The separate executable ignores desktop switches.
[Sestra](LOW_MARKET.md) appears in F11 by default. Set `sestra=no` to
hide it. Private recordings and film stay in the optional `Sestra-Media`
folder beside the executable.

To run the full configured CTest catalog in addition to the PR manifest,
configure build-pr and run cmake -DPR_FULL_REGRESSION=ON -P .github/pr-checks.cmake.

## Follow-up for standalone puzzle design

Before release, playtest each mode without coaching or Autopilot. Warehouse is
the reference for clarity. At any difficulty the player should be able to say
what to do next, what changed after a move and how the room ends. Audit challenge
separately from clarity. Keep free sound exploration available.

Draft short Help prompts to test against the actual rules in a later design pass.

| Mode | Goal to explain | What to show during play |
| --- | --- | --- |
| Warehouse | Push a cube onto every pad, then reach the hatch. | Pads still empty |
| Mixed | Check whether this room calls for matches or deliveries. | Current room objective and remaining work |
| Match | Join like materials until you reach the quota and open the hatch. | Groups left and any locks |
| Endless | Finish the current room and continue your run. | Room objective, run length and a proposed personal target |
| Shapes | Move the four cubes into the silhouette. | Missing cells and hatch location |
| Adventure | Use switches and bridges to deliver the cargo. | Unpowered bridges and remaining deliveries |
| Advanced | Match the requested cargo or clear mixed stacks. | Required material or stack condition |
| Free Play | Try a listening challenge, such as balancing two materials. | Optional goal with an explicit finish signal |

These are design questions for a later pass. No changes to puzzle logic,
campaign progress, Help screens or scoring are part of the host extraction.
