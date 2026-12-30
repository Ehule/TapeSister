# DJ sets with TrackSister and Mosaic

Build a mix from XM and MOD files and keep the source songs editable. You can use
two ordinary Mosaic **Song** cards to try the controls without SampleSister.

## Prepare a set

1. In SampleSister 1.4, open **DJ sets** and choose the folder with the original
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

## Analysis and playback

Grid BPM assumes four tracker rows per beat. The live display follows tempo
and speed commands. The label shows the source grid estimate, Camelot code
and a shortened title. The chosen clock ratio multiplies tracker tick speed
while samples play at their original note pitches. The timing of tick effects
changes with the clock. A local tempo change or an unusual beat grouping can
still move the drums out of alignment. Rehearse these points by ear.

Overlaps use linear gain fades. The player limits each incoming fade to half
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
