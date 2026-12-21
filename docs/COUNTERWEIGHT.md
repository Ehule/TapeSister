# Counterweight

Press **F11** and choose **Counterweight** in the Control Center. Start at a comfortable level. The initial key is D1 with open fifths. No samples are required.

## Inside the tape temple

The reels stay still as the plate turns. Click **Turn 90** or press **]** to turn clockwise. Right-click or press **[** for the other direction. **Home** returns to the original view and stops automatic rotation.

Press **F4** to cycle through three settings.

| Mode | Motion |
| --- | --- |
| Sync | One turn every 32 beats. Set BPM in **L Sound**. Stopping playback or setting BPM to zero holds the angle. |
| Push | Each successful push turns the plate 90°. Walking, pressing against a cube, pulling and automatic slides leave the angle alone. |
| Off | Return to the original angle. Manual turns still work. |

Stereo placement follows the turn. Movement, tilt and legal pushes stay relative to the deck. Follow WASD on the Balance dial or press **G** for a fixed overhead reference with material codes, stack counts and the exit. In 3D, look for the two doors folding into a mint-lit shaft. Finish directly over the opening for a jump and spin before dropping through. Walking onto an open shaft gives a quicker exit.

Press **C** or click the character button to cycle through **Cat** (Zoya the cat), **Sasna** and **Zoya** (the human TapeSister from the title screen). **Shift+C** or a right-click cycles backward. All three share your position, mass, sound, links and undo history. The standalone board remembers your choice. In Warehouse the smaller status card stays at the upper left. The turn controls sit at the upper right and the push restriction appears on the lower button.

**F5** toggles automatic falls independently of rotation. They start enabled on loose Free Play boards. With playback running, hold a lean of at least 11° for five continuous seconds to slide a load one square downhill. At the rim it can fall off. Bring the angle below 11° to cancel the countdown. Automatic Free Play falls keep your points and multiplier. Press **Z** to undo. Echo Trail, Shapes, Warehouse and rooms with required cargo keep their own rules.

Rotation and Free Play gravity are live controls for this window. Recorded WAVs capture the stereo movement. Performance scores retain the moves and falls, with the viewing angle held during replay.

## Starting level

Fresh boards start at **Level 32**. The native plate starts close to the
welcome clip in the reference test. Stored setups keep their own Level.
For the previous starting point use **62**. This also restores the previous
starting gain for Filter. After changing materials, check the board meters
for the dry board recording and **F12** for the stereo program and interface.
In Hybrid the board meters follow the resulting blend. Card Output, Mix
and downstream effects can change what you hear after the board recorder.

## Echo Trail

Press **F3** on a fresh Free Play board. Walk onto the four mint stars
in any order. Each one adds a note. After the fourth, retrace the third,
second and first stars, then return to your starting square. In Guided
mode, amber shows the next stop. Crossing the wrong square costs nothing.
The eight lights show how much of the phrase you have written.

Press **Shift+F3** or right-click **F3 Echo** for a new Memory trail.
The return markers disappear after the fourth star. The route still works
and **I** gives one walking direction. **P** demonstrates a route and
leaves the finished phrase playing. An arrow or WASD takes control.
**Z** takes back one step. **G** switches to the overhead grid. To make
another Memory phrase, click **New Memory**. **F3** ends the challenge.

- Higher rows sound higher in the board scale. Columns pan the notes.
  The answer drops in register and the final beat lands on the root.
  Each touch sounds at once. Earned notes repeat in eighths against the
  metal rhythm. Turn BPM off for touches alone.
- In Filter, the same beats dip the incoming stereo sound on the side
  you visited. No input means silence. Hybrid mixes this with the notes.
- The four squares are reachable without pushing. Cubes stay in place
  for the trail. You can still strike one or adjust its weight. Free Play
  must have four reachable empty squares and no Warehouse or Shapes target.
  **M** ends the trail and returns to ordinary Match. Campaign points stay
  unchanged during the walk.
- Use **F2 → WAV + Score** before walking to keep the performance. V2
  scores remember the route and progress, including when you branch.
  Replaying uses your current sounds, key and BPM. Earlier builds can
  play the movements but omit the Echo notes.

## Record a performance score

[Collect Performance](COLLECT_PERFORMANCE.md) can carry a saved score and its matching WAV with a Gallery set. Drop the copied score from `Performance/Captures` onto the board and choose **F2 → Replay**.

1. On the board press **F2 → WAV + Score**. Push with **Shift+D**, leave the position sounding for five minutes, then step back with **A**. Leave a little time at the end.
2. Choose **F2 → Finish + Save** or stop the board. Find the stereo board WAV and its matching `.cwscore` in **Captures**. A suffix protects any existing score. **To Mosaic** adds the audio. **Record Moves** still works by itself.
3. Close the board. Drop the score onto the main canvas or another board. Press **U** to choose a different bank, then **F2 → Replay**. Listen for the same long hold before the step back. **Loop** repeats the take. Stop returns you to the puzzle and undo history you left. Your current sounds stay in place.
4. For the original materials, choose **Recall Bank** and let any FM render finish. Use **Move >** or **< Move** to pick the opening or a recorded action by time. **Branch + Record** starts a fresh pair at that position, with a new clock and empty undo history. The new files contain only the continuation. The original pair stays intact.
5. Press **P** to hand the branch to Autopilot. Press an arrow to take control again. Finish the new pair from **F2**.

The score preserves the opening, puzzle and generator seeds, positions, masses, tilt, materials, stacks, impacts, stage changes and releases. Version 2 includes the starting material recipe, FM parents and variations, locks and tile or Mosaic card references. Keep the referenced sources in the project. Audio samples, temporary piece links and later timbre edits stay outside the score. Replay uses the current tuning, rhythm, levels and FX input. The WAV preserves the board audio before downstream effects. Older scores still replay and loop. They lack the state needed for branching and bank recall.

Timing follows the board’s rendered frames. Bypassing the card pauses that clock. Cue order and times repeat, with dispatch at UI updates. A busy UI can delay audible changes. A sample-rate change ends recording or replay. Up to 262,144 changes fit in 76 MiB of cue storage per score. If memory fills or a score write fails, use **F2 → Retry Save** before closing the board.

For a repeatable check, run `ctest -R counterweight --output-on-failure` from the build directory. Run `tapesister --diagnostic-performance 320 score-pair` to record a synthetic push, a long hold and a return step using the application. Check the two action times against the rendered duration, especially with a virtual audio device.

## FX Canvas

Add **Counterweight**, cable its output to a pedalboard, Granular or OUT 1/2, then double-click the card or choose **Open Board** in the inspector. Press Space for the instrument or P for Autopilot. No input cable is required. The playing board replaces its input at 100% Mix. Use Mix for parallel sound, Output for the return trim and Bypass for the original input. Bypassing a board also pauses its audio render. Stop a take before bypassing if you need continuous recorded time.

Every card has its own board, clock, recorder and sound. The window title shows the FX number. Minimize the window or focus another instrument to keep playing. The F11 board still feeds the FM bus. A card feeds only its own output cable, including when it is the seventeenth effect or later. The dry instrument recorder sits before card Mix, Output and downstream effects. Use the program recorder for the entire chain.

Click **Sound → Store Setup** on a card, then save the project. Opening the card again restores the campaign, seed, level opening, Match, drop clock, pace, tuning, sound controls and floor. The card starts stopped. Imported XSB rooms, current pushes, undo history, live FM preview and Mosaic links stay in the session. A stopped or closed board passes its input through, as does offline export. Record to Mosaic to include a live performance in an offline render.

### Filter an input

Connect an input, tile bus, Mosaic or another effect to the card. On the board press **U**. Click **Instrument** at lower left to cycle the input mode. Right-click reverses the order.

| Mode | At 100% FX Mix |
| --- | --- |
| Instrument | Hear the plate and its FM or material sources. No cable is needed on the input. |
| Filter | Hear the stereo input shaped by the board. With no input there is only the short filter decay, then silence. |
| Hybrid | Blend the filtered input with the instrument. **Hybrid In** adjusts the input share in five-point steps. |

A stereo filter runs for each material present, including the floor. Duplicate cubes add weight to that material. Every layer of a stack counts. Height and tilt move the cutoff, position shifts the stereo weighting, and Resonance tightens the response. Try Concrete for a low, heavy sound, Glass for bright edges, or Fire for saturation. Filter skips the plate oscillator and sample bank. The inspector's **Mix** blends the result with the original input. **Store Setup** keeps the input mode and Hybrid balance with the card.

### Material banks

Press **U** or choose **Sound → Materials**. The twelve slots belong to this board. All the cubes of a material share its sound, including the upper layers of stacks. The plate, pitch lock, impacts and metal rhythms stay live. The sound seed is separate from the room code.

- **Generate** rolls unlocked materials with TapeSister’s FM Create palette. The renderer works in the background while the current sounds play. Click a material, then **Roll One** for a new parent or **Vary** for a variation of the same parent. **Evolve** varies all unlocked generated parents. An asterisk marks a locked slot.
- **Library** chooses from occupied tiles on the active Sample page. **Replace from Tile** and **Replace from Card** use your selection in the main canvas or Mosaic. The letters G, T and C show the source of each slot. A snapshot uses up to four seconds in mono, starting at the sample or card trim. The board plays it as pitched material, with the selected register and scale. The original **+ Tile** control still links just the envelope to a single piece.
- Click **Bank On** to return to the plate and FM preview. Click **FM / Plate** to bring back the bank. Empty or missing slots retain their native voice.
- **Keep Tile** and **Keep Card** copy the selected sound into a free Sample tile or a new EVENT ONCE at the Mosaic playhead. **Populate Tiles** copies every populated slot. The board leaves the active editor and existing tiles alone. Finish an open Mosaic edit before keeping sounds.
- On an FX card, **Store Setup** saves generated seeds, locks and source IDs with the starting room. Reopening rebuilds the bank from those recipes and the original tiles or active scene’s cards. Use Keep Tile on any sound you want as independent audio. Temporary sounds on the F11 board are discarded on close.

### One movement per level

Press **U** and click **Per Level** at the bottom of Materials. Try locking a low, sustained voice, setting **B** to **All Hits Off** and letting **P** play several rooms. The metal sequencer still supplies the strikes.

| Per Level | What you hear |
| --- | --- |
| Off (default) | Keep the current bank as you travel. |
| New | Generate fresh FM sounds for each eligible material. |
| Vary | Give each generated voice a new variation of its parent. Empty slots get a parent on the first pass. |

Choosing **New** or **Vary** starts a render straight away and again on each new level. Retry, Undo and Rescue keep the current sounds. The outgoing deck keeps its own voices through the fade. Lock a material to carry it across movements. Tile and card sources stay assigned even when unlocked. If **Card Links → Auto Sounds** is active, that shuffle takes priority.

The F11 window remembers the setting. On an FX card use **Store Setup** and save the project. **Keep Tile** or **Keep Card** preserves a favorite sound. Record a WAV to keep the exact performance. A score stores the opening bank and moves, without a separate bank for every subsequent room.

### Shuffle Mosaic cards

Press **Shift+L** on the board, choose **Card Links** in Sound or Materials, or right-click **+ Card**. Start on **Sounds** and click **Shuffle**, then press **Space**. You can leave Mosaic stopped. Use **Instrument** to hear the board or **Hybrid** to include filtered input. **Filter** alone leaves the material voices out.

Each tab works independently. Click **All Cards** to restrict that tab to **Selected** cards in the current Mosaic scene. **Shuffle** assigns once. **Auto** assigns immediately and again on new rooms, including descents, changes of campaign, imported rooms and score loops. Turning Auto off holds the current assignments. Turn on all three to combine them.

| Tab | What changes |
| --- | --- |
| **Sounds** | Each unlocked material takes up to four seconds of mono audio starting at a card's trim. The board plays the sound at its own pitch. A shuffle draws different cards before reusing them, skips silent starts, and leaves locked slots alone. Use **U** to lock favorites or switch the bank off. |
| **Pieces** | Each available cube or stack gets its own card until you run out of either. Movement affects pan and level. Auto fills free links on drops without moving the existing ones. A piece link ends when that piece is retired. You can still link the player by hand. |
| **Groups** | Cards are divided among the materials present, counting upper layers too. Each linked card plays at 40% plus 10 percentage points per matching layer, up to 100%. The group and piece level changes multiply. |

Play **both Mosaic and the board** for Pieces and Groups. **Clear Shuffled** disables Auto for that tab and keeps manual links. The shuffle leaves the original cards, their mix, timing and the room seed alone. All Cards includes muted cards. Video is excluded. Tracker patterns can follow Pieces and Groups. For Sounds, use cards with recorded or imported audio.

Auto and live mix links belong to the open board. **Store Setup** on an FX card saves the resulting sound references and locks. Keep the source scene with the project. To capture an exact performance, record the audio.

## Try a match

Press **M** and then **Shift+D**. Zoya pushes one steel block against the other. The pair disappears, the load comes off the deck and you earn 200 points. **Z** restores the position and score. Press **P** to let Zoya take over. A manual move gives control back to you.

**M** enables matching on the same live board. Every group that already meets the current size clears immediately, including stacks. A matching pair of pink spheres also releases its gate. **Z** undoes the entire batch in one step. Try **Shift+D** in Free Play, then press **M** to collect the steel pair without pushing again. Classic Warehouse crates stay on the board.

Switch Match off for Free Play. The timer pauses and you can arrange pieces without clearing them. Switching modes keeps the instrument, tilt and recording running. The musical layers follow the pieces that remain. During Match, an arrival on an empty square waits for a move. A landing on a like cube can complete a group immediately.

Connect like materials along their edges. Bent groups count. Diagonals do not. Each block is worth 100 points, with multipliers of ×1, ×2 and ×3 for consecutive sets. Meet the set quota, release any gates, then **walk Zoya onto the glowing hatch**. She drops onto the next deck and the recorder keeps going.

| Deck | Material goal | Obstacle |
| --- | --- | --- |
| 1 | Three pairs | Learn to push, match and reach the exit. |
| 2 | Three triples | Touch the two pink spheres together to lower the gate for 150 points. |
| 3 | Three groups of four | Push Fire beside the fuse to break the barrier for 250 points. |
| 4 | Two groups of five | Use both keys and reach the hatch. |
| 5 | Two groups of six | Push a cube matching the original surface into the marked gap to repair it. |
| 6 | Two groups of four | Deliver the indicated metal to the mint IN socket. |
| 7 onward | Mixed campaign | A warehouse every third room. Other rooms vary between four and eight per group, with walls, stacks, patches and deliveries. |

A repair or delivery consumes the load, opens a walkable square and scores 300 points plus any stack bonus. The material is shown at the upper left. The patch remembers the floor at the start of the room even if you change its sound later. Striped wall blocks are solid. Empty space outside the cut edge is a drop. A fresh push over a rim costs 100 points per cube down to zero, resets the multiplier and sweeps a one-second low-pass filter over the instrument. Spheres stay on the plate. **G** shows the same board from above when stacks overlap.

### Seven campaigns

**Counterweight remembers your last campaign.** Press **Esc** to close the board. Reopen it from **F11** to start that room again with the points you had on entry. The next level is saved as soon as you enter the hatch, even during a spin. Moves inside a room and undo history stay in the current session. Sound and Autopilot wait for you to start them again.

Press **J** for the next campaign or **Shift+J** for the previous one. Each remembers its own room and opening score. Your first visit to Adventure always starts at AV-1. Other campaigns start at your current level on the first visit. Changing campaign enables Match and leaves the recorder running.

- **Mixed** alternates matching rooms and the original 64 warehouses starting on level 7, then 10, 13 and so on.
- **Warehouse** plays 1,022 rooms before cycling. WH-1 through WH-64 keep their original layouts. WH-65 starts a new set of 958 rooms ordered by minimum pushes (5 to 36). Press **J** from Mixed to enter Warehouse. To try the expansion right away, paste `WH-65`. Pasting a later level moves your checkpoint forward. Push one cube onto each amber pad. Any material fits. Placed cubes can still move. Once every pad is mint a square exit opens on a reachable tile. Warehouse puzzles pause extra drops, rim disposal and matching. They are push-only in Match. Switch to Free Play if you want to pull.
- **Match** keeps the matches, changing decks and locks without warehouse interludes.
- **Endless** builds new matching and cargo puzzles from a room code. Press **N** to jump directly to it. The original **J** and **Shift+J** shortcuts from Mixed still reach Warehouse and Advanced.
- **Shapes** gives you four cubes and a silhouette. Press **Y** to jump in. The closed hatch marks your way out from the first move.
- **Adventure** opens the Tape Temple. Press **F6** to go straight to your last chamber. Each of the first eight rooms combines cargo puzzles with reel switches and retractable bridges.
- **Advanced** alternates material-specific delivery rooms with mixed-stack matches. Press **Shift+J** once from Mixed, then **P** to hear a complete run. The first 128 stages include all 64 delivery layouts. The warehouse sequence cycles after that and match puzzles continue to vary.

The 1,022 Warehouse rooms and the original 64 Advanced variants use generated [Boxoban](https://github.com/google-deepmind/boxoban-levels) puzzle data. The outer wall becomes an impassable edge. Inside it the walls, initial player, four crate positions and targets retain the original coordinates. The original 64 puzzles range from five to 44 shortest pushes, excluding walking. See [data credits](../THIRD_PARTY_NOTICES.md) and [license](BOXOBAN-LICENSE.txt).

**Custom rooms.** Drop a plain XSB text file onto Counterweight. The first room must fit within 10 columns and 10 rows including enclosing walls. Use standard symbols for walls (#), floor (space, hyphen or underscore), boxes ($), targets (.), player (@), box on target (*) and player on target (+). The file must be under 4 KB. A single connected room needs one player and equal counts of boxes and targets. Parsing and a bounded solver run before replacing the current board. An unsolved or overly complex map stays out of play. **Shift+R** retries the imported room. Taking the exit resumes your campaign. No network access is needed.

### Tape Temple Adventure

Press **F6**. In *Thread the Reel*, hold **Shift** and push the copper cube along the deck onto the cyan reel. A bridge rises across the gap. It stays up when the cube moves off, so you can push the cube across to the amber pad. Walk through the hatch to continue.

The first four chambers have one reel. *Crossfeed* introduces a second, rose-colored reel. Each bridge matches its reel's color and markings. Moving the player alone across a reel leaves it idle. Press **G** for an overhead view, **I** for the next move or **P** to hear Autopilot play through. Undoing a switch push with **Z** lowers its bridge.

Adventure saves its own level and entry points. Your Warehouse checkpoint stays in place. After *Inner Sanctum* (AV-8), AV-9 returns to the first layout with your accumulated score. The level numbers keep increasing.

### Level codes and hints

Copy `WH-20` and press **Ctrl+V** in Counterweight to play Warehouse level 20. **Ctrl+C** copies the current campaign, room, opening points and original floor. In fixed cargo and Shapes rooms, the **Copy Code** and **Paste** buttons do the same thing. Use a short code for a fresh score. Practicing an earlier level preserves the later checkpoint until you advance past it.

| Campaign | Example with a fresh score |
| --- | --- |
| Mixed | `MX-20` |
| Warehouse | `WH-20` |
| Match | `MA-20` |
| Endless | `CW-02CD10FF-20` |
| Shapes | `CS-02CD10FF-20` |
| Adventure | `AV-6` |
| Advanced | `AD-20` |

The eight hex digits in Endless and Shapes identify the run. The last two fields of a full code are points and floor, so `WH-20-1234-1` starts Warehouse 20 with 1,234 points on floor 1. Existing short codes still work. The standalone window keeps one checkpoint per campaign in the local Counterweight preferences folder. FX cards use their own stored setup. Keep imported XSB files to replay custom rooms.

Press **I** or **Hint** to light up one step of a verified path. A mint dot shows where to walk. An amber outline and arrow show which crate to push and the mint square shows where it lands. The cue follows the plate and also appears in the fixed **G** grid. Move or press **I** again to dismiss it. A drop hint selects its material and target. A weight hint marks the load and the **+** button.

### Endless

From a fresh board press **N** for Endless, then **P** for Autopilot or **I** for a single hint. On your first visit from another campaign, Endless opens at your current level. The run seed is the eight-digit code at upper left. It is independent of the sound settings. The level number selects a room within that run.

| Control | Action |
| --- | --- |
| N | Enter Endless, or show the current room code. |
| Shift+N | Roll a new puzzle sequence at the current level with the level's starting score. |
| Ctrl+C | Copy the current Endless room code with the opening score. |
| Ctrl+V | Restore a room from its code. Short codes start with zero points. |
| I or Hint | Show one step along a verified route. For excavation it selects the target and material. Press Enter to make that drop. |
| R or Rescue | Restore a verified position or restart the same room with the score kept. |
| Shift+R | Retry the room from its opening. During an Endless puzzle this also protects the score. |

Odd levels are matches. Even levels are cargo puzzles. Early rooms teach short pushes and plain pads. From level 11 you see more walls and locks. From 26, excavate stacks and deliver the correct material to each pad. After 50, look for interacting locks and multiple deliveries from one stack. Later rooms use more chambers, narrower crossings and longer solutions. Difficulty varies within each band. The generator chooses among verified candidates, so different routes can be shorter. The campaign continues past 500 and rolls to a new run after level 99,999,999.

**Hinge rooms.** Try pasting `CW-02CD10FF-102` into Counterweight with Ctrl+V. The final load sits in a separate chute. Fill the other three pads to release the hinge. The last load is selected automatically. Click **+** to add weight until the plate holds at least 11° for five seconds. Your position also contributes to the tilt. The load slides to its pad and the hatch opens on the accessible deck. Autopilot can do this with the same mass controls.

### Shapes

Press **Y** or click **Y Shapes** on the Free Play board. Push four cubes together **anywhere on the playable floor** in the orientation shown at upper right. The mint marks show how many cubes already fit a single placement of that pattern. Tap **G** or click the diagram for an overhead view. In that view **W** goes up and **D** goes right.

You can walk over **LOCK** while arranging cubes, but cannot park a cube there. A different connected cluster stays on the deck. Finish the pattern for 400 points, listen for the chord, then walk to the mint exit. All four cubes are essential. Match allows pushes only, blocks rim disposal and pauses new drops.

| Levels | What changes |
| --- | --- |
| 1–5 | Line, square, L, T and zigzag, in that order. All four cubes share one material. |
| 6–10 | Walls appear and the diagram can rotate between rooms. Follow the orientation you see. |
| 11–20 | Each cube has its own material. Match the icons and the outline. Use **G** to see two-letter labels. |
| 21 onward | More walls, longer routes and more switching between cubes. The next increase comes at 51. |

**Reading the labels.** ST Steel, GL Glass, WD Wood, CN Concrete, WA Water, BR Brass, CU Copper, FI Fire, WI Wind, SP Space, AU Gold and AG Silver.

**Try a room.** Paste `CS-02CD10FF-1` with **Ctrl+V** for a one-push line or `CS-02CD10FF-15` for a labelled zigzag. Both examples start with zero points. **Ctrl+C** copies your room, **Shift+Y** rolls a different run at the current level with its opening score and **Shift+R** retries the same room with your points protected. Use **I** for one hint, **P** for Autopilot, **Z** for Undo or **R** for Rescue.

The generator starts with a finished arrangement, pulls it apart, then checks real pushes and the walk to the marked exit. After the first five rooms it favors candidates that require switching between cubes. The search counts pushes first and breaks ties by the fewest switches. A difficult search can stop without proving a dead end. In that case you can still play or use Rescue.

Each shape has its own final chord. The line stacks octaves and the square pairs fifths. The L, T and zigzag spread those intervals across different registers. The four cube voices keep their material, pan, key and scale as they ring out.

### When you feel stuck

- In Warehouse, Adventure, Shapes and delivery rooms, direct pushes over the edge are blocked. You can sometimes keep walking after a crate is stranded. When Counterweight proves the room is blocked, it asks **“No more moves, reset?”** The board waits for your answer. Audio and recording continue.
- **Reset** or **Enter** restarts the same room with your score and penalties intact. **Cancel** or **Esc** keeps your position and undo history. You can also press **Z** at the question to undo the last edit.
- In matching rooms you can push ordinary pieces over the rim for a penalty. Check for a useful pull, a matching drop or a side match. If an alternative is still possible, the game leaves the choice to you. A stopped search alone never declares a loss. If a hint cannot verify the current path, use **R** to return to a known solution.
- Rescue looks through recent positions, then falls back to the same opening, including an imported local room. It keeps your current score and penalties. Replaying points already credited within that room does not pay them again. A rescue starts a new undo history. Gameplay and the recorder stay live.
- **Z** rewinds one edit and its score. **M** returns to Free Play.

The generator works backward from connected sets or destinations. A separate forward pass checks real pushes, exposed layers, locks, pad order and the walk to the hatch. Search and generation run on the control thread. A timed arrival in Endless needs a verified continuation. If a slide would lose the route, the safety brake holds the load. A manual move can still create a dead end.

### Advanced deliveries

Read a stack from the bottom up. The opening load is **Steel → Water**. Push it onto **ST**. The Steel locks flush with the deck and scores 250 points, plus 100 for splitting the double. Walk or push across a filled pad. Push the remaining Water to **WA**. Send Copper to **CU** and Fire to **FI**. The side list identifies each code. When all four pads read **OK**, walk to the square exit. Crossing the wrong pad leaves the load intact. Use **G** to see behind a stack.

These layouts use the original warehouse floors and targets with a separate assignment for each of four materials. In 62 rooms one or two starting cells hold doubles. Warehouse layouts 19 and 24 use four singles. Each opening position has a verified push-only solution. Random drops and manual discards stay off during deliveries.

### Advanced matching

Select a stack to see the bottom-to-top order at lower left. The base supplies the pitch and stays out of ordinary matches while covered by a different material. Choose a material with **E**, click a square or cube and press **Enter**. A timed arrival can land on a different material at its marked square, up to three high.

- **Concrete → Glass** moves together when pushed. Land another Glass on top and both Glass layers disappear. The exposed Concrete can now join a set, repair a gap or reach a delivery socket.
- **Concrete → Concrete** weighs twice as much and rings longer. Push it from behind. It can join a set with loose Concrete.
- **Concrete → Glass → Steel** is jammed. Neither a push nor a downhill slide moves it. Put Steel on a neighboring square, or bring another exposed Steel top alongside it. Both exposed layers clear. The rest of each stack stays in place. A side match can start a chain of new matches.
- Two neighboring stacks with the same top shed one layer each, even if both stacks are solid Concrete. This happens before counting the exposed group. Each upper layer removed earns 100 points. The pair itself does not count as a complete set. **M** resolves ready caps and sets together on entry. Switch Match off to listen to stacks without clearing them.

### Balance and recovery

In Advanced Match or with **F5 Fall On** in Free Play, leave playback on to hear the suspension respond. The strip under **Balance** shows the warning, accumulated stress and time approaching a slip. **X** silences the tilt effects while leaving gravity active.

| Tilt | What to listen for | What to do |
| --- | --- | --- |
| Up to 7° | Clean plate. A sustained strain resolves with a single ringing tail. | Keep the weight near the pivot. |
| Above 7° to below 9° | Saturation and mechanical creaks begin. Stored stress drains. | Move uphill or shift a load inward. |
| 9° to below 11° | The amber stress meter fills over five seconds. Holding the angle increases drive. | Reduce weight or complete a delivery. Filled pads steady the suspension. |
| 11° and up | Faster creaks and a red **Slip** countdown. | Get below 11° to cancel. You always get five continuous seconds, even at full amber stress. |

If time runs out, an exposed downhill load slides one square. Height increases its risk. Walls and occupied spaces block the slide. Sustained overload can send it over the rim with a crash and a low-pass sweep. This costs 100 points per layer in Advanced Match. In a delivery room the missing load returns after three seconds at the amber bay marked **IN** on the grid. If the original bay is occupied or the solver cannot find a route from there, the vacated square becomes the bay. In a matching room use **Z** or replace lost material with **E** and **Enter**.

Autopilot uses the same pushes, drops and 5 kg adjustments as a player. It can lighten a load during sustained tilt even at slow walking speeds. After a detour it searches for a fresh delivery route. If it runs out of planned moves, it hands control back to you. Only a proven dead end brings up the reset question. Press **P** when you want Autopilot to take over again.

### Stacks and timed arrivals

**T** cycles normal (30 seconds on deck 1 down to 12 on deck 10), slow (45 seconds), rush (8 seconds) and off. During Match playback the upper right shows the next material. Watch the marked landing square during the last five seconds. If a matching cube is there, the load stacks to a maximum of three. A player, full stack or blocked space redirects the landing or holds the drop. Outside Advanced, a different material also redirects it. Arrivals pause during transitions, once the exit opens and throughout warehouses.

To make a stack yourself, choose a material with **E**, click a cube of that material, then press **Enter** or **Stack**. A stack moves as a unit. Its entire weight counts and each layer contributes to the connected group and rhythm. Five connected glass cubes plus a glass cube landing on one of them can complete a group of six. **G** shows the exact heights on the overhead grid.

**Stacks are push-only in Match.** Plan an approach before adding weight. In Free Play you can still pull them with **Alt** when pulls are enabled. Each layer above the bottom earns **100 bonus points** when you match the stack, deliver it, patch a hole or set off a fuse. This bonus is added after the multiplier. A three-high stack earns 200 extra points, but pushing it over the rim costs 300. Select a stack in Match to see both amounts. **Z** restores the previous position and score.

The original matching generator uses the reverse-play principle illustrated by [gym-sokoban](https://github.com/mpSchrader/gym-sokoban). It works back from completed groups, places barriers on push destinations and checks a legal push-only solution with a walk to the hatch. Timed arrivals avoid the verified route and premature group clears while that route is intact. Manual moves can create dead ends. Warehouse Autopilot can search again from the current position. Use Undo or retry if blocked.

## Sound

Press **L** or click **Sound**. You can keep playing while the panel is open. Left and right clicks cycle settings in opposite directions.

- **Plate Oct** sets the floor register from 0 to 3. Click the note on the main board to change the shared root. New sessions start with D1 and open fifths.
- **FM Oct** ranges from 1 to 5 and starts at 3. **O** cycles it. The root stays shared with the plate. In Auto FM, **FM Blend** mixes from the native sustained voices at zero to the FM preview at 100%. It starts at 72%. Board impacts, room, percussion and the effects route remain available. A missing preview leaves the native bed audible.
- When a clear opens the hatch, the last cubes ring out as you walk to the exit. Wood fades sooner than Glass or Gold. Raise **Resonance** for a longer decay. Earlier matches still clear quickly.
- **Fade** sets zero to 12 seconds between decks, initially six. **Floor Auto** advances material on descent. **Floor Hold** keeps your chosen surface. A release bank keeps the outgoing room sounding as the next one comes in. The pulse continues without restarting the bar.
- **BPM** controls a local 16-step bar from 30 to 160 BPM in steps of five. Cycle below 30 for Off. There is one resonator per metal. Each Copper, Silver, Gold, Brass or Steel layer adds one evenly spaced strike per bar up to 16. Each metal enters on its own step. A moving white mark follows the clock. Metal positions influence pan. Wind deepens a low-pass sweep, Fire adds noise and touching Space adds reverb.
- For a **manual group**, select one or more audio cards in Mosaic, choose the material beside **Card Links** in Sound, then click **Link Selected**. While both are playing, the cards retain 40% level with no cubes and gain 10 percentage points per layer up to unity at six. Click **Unlink** for that material to restore the mix. A card follows one material at a time. A separate piece link multiplies this trim. Material bindings are scoped to the active scene and survive deck changes.

### Playing a smooth drone

Press **B** or click the hits button to cycle through three settings. **Shift+B** or a right-click moves backward. From Hits On, **Shift+B** goes straight to All Hits Off.

| Setting | What you hear |
| --- | --- |
| Hits On | Steps, knocks, scrapes, falling loads and board effects. |
| Avatar Off | The original quiet setting. Steps and knocks are muted. Scrapes, falling loads and board effects remain. |
| All Hits Off | Sustained material voices and the 16-step metal sequence. New game contacts, drops, jams, blasts, creaks and Echo Trail attacks are silent. Existing tails and the final chord fade naturally. |

Movement still changes the drone, stereo position and rhythm. To remove the sequenced metal strikes too, set **BPM** to **Off**. FM, linked samples and external inputs keep their own sound. The standalone board remembers the hits setting. On an FX card use **Store Setup** and save the project. You can change the setting during performance score replay.

### Listening to layers

A mixed stack shares one three-mode voice. The base retains its fundamental. The materials above it tune the upper modes and change decay, brightness and contact texture. Metal rhythms and Mosaic group links count the actual layers of each material.

| Bottom and upper material | What to listen for |
| --- | --- |
| Concrete and Glass | Low concrete tone with bright, ringing overtones |
| Steel and Water | Wavering metal partials over the steady root |
| Copper and Fire | A saturated roll that accelerates into the next downbeat. One heated stack strikes steps 1, 7, 12 and 15. |
| Glass and Wind | A moving low-pass filter on the glass voice |
| Any material and Space | A wider, sustained reverb tail |
| Three different materials | Stronger pitch movement and rough beating |

## Playing the board

The cube faces, stacked layers, walls and floor share a single perspective. Clicking an exposed upper layer selects the entire stack. The center rings mark the pivot. Move the amber dot toward the crosshair by moving weights, including Zoya. The balance gauge responds to the sum of the moments about the pivot. The floor rocks past equilibrium and settles. Staying off balance is allowed.

| Control | Action |
| --- | --- |
| WASD or arrows | Walk along the two axes of the isometric grid. Hold to repeat. |
| Shift + direction | Push the adjacent piece one cell. Walking into a piece without Shift taps it. |
| Alt + direction | Pull the piece behind the player into its former position. |
| Ctrl + direction | Press and rub against an adjacent piece without moving it. |
| Click a body or Tab | Select a piece, including Zoya. Adjust its mass with the on-screen minus and plus controls. |
| M | Toggle Match on the live board. |
| J / Shift+J | Cycle campaigns forward or backward. |
| F6 | Enter or resume Tape Temple Adventure. |
| U | Open Materials. Click Per Level to change how the next room sounds. |
| N / Y | Enter Endless or Shapes. Hold Shift to roll a new run at the current level. |
| Ctrl+C / Ctrl+V | Copy or open a level code in any campaign. |
| G | Toggle the overhead grid. The same keys and click targets work in either view. |
| C / Shift+C | Cycle the player forward or backward through Cat, Sasna and human Zoya. |
| K | Toggle push-only play. Pulling is allowed initially. |
| T | Change the drop clock. The active timer panel is also clickable. |
| Click an empty square or eligible cube | Set the landing target. E chooses the next material and Enter drops or stacks it. |
| I / R | Hint / rescue during puzzle play. |
| Z | Undo a push, pull, drop or weight edit, including the player position at that point. |
| Q or F | Cycle the floor through the twelve materials. |
| B / Shift+B | Cycle forward or backward through Hits On, Avatar Off and All Hits Off. |
| X | Toggle tilt distortion. Drive rises from zero at 7 degrees to full at 11 degrees and recedes as the deck settles. It affects only Counterweight. |
| V | Choose Auto, Plate, Sub or Bell. The voice choice and player mute are saved with TapeSister preferences. |
| P | Toggle Autopilot. The pace beside it sets seconds per decision. A manual movement takes control. Turning off Autopilot holds the resulting sound. |
| Space or Play | Start or stop this instrument. Stop also finishes an active take. |
| Backspace | Stop this instrument. Shift+Backspace is TapeSister's DSP panic. |
| Shift+R | Retry this deck and clear object links. Keep the sound settings and player links. |
| H or ? button | Show the key guide. |
| Escape or back button | Close the board and finish any take. Your campaign reopens at the start of the saved level. |

Left-click a key, scale, speed or material to cycle forward and right-click to reverse. Pitches follow the selected root and scale. Impacts, rubbing and the motor add unpitched texture. Floor material changes the plate's spectrum, decay, friction and color. The amber curve illustrates resonance. The level bars show the dry instrument.

Steel, Glass, Wood, Concrete and the half-full Water cube are joined by Brass, Copper, Gold, Silver, Fire, Wind and Space. Brass rings brightly. Copper has a darker, shorter decay. Fire and Wind add filtered noise. Each cube touching Space sends more of the board into a stereo reverb. Press against a Space cube with Ctrl and a direction to swell the tail. Space is also available as a floor.

In Free Play, Autopilot balances the deck, adds loads and moves the existing pieces when all sixteen object slots are full. In Match it follows the verified route and walks to the exit. Classic warehouses preserve the original number of crates. After an unplanned move it can look for nearby matches and releases, but it cannot guarantee a solution from every hand-built position.

## Working with TapeSister

- **Sound** travels through the existing FM bus, FX Canvas route and SYNTH capture tap. Use **Level** on the board to set the instrument volume. The default is calibrated against the startup welcome. FM Logic's preview trim no longer turns the board down. Check the shared FM bus routing in F9 if the meters move but you hear nothing. A stereo soft knee above 0.42 keeps coincident peaks below 0.69 before the recorder and downstream effects.
- **Auto** starts on the plate when there is no FM preview. Leave Counterweight playing and open FM Logic. When the preview renders, **V AUTO FM** lights up. Each completed edit replaces the FM layer over the tuned plate. It loops up to four seconds of the render, transposed from C4 to the selected root and FM octave. This changes playback speed, including envelope and LFO rates. The FM patch keeps its own overtones and pitch movements. Closing FM Logic leaves this layer playing for the session. Choose **Plate**, **Sub** or **Bell** to use a fixed voice. Only the mode is remembered on restart.
- **+ Tile** — Select a tile with audible material near the start on the main canvas. Click a piece in Counterweight, then **+ Tile** and Play. A **T** appears on that piece. The lower left shows its tile number, name and envelope meter when selected. The first four seconds of the tile shape the volume of its tuned sound. Try a rhythmic loop so the change is easy to hear. Click **– Tile** and attach it again to refresh a snapshot after edits.
- **+ Card** — Select an audio card on Mosaic, click a piece in Counterweight, then **+ Card**. A **C** marks the linked piece. Start Counterweight and play Mosaic through that card. **WAIT FOR** shows the assigned card. **LIVE PAN** means Mosaic is processing that connection. Try linking Zoya and walking while a long card loops. Position and mass trim the card's stereo levels. A card follows one piece at a time. **– Card** or Stop restores the original mix. The link leaves card settings, pitch and transport intact.
- **Rec** streams Counterweight, including its internal reverb, drive and falling filter, to a unique stereo WAV in Captures. A one-hour take at 48 kHz needs about 1.38 GB. Switching modes, retrying a deck and taking the hatch keep the recording running. It excludes downstream effects and the rest of Mosaic. Press Rec again to finish. Use TapeSister's program recorder to include other players and effects.
- **To Mosaic** finishes the current take or uses the last completed one. It adds a single EVENT ONCE card at the current playhead of the active scene, with normal Mosaic undo. Switch the event to Loop before extending it for repetition. FM Logic can stay open during transfer. A conflicting edit, recording, Gallery sequence or full scene leaves the WAV available for retry. Above 262,144 frames the WAV loads in the background at the playhead position where you requested it. Above 16,777,216 frames (about 5 min 50 s at 48 kHz), check the memory estimate and click **To Mosaic** again within ten seconds to confirm. Keep Counterweight open until the import finishes. A scene change prevents placement in the wrong project. You can always drag the archived WAV from Captures to the Mosaic timeline.

Closing Counterweight or replacing the project clears the live layout, score, links and snapshots. A cleared piece stops controlling its card. Undo can restore the link until its slot is reused or the deck changes. Player links travel with the selected character between decks. Record a performance to keep it. Project files and offline rendering use the resulting audio cards.

## Performance checks

The closed state has no renderer, simulation, sample buffers, recorder worker or running voices. The control thread computes physics, note coefficients and paths. The device callback runs at most eighteen three-mode voices including the player and plate, one optional FM loop, five metal resonators and a fixed four-tap reverb per deck. A crossfade temporarily runs two decks. The warehouse solver is bounded at 16,384 search states. Only a recording starts a disk writer. The window skips minimized redraws, slows down at rest and stops repainting an idle board. Software rendering reuses the settled scene when meters and link indicators update.

For a hardware check open F12 with a familiar arrangement playing. Compare callback load and underruns before opening, during fast Autopilot, while minimized and after closing. Try a card link, record a short take and check its WAV before saving a test copy of the project. Run the controller and audio regression with `ctest --test-dir build -R counterweight --output-on-failure`.

In match play, **I Hint** and **R Rescue** share the top bar with Autopilot, above the board in both projected and grid views. The I and R shortcuts still work.
