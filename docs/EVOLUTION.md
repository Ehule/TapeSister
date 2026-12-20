# Evolution • F11

Select 0.05–15 seconds of audible mono or stereo material at 8–96 kHz in a Sample tile. With no selection the whole tile must fit. Open **F11 → Evolution → New Family**. The worker makes eight playable WAVs. The first generation uses the selected passage in both roles. No network request or external program starts.

## Play and branch

1. Try three notes with rests. Compare **0** (unchanged source level) with **1–8** (equal stereo RMS within this generation). Stop ends just the preview. Keep, Reject, Skip and Revisit append listening decisions for the last child. Copy to Tile makes an independent editable Sample copy.
2. Play 2, Set A, play 6, Set B. Turn on Lock Gaps and press Grow 8. A determines the time grid. Gaps preserves A's exact digital silence. Lock Image applies one moving gain to both channels, preserving A's instantaneous stereo ratio. B and any armed return influence that gain. Without Image, the renderer mixes the voices through saturation and moving stereo gains. Distance changes how strongly the transformations act. Matching happens last, with a 0.94 peak ceiling. RMS is an electrical comparison, not a perceptual loudness measurement.
3. Go to A or B follows a stored parent and plays it. Prev and Next browse completed generations, including other families. Set A, browse to a different family, set B and grow a cousin. Recipe restores the displayed generation's seed, parents, locks, distance and saved return. For a root, select the original passage again or Copy to Tile its Source and use New Family. For a cross, press Grow 8. The actual WAVs remain authoritative across renderer changes.
4. Close and reopen. The newest complete generation appears first on restart. Browse back and repeat the comparison without a model. A missing file gives a warning. No missing voice is substituted from the active bank.

## State Studio exchange

**Folder** copies the generation directory path. Open Source.wav and Reference.wav as the source and reference in Tessa State Studio. For two distinct parents, first grow a local cross. Render a state outside the family folder. Return to the cross, press Recipe, then drop the returned WAV on Evolution and press Grow 8. Compare with the local cross at the same seed. The external render supplies 55% of the secondary input before mutation. State WAV reloads the archived return. Clear WAV bypasses it. A successful generation consumes the armed return. The external input must fit the same passage limits and be at most 16 MiB. Long or short references are linearly fitted to A, which can change pitch. WAV decoding uses TapeSister's usual normalized sample range.

This is a manual audio exchange. The eight transformations are local DSP. TapeSister cannot verify who rendered a WAV. No model execution, listener recommendations, training or Tessa project import is included. Validate with a real State Studio render before treating that dependency as tested.

## Storage and checks

With a [collected performance](COLLECT_PERFORMANCE.md) open, **Set Library** reads and writes the copy. Selecting a generation for collection brings both parent branches, including crosses between families.

The usual library lives under SDL's TapeSister/Evolution preference directory, separate from projects and Captures. Back up the entire directory with its numbered folders. Each contains float WAVs for the edited inputs, optional State, eight candidates, a family.txt commit marker and optionally votes.txt. Parent numbers encode generation × 10 plus slot (0 for Source). Do not edit the folders in place. Incomplete writes without a marker are ignored. Maximum stereo storage per 15-second 96 kHz generation with a return is about 121 MiB. Older generations stay on disk. The worker holds one child at a time. File selection, preview decoding and tile preparation use the controller. The callback only plays the usual preview voice.

Run CTest with -R tapesister_evolution_tests. Run the SDL application with --diagnostic-performance 10 evolution in a disposable user profile. It grows two generations, uses child 7 as a synthetic external WAV, crosses 2 and 6, auditions child 3 and uses history KEEP. Check the float stereo take for three pitched bursts and intervening silence. This checks the file boundary independently from State Studio.
