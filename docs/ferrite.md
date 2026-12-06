# Ferrite resonant EQ

Choose FERRITE in the FX Canvas add/replace menu or cycle a pedalboard child
to FERRITE. Double-click a canvas card, select EDIT FERRITE in the inspector,
or use the pedalboard child's EDIT FERRITE button.

OG uses eight overlapping, sweepable peaking sections (200–5000 Hz,
±10 dB, provisional fixed Q 1.5), inspired by the documented LOMO K4-6 tuning
ranges. Experimental stores independent boost and cut sections per band
(20 Hz–20 kHz across eight overlapping regions, ±18 dB, Q 0.5–8).
Independent frequency and Q permit asymmetric boost/cut, including a narrow
notch inside a wider boost. Identical opposite filters cancel in the linear
steady state. These are digital minimum-phase peaking filters, not a measured
LOMO or Pultec circuit, and do not reproduce Pultec low shelving topology.

Linked stereo reads the left bank for both channels while keeping independent
histories. Dual mono reads the independent right bank. Switching either mode
or stereo linking retains unused settings; COPY L TO R deliberately overwrites
both modes and drive on the right. FLAT MODE clears gain only on the current
side and mode. Drag horizontally or use the wheel; Shift is fine, right click
resets a control. Color Drive is optional soft saturation, not a magnetic
hysteresis model. Use the usual slot/card mix, output gain and bypass.
The graph is the linear response, not a spectrum analyzer or a saturation
measurement. Extreme overlapping boosts can require reducing output gain.

The same kernel is used in P1, independent pedalboards and standalone cards.
State is value-owned in projects, board presets, Sister presets and undo;
old type IDs are unchanged. No audio callback allocations or buffering.
New advanced controls are not yet individually mapped to MIDI Learn or
modulation; existing mix/gain/bypass controls remain available.

Validation includes numerical response and measured sine gain, independent
stereo/dual mono, exact neutral response, reciprocal filters, serialization,
and rapid edits across rates. Full native UI/build and listening tests remain
necessary before merging.
