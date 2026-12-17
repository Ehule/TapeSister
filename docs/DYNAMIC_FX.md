# Adding effects in FX Canvas

**F9** and **Shift+F9** open FX Canvas. Tile and tracker shortcuts lead to the
same canvas. The separate routing grid and experimental rack window are retired.
An effect's number is its saved identity. You can leave gaps in the numbering.

## Add a parallel Spectral Return

1. Save a separate copy of the project. Open **F9**. If a legacy serial chain is
   still active, audition it first. **Use Saved Chain** attempts to import it.
   If a conversion is unsupported the original routing stays in place.
2. Choose **+ Effect → Spectral Return**. A new effect starts unpatched, even
   when the arrangement already has sixteen effects. Select it and use
   **Open Spectral** to edit the mask.
3. Drag the right output of the desired source to the left input on Spectral.
   Drag Spectral's output to Main. Leave the original dry cable in place.
   For just one Mosaic event, start the cable at its card instead of the bus.
   Check its dry route after patching. **Use Bus** restores its ordinary path.
4. Select a cable and use **Shift+wheel** to set its level. Start low so the
   summed return leaves enough headroom. Delete removes a selected cable.
   **Ctrl+Z** undoes the last edit. **Shift+Z** frames the graph.
5. Save and reopen the copy. Check the level and mask, movement changes,
   hardware sends and CPU headroom before using it live.

## Finding the old routing controls

| Task | Control |
| --- | --- |
| Open a pedalboard, EQ or another dedicated editor | Double-click the effect. Select it once for inspector parameters. |
| See individual tile and tracker sources | **Sources** on the toolbar |
| Adjust pan or mono, return a source to its bus, change track inheritance | Select the source, then **Routing** in the inspector |
| Name an interface port | Select the input or output, then **Routing → Rename I/O** |
| Change Main headroom or primary board insertion | Select Main or the primary Pedalboard, then **Routing** |
| Compare or recover the graph that was opened | **Routing → Hear Original / Hear Edited** or **Restore** |
| Clear connections or return to defaults | **Routing → Clear Cables** or **Reset Routes** |
| Open the existing spatial and speaker editors | **Routing → Spatial** or **Speakers** |
| Key a compressor | Patch its lower input and enable external detection in the compressor |
| Allow protected loops or cut all feedback | **Routing → Feedback** or **Cut Feedback** |

A direct cycle is rejected unless the feedback guard can turn it into a
delayed connection. Delayed returns are limited to 50% gain. Keep monitoring
levels low when experimenting with feedback. **Inspector** returns to the
parameter page. See [FX Canvas](FX_CANVAS.md) for multi-selection, cable
rerouting, movement views, modulation and arrangement controls.

## Projects and capacity

Opening the canvas leaves the project's saved signal path in place. The first
sixteen stored effect ports, interface addresses and existing file keys are
preserved. Extra cards use persistent IDs and variable-length connection lists.
Inserts saved by the earlier experiment retain their inline behavior. To cable
one freely, select the card and choose **Routing → Unlink Insert**. Unlink an
inline insert before importing a movement that depends on it.

The project writer uses Matrix I/O version 2 for additional cards. Direct
sends to them can also require newer project, tracker and Mosaic records.
Keep the original project folder for older builds. A file written with these
features can be incompatible with earlier releases.

The canvas no longer imposes a sixteen-effect limit. Processing time, memory,
the device buffer and each effect's own limits still matter. Adding cables
does not increase the number of hardware ports. The control store retains
immutable patch revisions for the session so that audio, undo and Gallery
snapshots keep stable references. Long editing sessions can increase memory use.
