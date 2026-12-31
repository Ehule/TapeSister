# Grand Theft Audio • Low Market, 2034

Find the three speaker vans. Walk up to one, take it for a drive and leave it
somewhere different. Walk back past it and listen to how the balance changes.
Each map square matches a sound. A hollow square means you found that van.

## Start

Run LowMarket by itself, or set `grand_theft_audio=yes` under [Games] in
tapesister.ini, restart TapeSister and open F11 → G CITY. The default is no.
The city opens in a separate window. Closing it releases the scene and fades
the vans out while project playback continues.

For a first drive, press P on foot. When E DRIVE appears at the orange van,
press E, then P for a circuit in the van. Press Shift to brake and E to walk
again. The tour is a demo that restores parking positions and takes you to the
start. Use manual controls to keep a custom arrangement of the three vans.

| Control | On foot | In a van |
| --- | --- | --- |
| W / S or up / down | Forward / back | Accelerate / brake then reverse |
| A / D | Sidestep | Steer |
| Left / right | Turn | Steer |
| Shift | Run | Brake |
| E | Board the nearest van when prompted | Step out when stopped |
| P | Start or stop a guided walk | Start or stop a guided drive |
| R | Reset the street and discoveries | Leave the vehicle and reset |
| 1 / 2 / 3 | Toggle drone / percussion / FM bells | Same |
| M | Mute or restore the three parts | Same |
| V | Switch city acoustics / dry sound | Same |
| B | Stereo / speaker array in TapeSister | Same |
| C | Switch Sasna / Zoya / Zoya the cat | Switch after stepping out |
| G | Cycle graphics | Same |
| H | Pause travel and open help | Same |
| Esc | Dismiss help or close the city | Same |

Movement takes over from the tour immediately. Steering depends on speed and
reverses when backing up. The chase camera rises in tight spaces. If both
doors and the ends of the van are blocked, move to an open spot to exit.

## Characters

Press C on foot. Walking poses use rear-view artwork. The market vendors,
cat and crates use the original Counterweight sheets with depth testing and
reflections. Keep the assets folder beside the executable. If the walk sheet
is missing, the earlier polygon walker remains available.

## Graphics

Press G while playing or in Help. Help shows the internal resolution. On
close, the city saves changes in graphics.txt in the per-user SDL preference
directory for TapeSister/LowMarket. Both hosts use that preference. Resizing
the window scales the image. The renderer targets 30 frames per second and
runs on the CPU with SDL presentation. It pauses drawing when minimized.

| Preset | Pixels | Effects |
| --- | --- | --- |
| Lite | 512 × 288 | Simplified lights and rain, single scene pass |
| Standard (default) | 640 × 360 | Reflected geometry, colored glow and detailed storefronts |
| High | 960 × 540 | Finer reflections, more rain and rounder wheels and cones |

The storefronts, bridge piers, wet paving and van panels use perspective
texture mapping. The sky follows the camera as you turn. Standard and High
also reflect the moving characters, train and vehicles in the street.
Keep the assets folder beside the executable. Missing images fall back to
procedural geometry or the simpler skyline.

## Stage 07 listening drive

Take the teal percussion van for a guided drive. The short hits make the
reflections easy to hear. Press V as often as you like while playing. DRY
keeps the same score, distance and bearing and bypasses wall filtering and
room effects. An amber X beside a source indicates an obstructed direct path.
The indicator bars represent estimated direct level, not peak meters.

| Location | What to listen for |
| --- | --- |
| Market | Shorter, darker reflections near the awnings |
| Bridge | A return from the deck, a second slap and a brighter, longer decay |
| Lane | More distinct side echoes between hard walls |
| Open air | A quieter tail and a clearer direct sound |

The city checks each van against building, stall and support footprints.
An obstruction attenuates and dulls that source while the van you drive
stays clear. The model samples the nearest wall in four directions, uses
round-trip distance for early reflections and blends the acoustic zones
as you move. This is a lightweight approximation. It does not trace every
possible path through the city. Reflections join the horizontal field
before stereo or array output. The effects share a small, fixed delay
buffer per device and run independently of graphics quality.

## Audio routing

The three parts share D and a 92 BPM clock independent of project transport.
Each uses TapeSister's first-order Ambisonic point encoder. Distance reduces
level and brightness. The van you drive stays centered in the mix. The other
two move around you as you turn. Parking, finding a van and switching graphics
leave its clock alone. Muted parts keep time. Help and minimize leave audio
running at the last position.

Stereo joins the FM route and SYNTH capture tap in live TapeSister playback.
The optional array route sends the horizontal W/X/Y field directly to the
speaker decoder. Enable FX Canvas and configure and enable Ambisonics first.
An unavailable array leaves the city silent. Press B again for stereo.
The separate preview uses stereo only. Van arrangements are still temporary.

## Build

Configure a normal SDL build and run `cmake --build build --target low_market`,
then `cmake --install build --component LowMarket --prefix market`.
Run LowMarket in that directory. Linux requires SDL2. Build low_market_tests
and run `ctest --test-dir build -R low_market --output-on-failure` to exercise
walking, driving, collision, occlusion, reflection decay, audio routing, graphics and teardown.
