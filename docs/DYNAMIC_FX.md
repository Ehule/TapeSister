# Experimental FX Rack

Work on a **separate copy**. A project with rack cards uses Matrix I/O version 2.
Older builds cannot read that format. Projects without rack cards still write
version 1. Keep the original project for live use and for comparison.

## Add a seventeenth effect

1. Open **F9 → Add Effect +** or use the FX Canvas effect menu. When all
   sixteen numbered ports are occupied, choose an audio effect such as
   **Spectral Return**. The new card starts unpatched and the FX Rack opens.
2. In **INSERT AFTER**, select the processor or bus whose output you want to
   treat. Every destination already fed by that row now receives the result.
   Multiple inserts on a row run in creation order. Inserting after an effect
   that feeds several paths affects all of them.
3. Use **OPEN SPECTRAL** to work with the image. Use the card's bypass
   control for comparison. **UNPATCH** disconnects the card and keeps its
   settings. **REMOVE** asks for confirmation.
4. **LOCATE** shows the card on the canvas. Double-click the card or use
   **FX RACK** to return. Scroll each column independently. The number
   after the effect name is a persistent ID and can exceed the card count.
5. Save the copy, close it, and reopen it in this build. Check the original
   sends, returns, detector inputs and hardware outputs before performing.

## Patch individual paths

Use **UNPATCH** before switching between an insert and explicit cables.
In **PATCH**, select input rows and output destinations independently.
Click to toggle a cable. Shift + wheel changes level by one percentage point.
Use **KEY** to route a compressor detector and enable its external input.
The canvas also accepts cable drags. A new parallel path can raise the mix
level if the dry route is still connected. The rack rejects instantaneous
cycles, including loops through the numbered ports.

## How it works

The existing Matrix port numbers, sidechain columns, feedback delays, speaker
and device addresses stay in place. New cards use stable IDs and a dynamically
allocated list of cables. Only the dependencies on original processor rows
use a fixed bit mask. The control thread validates the combined order, stages
engines and reserves audio buffers before committing. A retained effect can
keep its engine when cables change. Both frame and span processing use the
same prepared rack. No configured maximum replaces the old total of sixteen.

## Experimental boundaries

- Route an individual Mosaic card, tile or tracker lane through an existing
  bus or numbered effect to reach the rack. Use the numbered ports for
  delayed feedback, control-only modulators, MIDI learn, advanced mappings,
  full pedalboard and Meta editing, and individual effect profiling.
- The rack offers basic parameters, bypass and dedicated Spectral, EQ and
  Ferrite windows. Rack slider changes take effect on release. Rack HR
  sends observe routed audio. Leave direct event cues on their existing sends.
- Branch clipboard operations and Gallery movement import still allocate
  numbered ports. Use whole-project save and reopen for composite patches.
  Existing canvas position storage and physical channel counts are unchanged.
- Available RAM, persistent IDs, effect cost, buffer size and callback time
  constrain practical size. Immutable rack edit records are shared with
  history and project workers and remain allocated until application exit.
  Retired audio programs and engines are collected separately. Long editing
  sessions and very large patches need further memory and timing tests.
- Keep a separate performance build until the expanded paths have been
  tested on your audio hardware. Test live changes at a safe monitor level.

## Regression coverage

Run the CTest targets `tapesister_dynamic_fx_tests` and
`tapesister_fx_canvas_controller_tests`. They exercise the seventeenth card,
a 129-card routing and save/load case, image filtering and release, mixed
paths and cycle refusal, recovery of original ports, sidechain and last
hardware output addressing, and editing through the native controls.
The growth case checks routing and recall. It does not measure a live
machine's capacity for 129 active filters.
