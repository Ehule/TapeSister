# Take one set to another computer

Use **Gallery → Sequencer → Sets + Shuffle → Collect Performance** to make an editable copy for rehearsal or a show. Collect leaves the open project, its save location and its unsaved changes alone. Save the original separately if you want to keep those edits there.

## Pack the set

1. Stop the sequence, keep or discard any preview and select your named set. If you want the same returns every night, keep the take before collecting. A plan can still make new choices when played.
2. Finish any recordings or Evolution jobs. For a personal instrument you just edited, use **F11 → Instruments → Save New** first.
3. Click **Collect Performance**. Select any extras across the four tabs. The count covers all tabs. Scroll or use the arrows to browse. **Clear Tab** only clears the current category.
4. Click **Choose Folder**, browse to the destination and enter a new folder name. Wait for **Collected**. Escape cancels before the final move. Existing folders are protected.
5. Copy the whole new folder to writable storage on the stage computer. Keep the folder structure and filenames intact. Open the enclosed `.tsr` with a version of TapeSister that supports Collect Performance.

| What you select | What travels |
| --- | --- |
| Named set | Its steps, markers, fades, Form choices, returns, pins and referenced Gallery canvases. The native project carries the audio, all Sample pages, REC BANK, TrackSister and saved routing. |
| Visuals on those canvases or in Mandala | Referenced files and supported media in each selected pool. Each pool uses its top level only. The project uses relative paths inside the copy. |
| KEEP Originals | Selected `KEEP_*.wav` files from Captures. A KEEP already placed on a tile travels as project audio even when you skip the archive original. |
| Scores | Saved Counterweight `.cwscore` files in Captures and scores open on boards. Each selected score brings its same-name WAV if present. |
| Evolution | Select a generation to take its sources, eight children, recipe, saved State, votes and both branches of its ancestry. |
| Instruments | Each saved patch and its matching source audio. |

The extra tabs are optional. The full Sample and recording banks protect references from instruments, patterns and routes. Check the banks and the contents of visual pools before sharing a copy with anyone else. Large pools take time and disk space.

## Rehearse the copy

- Disconnect the originals. Open the copied project. TapeSister checks the inventory, byte counts and checksums of the collected files before replacing the open project. If **Check Set** names a missing or changed file, restore it from the original collection or collect again. Allow time to check large recordings before the show.
- Play the set in Gallery. Check the transition into the pinned ending. Verify the audio interface, channel assignments, external inputs and any networked applications on the receiving machine.
- Open **F11 → Instruments**, recall a patch and hold **Z**. In **F11 → Evolution**, play a child and follow its parents. The **Set Library** label means Save New, Grow and votes use the copy. Opening an ordinary project or choosing New restores the usual libraries.
- Open Counterweight and drop a score from `Performance/Captures` on the board. Use **F2 → Replay**. Stop returns to your puzzle. The score plays through the current sounds, key and tempo. The paired WAV preserves the recorded sound.

## Keep a new version

Ordinary Save updates the project in place and preserves the collected files. Keep `performance.tsc`, `manifest.txt` and the entire `Performance` folder beside the TSR. There is a short guide in `Performance/START HERE.txt`. Additional library saves and votes stay editable. New recordings still go to the computer's usual Captures folder. Use Collect again to include new material, new visual references or a different selection in a fresh checked copy.

Audio drivers, live hardware, the host's preference folders and external applications remain on each machine. Ordinary Save As and project ZIP export retain their usual scope.
