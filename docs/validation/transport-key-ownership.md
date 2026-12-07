# Transport shortcut ownership

The global Double Escape hook is removed. MIDI Learn owns both Escape taps; the visual child handles Escape locally.

| View | Space | Backspace | Shift+Backspace | Escape |
| --- | --- | --- | --- | --- |
| Mosaic | Play/pause/resume | No transport action | Suspend DSP and home Mosaic | Local cancel |
| FX Canvas | Mosaic play/pause/resume | Existing graph edit | Suspend DSP and home Mosaic | Local cancel/return |
| Routing matrix | Mosaic play/pause/resume | No transport action | Suspend DSP and home Mosaic | Close/cancel |
| TrackSister | Native tracker command | Native tracker edit | Native tracker edit | Native navigation |
| Text field or modal editor | Editor-owned | Editor-owned | Editor-owned | Editor-owned |

The explicit performance Control Center remains the multi-player transport. On-screen Mosaic Stop retains its local stop and double-click home. Space or Control Center Play resumes a panicked DSP engine.

Native main-window close and the EXIT toolbar button between EXPORT and CDP share the existing exit confirmation. Auxiliary window close does not request application exit. Closing an edited Mosaic card first preserves its update/create/cancel workflow.

Regression cases are added to the existing Mosaic, FX/routing and Router controller tests. Native Windows/Linux compilation and live playback checks are required before merging.
