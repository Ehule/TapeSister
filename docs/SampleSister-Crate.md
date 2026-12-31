# SampleSister Crate receiver

A compatible TapeSister process advertises a local destination under SDL_GetPrefPath("SampleSister", "Bridge"). The per-user directory and a short-lived process identifier keep the bridge local. This is a same-user desktop interface, with no network listener or cross-user authentication. A local user who can write to that directory can submit samples.

Start an ordinary project window to receive. SAMPLESISTER_PREVIEW excludes a source viewer. SAMPLESISTER_LAUNCH holds the sender's one-time launch marker and suppresses a welcome sample when the player is opened for a new crate.

The discovery file has a 24-hex basename and a .ready extension. It records SSCRATE1, project generation, PID, launch marker or a dash, and a one-line project display name. A new project registry or path advances the generation. The sender ignores old heartbeats and checks the generation again before sending.

The sender reserves the same basename with suffix .in, stages checked 0000.wav onward, then atomically renames its manifest to request. The UTF-8 manifest begins with SSCRATE1 followed by the generation number, number of sounds and a Unix expiry in seconds, separated by spaces. Each following line is a display label. No path, slot or command is accepted. The player claims the request by renaming it to working. An unclaimed request may be withdrawn. The sender never retries an uncertain delivery automatically.

The control thread snapshots empty unlocked Sample slots. The existing folder worker stages sounds in order and stops on any error. Page and slot state are checked before publishing the prepared batch under the audio lock. The decoder preserves the existing audio import semantics. The player writes reply atomically with either ERR and a message, or OK followed by a one-based page, one-based tile and project-local tile ID per line. The sender removes acknowledged temporary files. The player leaves saving and playback to the musician.

Run the normal sample folder tests. On a Linux build, use the smoke test with an absolute path to a portable player.

    python3 tests/test_samplesister_crate.py /path/to/tapesister
