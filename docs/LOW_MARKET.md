# Sestra • Low Market, 2034

## Open Sestra in TapeSister

Press **F11** and select **SESTRA**, or press **G** in the Control Center.
Sestra opens in a second window and leaves your project running. Close
that window to leave the city. On the street **T** copies up to six sample
ranges from the current Mosaic scene. **Shift+V** switches first and third
person in Sestra. The standalone program also accepts **F5**.

New configurations show Sestra by default. If an older setup hides it,
close TapeSister and set `sestra=yes` under `[Games]` in `tapesister.ini`.
Use `sestra=no` to hide the button and disable the shortcut. The older
`grand_theft_audio` name is also recognized. Keep only one of those keys.

| Destination | From the album cover | On foot in the city |
| --- | --- | --- |
| Night Ferry | **Q** | **L**, then **Q** |
| The Creamery | **C** | **L**, then **C** or **Shift+C** |
| Low Market | **Enter** | **Tab**, then **7** for the Tape Shop |

Hold **W** after travelling to walk through the entrance. In Bell Quay,
press **3** then **E** to board. **C** takes you from either bank or the
boat to the street outside the tower. In the city **C** alone changes
your character. **H** shows local controls.

### Optional content pack

Both hosts include the city, ferry, tower, mezzanine and interactive
rooms. The private pack adds the album, film, recorded sounds and quay
artwork. Extract the pack and place **Sestra-Media** beside
`TapeSister.exe`, `tapesister` or the standalone Sestra program, at the
same level as `assets`. Close and reopen the Sestra window to reload.

| File inside Sestra-Media | What it supplies |
| --- | --- |
| `sestra-i.dat` | Movement I, the cover, samples, stereo mixes and project |
| `creamery.reel` and `creamery.pcm` | The projection and its synchronized soundtrack |
| `quay.png` and `quay.pcm` | River panorama and five local recordings |

The loader checks this folder first, then the older `assets` location for
each missing file. Without the album the game opens on the street. Without
the film or its soundtrack the projector stays offline. Press **H** in
Bell Quay to check for missing recordings or artwork. The pack contains
no program or settings and the city never downloads media.

## The Creamery · Three Minutes in March

From the album cover press **C**, or on foot open the East Line with **L**
and press **C**. Both arrive on the street. Walk toward the illuminated
doors opposite Wind Loft with **W** and keep walking to go in. Near the
entrance, **E** opens the doors and another **E** takes you through.
The tower is open without completing the chapter or solving a warehouse.

Inside, use **WASD** to walk and the arrows or right drag to look around.
The wheel changes the field of view. Middle click faces the projection.
**U** moves between the floor and the walkable mezzanine. **Enter** switches
between the room and the direct stereo screening. The film continues on
its own clock. Inside, **R** starts it again, **H** lists controls and
**Esc** backs out one step. **F2** still records the stereo monitor.

The interior reinterprets the supplied SketchUp dimensions and photographs.
The door route, projector, sound falloff and link between floors are staging
choices. The upper deck is about 5.81 m above the floor assuming inch units.
The screen looks into the long axis of the tower.

### Preparing the private screening

Place these two files in `Sestra-Media`. Keep
them separate from the public source and CI packages. The tower still opens
without the files and indicates that the projector is offline.

- `creamery.reel` contains 4,320 indexed JPEG frames at 960 × 540, 24 fps.
- `creamery.pcm` contains exactly 180 seconds of 48 kHz stereo, signed 16-bit little endian.

Run `python3 tools/pack_creamery.py MOVIE MASTER Sestra-Media` with FFmpeg
on the path and the artist's original film and stereo master. The music
callback supplies the clock even while muted. The display reads only the
current image, so late frames never accumulate. The stereo film bypasses
the street reverb. Sound through the doorway, head angle, distance and
height affect the mix while walking. The city output limiter stays active.

## Movement I · Before the Distance

This chapter uses `Sestra-Media/sestra-i.dat`. The East Line, weather
and both new destinations work independently of your chapter progress.

Press **Enter** to walk. Use **WASD**, the arrow keys and right mouse drag.
Press **Tab**, then **7**, **8** or **9** to reach a building. **E** takes
a door reel. Press **E** again to go in. Approach both residents, press **E**
to talk and **E** to accept a choice. Look on the back counter for another
reel. **Esc** leaves a conversation or room. The map tracks all four items
per building. Floating waveforms mark unclaimed cards. Look at the top of
the screen for the card name, waveform and pins as you collect it.

Press **I** to open the board. The white frame and pointer follow the arrow
keys. The highlighted heading tells you which column has the cursor.

1. In Cards, press **E** on a found card. The card turns gold. Its name
   and waveform stay in the strip below the board as you move the cursor.
2. In Mosaic, compare the short waveform beside each row number. **K**
   previews a discovered row and **J** replays your selected card. The
   long bars show when the sound plays. Press **E** to place your card.
3. In FX Canvas, read the five pins from left to right and the five jacks
   from top to bottom. Move up or down and press **E** to connect each
   matching jack. **H** marks the matching row or the jacks still needed.
   Wired jacks stay labelled until you switch cards. Finishing a card
   returns the frame to Cards. Press **E** to select the next one.

You can also click each target or drag a card onto a row and drag a cable
from the row to a jack. **P** pauses or plays the patch. Click the time
ruler to seek. Press **I** to return to the city. Progress saves after
each correct step. The previous chapter pack and existing saves still work.

The board groups 23 events by their 12 sources, retaining each event's
time, pitch, pan, fades and subset of the 24 leads. Each pedalboard uses
a lightweight filter for game monitoring. The three visual sends light
the buildings. This is a listening sketch. It performs no network sends,
runs no external rack and changes no open project or host FX graph.
Space and Backspace remain available to TapeSister.

The last connection opens the listening room. **T** switches between
the album rehearsal and the shorter sets' touring arrangement at the
current position. **J** jumps to 4:53. At 5:00 the next movement enters.
Use **P** to pause, click the waveform to seek or use Left / Right to
skip ten seconds. **I** takes the mix onto the street, **Esc** stops it.
**Enter** revisits the finished board. **U** on that board returns to
the listening room. Press **U** in the listening room to write a fresh
ZIP and **F3** to open the takes folder. Extract the entire archive,
then open the TSR in TapeSister to use the original effects and audition
both segue choices. This chapter unlocks the opener and its two endings.

The two applications share chapter progress in the existing SDL
TapeSister/LowMarket preferences folder. **R** outside the board resets
the city while keeping your work. **R** on the board followed by
**Enter** resets the chapter. Previously exported files remain intact.

## The Leaking Sky

Press **Y** on the street for the clock, forecast and storm journal.
One second of active play advances the city by one minute. The weather
follows a repeating two-day forecast. The new game begins at 16:30.
On day one the rain arrives at 17:00 and thunder at 18:00. The clock
pauses on maps, during conversations and on puzzle screens.

| In the forecast | Action |
| --- | --- |
| T | Wait for the next thunderstorm |
| F | Advance to the next weather change |
| D | Step to morning, noon, evening or night |
| P | Hold or resume time, weather and shifts while sound keeps running |
| A | Mute or restore weather and the residents' street instruments |
| Left / Right | Choose a captured voice to lead the performance |
| Enter | Wait for a storm, then travel to the next missing sound or the ring |
| Y / Esc | Close the forecast |

During a storm, the city grid plays three parts in D. You can find
the musicians by ear, follow the illuminated cables or take the tram.
Try **Y**, **T**, **P**, then **Enter**. On arrival, press **K** to
catch the sound. **E** still starts a conversation. Press **Y** then
**Enter** to travel to the next stop, or use the numbers in the journal.

| Stop | Resident | Storm location | Voice |
| --- | --- | --- | --- |
| 2 | Nera | Glasshouse | Rain Glass |
| 5 | Nika | Arc Yards | Arc Coil |
| 7 | Tev | High Wire | Long Wire |
| 0 | Echo Court | Centre ring | All three parts |

With three voices, press **K** in the ring during a storm. The three
columns mark the actual positions of the sound sources. Try walking
between them, changing the lead in the forecast, or orbiting with the
right mouse button. **F2** starts and stops a stereo take. Press **K**
again, leave the court or let the storm pass to end the mix. The tapes
carry over between storms. The forecast can hold a storm indefinitely.
The storm has its own save, `sestra-sky.sav`, alongside the other
Sestra saves. It also remembers your walking pace, clock, audio setting
and hold choice. Reopening the game leaves the performance stopped.

Listen for Jun's brass in clear mornings, Bram's bellows in the rain,
Lark's pipe and Tev's wire in the mist, and Nika's coil at night.
The six East Line residents change locations at shift and weather
boundaries. The tram map **L** shows their current stops. The six
residents inside the three original buildings keep shop hours. A tape
left at an empty counter still gives access to the card and room controls.
All three chapters can be played independently. The storm and East Line
work with or without the Movement I pack.

## East Line · The Return

On the street, press **L** for the tram map. **Enter** goes to the
highlighted stop. Use a number for any stop, or walk or drive east along
any of the four through streets. Step out of a van to use the tram.
Press **E** to talk. Start with Jun at stop 1, or follow the other
leads in any order. This chapter also works without the album pack.

| Neighbourhood | Clue | Sound keeper | Warehouse | Inputs |
| --- | --- | --- | --- | --- |
| Salt Cut | 1 Jun | 2 Nera | 3 Pump House | Water and Brass |
| Arc Yards | 4 Lark | 5 Nika | 6 Wind Loft | Coil and Wind |
| Bell Quay | 7 Tev | 8 Bram | 9 Kiln Nine | Ember and Void |

At a keeper, use **Left** and **Right** to hear the pair, then **E** to
carry one. This brings the real cube to you, even if you left it in a
shop. You can also pick up a discovered street cube with **Q**. Carry it
to the matching door or press **L**, then **Enter**. Press **E** to
connect the cube. The sockets light up individually. Deliver the second
cube and press **E** again to enter.

Inside, move Zoya with **WASD** or the arrows. Push each sound onto a
different glowing cross. Try swapping their positions on a replay to
change where they play at Echo Court. **H** marks a possible next push.
**U** undoes a move. **R** restarts this room. **K** knocks and **V**
compares the room with dry sound. **Esc** steps out. The board remembers
your steps for this visit to the city.

A completed room sends two sounds to Echo Court. When all three are live,
press **L**, then **0**. Press **E** at the centre to start or stop
The Return. Six sources orbit the ring. Walk through the mix, turn the
camera or press **F2** to record. Leaving the court ends the performance.

The East Line save stores meetings, connected inputs, solved rooms,
their output order and the encore in `sestra-east.sav`. It uses the
current sound bank. Load the same folder again after launch if you want
to hear your own clips. Loose cubes and unfinished moves reset on launch.
Use **L**, **R**, then **Enter** to clear East Line and release its
connected cubes. Movement I, exported projects and takes stay intact.

## Free exploration

Find three speaker vans and wake all six sound objects. Walk up to one, take it for a drive and leave it
somewhere different. Walk back past it and listen to how the balance changes.
Each map square matches a sound. A hollow square means you found that van.

Gold diamonds mark silent tiles. Walk or drive within 2.35 metres of one
to light it up. A mint diamond means the sound is now playing where you
found it. Return from another direction to hear its position. Find all
nine sources to see CITY IN TUNE. Keep exploring or press R to clear
discoveries. A guided walk or drive can complete the circuit too.

At the opening stall, press E to talk to Zoya and E again to take Water.
If you play as Zoya, Sasna looks after the stall. Press Esc to skip the
offer. You can still discover Water in the street. The other pedestrians
give the market foot traffic and the cat accompanies you on foot.

On foot, use Q beside a discovered tile to carry it. The sound moves
to the centre while you carry it, even in the van. Press Q again on
foot to leave it just ahead of you. Try placing Water under the bridge,
then back away or turn around. Move all six for the optional placement
goal. Starting a tour restores van parking. A moved tile under a
returning van goes back to its original position.

## Open doors

Walk east from the opening stall and look for the lit Tape Shop doors
beside Void. Stand on the chevrons and press **E**. On foot you can also
press **Tab**, then **7**, **8** or **9** to go to a door. Press **E**
to enter. The shortcut leaves every van where you parked it.

| Map | Building | Who runs the deck | Who changes the room |
| --- | --- | --- | --- |
| 7 | Tape Shop, Low Market | Mina offers Coil or Void | Orin draws velvet across the shelves |
| 8 | Casting Hall, Foundry | Bas offers Ember or Brass | Rani opens the steel bays |
| 9 | Glasshouse, hanging garden | Lin offers Water or Wind | Teo lowers shade cloth |

Approach either person and press **E**. Use **Left / Right** to hear
the choices while you talk. Press **E** or **Enter** to keep a choice,
or **Esc** to put things back. Accepting a sound discovers its city
tile and puts it on the room's deck. Choose STOP to turn the deck off.
The decks use the current six sounds, including your own WAV or Mosaic
material. Bring a tile through a door with **Q** and try setting it
down. A matching tile in the room takes priority over its deck copy.

**K** makes the same short knock in each building. For a listening
test, silence weather with **Y** then **A** if needed, close the forecast,
mute the three vans with **1**, **2**, **3**, leave the deck
off and try a knock in each doorway. Try it again near a wall, then
while the second resident changes the room. **V** switches between
room and dry sound. **M** silences everything, including the knock.
**F2** records the audible changes and keeps running as you move.

The four walls and ceiling set the timing of the first reflections.
The wood shop has a short, dark tail, the high steel hall rings out
and the glass panes give a bright return. Each treatment changes the
reflection level, damping and decay. These are simulated acoustics.
The vans filter through the doorway. The deck, carried sounds and
knocks share the room response and the city clock keeps going.

Press **Esc** away from a conversation to step back outside, or go
back to the door and press **E**. The room remembers people you met,
your deck, treatment and any tiles left inside for the rest of this
session, including tours. **R** or closing the city clears them.

## The relay circuit

Low Market is now the southwest corner of a nine-block city. Press **Tab**
to pause travel and check the map. North is up. Crosses show sound tiles,
squares are vans and diamonds are relays. The letter by each tile at its
original location matches a relay. A filled diamond means it is live.
The dotted line shows the longer tour. Echo Court occupies the centre.
The narrow alley east of the court lets you cut through the warehouses.

Discover either sound in a pair and visit the matching relay. Stop by
the cabinet and press **X** to send that sound to Echo Court. It plays
at the original tile, at the cabinet and through a speaker in the court.
You can leave the tile where it is. If you have both sounds, X switches
between them. Each relay uses the same material as its tiles, including
your WAVs or Mosaic extracts.

| Relay | Location | Sounds | Court key |
| --- | --- | --- | --- |
| A · Foundry | East road under the steel gantry | Ember or Void | 4 |
| B · Glasshouse | Northwest beneath the hanging garden | Water or Brass | 5 |
| C · High Wire | North road under the radio mast | Coil or Wind | 6 |

For a first trip, walk toward the orange van and press **E** when
prompted. Press **J** for the relay tour. It collects at least one sound
for each relay, brakes at each unlinked cabinet and waits for **X**.
It ends inside the ring in Echo Court. You can also walk the route or
link the stations in any order yourself. Press J again to stop the tour.

Once all three are linked, **X** in Echo Court cycles through the three
returns and the full mix. Solo affects the court speakers. The original
street sources, district cabinets and vans continue playing. Press
**4**, **5** or **6** in the court to swap a pair if you have found both
tiles. Find all six for eight possible combinations. Try muting the vans,
starting a take with **F2** and moving between the speakers as you swap.
The three inputs share the city clock. O mutes the tiles and their relays.

Both tours restore parking, keep discoveries and links and bring up the
full court mix. The map leaves sound and recording running. Progress lasts
until R or closing the city.

## Start

Run Sestra by itself or open **F11 → SESTRA** in TapeSister.
The city opens in a separate window. Closing it releases the scene and fades
the vans out while project playback continues.

For a first drive, press P on foot. When E DRIVE appears at the orange van,
press E, then P for a circuit in the van. Press Shift to brake and E to walk
again. The tour is a demo that restores parking positions and takes you to the
start. Use manual controls to keep a custom arrangement of the three vans.

| Control | On foot | In a van |
| --- | --- | --- |
| Hold right mouse button and drag | Orbit and tilt | Look around without steering |
| Mouse wheel | Zoom in or out | Zoom in or out |
| Middle click | Return behind your character | Restore the chase view |
| W / S or up / down | Forward / back | Accelerate / brake then reverse |
| A / D | Sidestep | Steer |
| Left / right | Turn | Steer |
| Shift + 1 / 2 / 3 / 4 | Save slow / walk / jog / run | Select the next walking pace |
| Hold Shift | Sprint | Brake |
| Hold Ctrl | Slow walk | — |
| Y | Forecast and storm journal | Forecast, step out for tram |
| E | Talk, confirm, use a door or board a van | Step out when stopped |
| K | Catch or play a storm sound outdoors, knock indoors | — |
| Q | Carry or place a tile | Step out first |
| P | Start or stop a guided walk | Start or stop a guided drive |
| J | Start or stop the relay walk | Start or stop the relay drive |
| Tab | City map and relay status | Same |
| X | Link a relay or solo a court speaker | Stop to link |
| 4 / 5 / 6 | Switch a linked pair in Echo Court | Same |
| R | Reset the street and discoveries | Leave the vehicle and reset |
| 1 / 2 / 3 | Toggle drone / percussion / FM bells | Same |
| O | Mute or restore the discovered tiles | Same |
| N | Repopulate with generated sounds and keep discoveries | Same |
| F | Pick a folder of WAV files | Same |
| T | Use the current Mosaic scene in TapeSister | Same |
| M | Mute or restore all city sources | Same |
| V | Switch city acoustics / dry sound | Same |
| B | Stereo / speaker array in TapeSister | Same |
| C | Switch Sasna / Zoya / Zoya the cat | Switch after stepping out |
| G | Cycle graphics | Same |
| F2 | Start or finish a stereo WAV take | Same |
| F3 | Open the folder with the takes | Same |
| H | Pause travel and open help | Same |
| Esc | Cancel, leave a building or close the city | Dismiss help or close the city |

Movement takes over from the tour immediately. Steering depends on speed and
reverses when backing up. The chase camera rises in tight spaces. If both
doors and the ends of the van are blocked, move to an open spot to exit.

Try holding the right button while walking past the speaker van. Look back
at it while you keep walking straight. Release to keep that view. Start a
new WASD move on foot to use the new view as forward. While driving or
on a guided tour you can look around without changing course. The cream
map arrow shows your heading and the mint mark shows where you're looking.
Middle click restores the default distance, tilt and direction. Esc during
a drag releases the mouse. Switching windows also releases it.

The stereo and array mixes turn with your horizontal view. Your ears stay
at your character's position. Zoom and camera height do not change distance
or the room response. A sound you're carrying and the van you're driving
stay centered.

## Characters

Press C on foot. Tap **Shift + 1–4** to select a pace. Release both keys
and use WASD or the arrows normally. Forward, backward and sidestep speeds
match. The four speeds are 1.15, 2.8, 4.2 and 6 metres per second. A
fresh game and the guided walk use the second speed. Hold **Ctrl** to
creep for a recording or **Shift** to sprint temporarily. Plain numbers
still operate the mixer. Steps follow actual movement, including
diagonal travel and sliding along a wall. Orbiting switches between the
rear walking sheet and the original Counterweight three-quarter poses.
The market vendors, cat and crates use the original Counterweight sheets with depth testing and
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
| Foundry | A metallic return beneath the gantry |
| Glasshouse | A softer response beneath hanging plants |
| Echo Court | Three separate returns and a moderate tail |
| Cut Through | Close echoes off the warehouse walls |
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

## Sound objects

Each launch generates six two-bar loops at 92 BPM around D. Water, Brass,
Coil, Ember, Wind and Void each have a different synthesis recipe. The loops
share a clock and join the mix in phase when discovered. Mute the three
vans with 1, 2 and 3 to hear just the objects. The city holds its own
discovery state and leaves existing Mosaic cards, tiles and mutes alone.

### Use your own recordings

Drop a folder onto the city window or press F. Use Up and Down to
choose a folder, Enter to open it, Left for the parent and L to load
the current folder. Press Esc to cancel. On Windows go up from a drive
root to see other drives. Page Up and Page Down move nine entries.
The picker shows folders only. It displays non-ASCII characters as
question marks but uses the original paths when reading files.

The worker reads up to six usable WAVs in alphabetical order in the
selected folder. It skips subfolders, silent clips, unsupported formats
and files over 32 MiB. For very large folders it lists up to 4096
matching entries and tries the first 128 WAV names. Use mono or stereo,
8–192 kHz, at least 50 ms long.

In TapeSister, T takes up to six distinct sample ranges from audio cards
in the active Mosaic scene. This is a one-time copy in card slot order,
including muted cards. It skips video and pattern cards. It does not
reproduce automation, effects or the running arrangement. Press T again
after changing the arrangement to refresh the sounds.

Both imports take up to eight seconds per source, fold to mono at
24 kHz, remove DC and soften the loop edges. Your recordings keep their
own pitch and tempo. With fewer than six clips the assignments repeat.
An empty selection leaves the previous sounds playing. Switching sources
keeps discoveries and the van parts. R clears discovery, N restores
generated material. Imported audio and paths are local to this window.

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

## Record a take

With the city window focused, press F2 at any point. The REC timer
counts captured audio. Press F2 again to finish, or close the window
to drain the writer. Press F3 to open the LowMarket preferences folder.
Look for Sestra followed by the date, time and a unique suffix.
In a standard setup that folder is under %APPDATA%/TapeSister on
Windows or ~/.local/share/TapeSister on Linux.

The standalone records at 48 kHz and the desktop uses the current device
rate. The WAV is 32-bit float stereo from the city only, before TapeSister
bus processing. In array mode the file contains a stereo monitor mix.
A device rate change ends the take. Watch for an on-screen warning if
the disk falls behind or writing fails. Recording doesn't run during
offline project export.

## Night Ferry and the Creamery rail

From the album sleeve use Q, or on foot use L and Q, then walk to the
glass with W. In Bell Quay, H opens the route sheet. E plays the nearest
instrument. Walk through both banks, take the boat with E at a landing
or follow the east bridge. Esc returns to the street. Keys 1 through 9
are direct visits and 0 returns to the gate.

| Key | Place | Try this |
| --- | --- | --- |
| 1 | The Press | Cut the strip under the light |
| 2 | Eightfold | Open the kiln in stages |
| 3 | South Landing | Board for the north bank |
| 4 | Agent Gallery | Switch between cuts, paper and silence |
| 5 | The Missing Square | Separate the two views and walk into them |
| 6 | Late Kitchen | Invite Olga’s Breath |
| 7 | The Agent Drone | Change the beat or let it rest |
| 8 | Sounding Sticks | Pull the cord and listen for the missing number |
| 9 | North Landing | Return by boat |

At the Press (1), E inverts the current strip of paper. It changes the
flight over the water and the wall in the Agent Gallery (4). There,
E plays the openings, the remaining paper, then silence. Z and X borrow
the two guest plates, Y restores the local plate and P makes a playable
BMP in the takes folder. Drop an exported print into either room to
play or alter a copy. Save an alteration to a guest print before moving
to another plate. Home settings live in the separate quay-v1.sav.

In the Creamery use U to go upstairs, P for the rail seat, I to tilt the
mirror and J to install, damp or release the washer. K removes it. The
film-only path stays independent. The position of the mirror persists.

The private pack contains `Sestra-Media/quay.png` and `Sestra-Media/quay.pcm`. To remake
the latter from the supplied masters run
`python3 tools/pack_quay.py REQUIEM OLGA KOBOLDS Sestra-Media/quay.pcm --march Sestra-Media/creamery.pcm`
with NumPy and FFmpeg. Five 48-second stereo excerpts are stored at 24 kHz,
signed 16-bit little endian, with no header. The private artwork and music
are distributed separately from the public build.

## Build

Configure a normal SDL build and run `cmake --build build --target low_market`,
then `cmake --install build --component LowMarket --prefix market`.
Run Sestra in that directory. Linux requires SDL2. Build low_market_tests
and run `ctest --test-dir build -R low_market --output-on-failure` to exercise
walking, driving, collision, occlusion, reflection decay, audio routing, graphics and teardown.

The normal tests run without private files. To check a local installation,
put `Sestra-Media` beside `low_market_tests` and run
`./build/low_market_tests --check-content` from the repository root.
This checks the album, the ferry and tower routes, audio output, film
frames against the audio clock, and closing and reopening the city.
