# DJ sets with TrackSister and Mosaic

Build a mix from XM and MOD files and keep the source songs editable. You can use
two ordinary Mosaic **Song** cards to try the controls without SampleSister.

## Prepare a set

1. In SampleSister 1.4 or later, open **DJ sets** and choose the folder with the original
   modules. Scan it, or reopen its saved scan. Choose an opener and add matches.
   Check each song's patterns and timing before setting the entry and exit.
2. Choose **Open in TapeSister** to save a new set folder and start the included
   player. **Save set** just writes the folder. Keep its numbered songs beside
   **Set.tsdj**. You can move that whole folder to the performance machine.
3. To load the folder yourself, drop **Set.tsdj** onto a stopped, empty Mosaic
   canvas or run **tapesister --dj-set "/path/to/Set.tsdj"**. Use Gallery to add
   a canvas if one already contains cards. The import validates each song before
   adding any cards, leaves the sample bank alone and supports a single Undo.
4. Press **Space** to play. The two columns follow the timeline downward.
   Each song plays once with a private tracker clock. The first 16 songs get
   markers in the corresponding unused marker slots. Close the decks and
   adjust a card's position, fades or FX routing as usual. Right-click a
   card to work with its tracker data.
5. Save a new TapeSister project for the edited version. Reopening the same
   Set.tsdj imports the exported plan again. Keep Plan.json to revise that plan
   in SampleSister, and check artist names against the original sources before
   using Tracklist.txt as credits.

## Play the transitions

Click **DJ** under the TapeSister title or use **Ctrl+J** while in Mosaic.
The decks show successive Song cards in time order. Other types of card keep
playing in the arrangement.

| Control | What you hear |
| --- | --- |
| **<** and **>** | Pin a pair for rehearsal. **Follow** returns to the timeline and advances once the outgoing song ends. |
| **Cue A**, **Cue B** | Move the common transport to the corresponding card's start. A paused set stays paused. |
| **Preview −5s** | Seek up to five seconds before B. This uses the main mix. There is no separate headphone bus. |
| **Loop Mix**, **Release** | Repeat the overlap of A and B, then let the timeline continue. This replaces the Mosaic loop range. |
| **Auto** | Use the fades on the cards. The automatic display shows elapsed overlap. |
| Fader | Drag to take over the two gains for their overlap. A is on the left. B must enter before A ends and last at least until the end of A. Seek, change pairs, choose Auto or close the panel to return to the saved fades. |
| Channel buttons | Cut or restore one tracker channel on this placement. Its playback continues silently, including its effects. The cut is saved and undoable. |

The fader is a performance control. Use the output recorder to capture live
moves. The project stores card fades, cue offsets, clock ratios and channel
masks. A project using the latter three settings needs a DJ-capable reader
(Mosaic versions 30 and 31). Other projects retain their existing format.

## Shared Memory

In SampleSister 1.5, scan the original collection once to create played sample
maps. Choose an opener, enable **Shared samples only**, then add a second
song. Select that second song and choose **Find samples**. A match can have
different instrument numbers, names, pitches or tracker channels in the
two songs. **Link** aligns the chosen attacks, changing A's out and B's in.
**Link whole set** plans adjacent pairs together. Check the length after
linking. Shorter bridges and wider cue ranges can reveal more options.

Start with 12 bars and a one-bar loop. The loop can be up to a sixth of
the bridge. Short percussion hits work best when they recur within that
loop. Watch for long rests, note cuts, pitch changes and effects. The
scanner estimates channel roles and cannot predict every audible detail.

| Part of the overlap | What happens |
| --- | --- |
| First third | A sheds its other voices. B plays silently from its cue. |
| One third to halfway | A repeats its phrase with the shared sample exposed. |
| Halfway to five sixths | B brings in percussion, low parts and other channels around A. |
| Last sixth | A gives the common sound to B. B continues its own performance. |

The loop replays the tracker phrase, including its notes, pitch and effects.
It does not turn a short sample into a continuous pad. TapeSister identifies
each playing voice by its decoded waveform, including a release tail when
another instrument starts on the same channel. The fader can change the mix
stage during the overlap. The phrase itself follows the scheduled time.

Press **H** or **Hold Sample** before the solo begins. The timeline parks
at that point while A loops. **Release** or **H** before the solo cancels
the hold. During the solo it lets the active repetition finish. **Auto**
also returns the mix to the timeline. Disable range and marker repeats
before using Hold. Use **Preview −5s** and **Loop Mix** to rehearse an
entire transition separately. Seeking clears a pending hold.

Bridges are saved with the paired cards in Mosaic versions 32 and 33.
Breaking the overlap or removing a required waveform disables the bridge.
Rebuild in SampleSister after changing the cue, song, clock or channel
assignments. The panel's manual fader and hold are performance gestures.
Record live output if you want to keep those decisions.

## Live control and rehearsal

**Start live** in SampleSister opens an enrolled player paused at the start
of the set. The local desk and the DJ panel can both operate the transport.
See [the Skydive manual](SKYDIVE.txt), S17, for the same controls from a
desktop agent. A normal file drop or opening a project leaves live control
off. No network listener is added to TapeSister. The opt-in launch form
is `tapesister --shared-live Set.tsdj session-directory`. Use the private
session directory created by SampleSister. Commands are read on the UI
thread and applied under the audio lock. A changed canvas ends the session.

To render the saved arrangement without opening the performance UI, use a
new output filename. Keep the numbered module files beside the manifest.

~~~sh
./tapesister --dj-render "/path/to/Set.tsdj" "/path/to/Rehearsal.wav"
~~~

Use `TapeSister.exe` on Windows. Output is 48 kHz stereo float WAV from the
Mosaic song cards, including tracker effects and the scheduled bridges.
Live holds, manual gestures, hardware routing and the master chain are
outside this render. Split sets that exceed the standard WAV size limit
(about 3 hours 6 minutes). Check levels before playback.

## Analysis and playback

Grid BPM assumes four tracker rows per beat. The live display follows tempo
and speed commands. The label shows the source grid estimate, Camelot code
and a shortened title. The chosen clock ratio multiplies tracker tick speed
while samples play at their original note pitches. The timing of tick effects
changes with the clock. A local tempo change or an unusual beat grouping can
still move the drums out of alignment. Rehearse these points by ear.

Ordinary overlaps use linear gain fades. The player limits each incoming fade to half
the incoming card and the unused part of the outgoing card, keeping the
scheduled overlap to two songs. Explicitly trimming the last song adds an
editable fade of up to two seconds. Full endings are left intact. A mismatch
between a source and the host's decoded duration can reject a cue. Check that
song individually and try a different cue, or use the natural end.

## Exchange format

A set contains an ASCII text manifest. The header is followed by 1–64 lines,
each using a single space between fields. LF and CRLF are supported.
All numbers are unsigned decimal integers.

~~~text
TAPESISTER_DJ 1
MOD 0 0 0 10000 0 1250 8A Opener
XM 480 62000 7680 10200 4 1225 - Second song
~~~

The records refer to **01.mod** and **02.xm** in the same directory. The
format determines the extension. No source paths or commands occur in the
records. The remaining fields in order are

- Entry and exit in original song milliseconds. Zero exit means natural end.
- Incoming overlap in playback milliseconds, from 0 to 300000.
- Tracker clock multiplier times 10000, from 5000 to 20000.
- Muted channel mask. Bit zero controls channel 1. Higher unused bits must be zero.
- Nominal source grid BPM times ten, then 1A through 12B or a dash for unknown.
- Display title, from 1 to 48 printable ASCII bytes. Full names stay in the tracklist.

The manifest is limited to 16 KiB, a module to 128 MiB, the combined source
files to 512 MiB, and a timeline to 24 hours. The exchange contains local copies
of the music. It can be used offline once exported.

The embedded Mosaic pattern test includes generated XM fixtures for the
exchange, playback, UI, validation and project round trip.

### Shared Memory records

Header `TAPESISTER_DJ 2` permits one optional line immediately after each
incoming song. Unlinked transitions still use the ordinary fades.

~~~text
MEMORY 2 1 6 3 1875 5 2 3 4 END
~~~

The fields give the outgoing instrument and slot, incoming instrument and
slot (all one-based), loop period in milliseconds, then the percussion and
low channel masks for A and the corresponding two masks for B. Bit zero
selects channel 1. Masks on a deck must be disjoint. The literal END closes
the record. The host compares both decoded waveforms byte for byte and
checks the period (25–50,000 ms, up to a sixth of the overlap) and masks
before installing any songs. The manifest contains no audio or commands.
