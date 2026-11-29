# Windows native SDL2 pin

The last known-good Windows release job for PR 242 installed native SDL2 2.32.10-1. In PR 243 both Windows jobs instead installed sdl2-compat 2.32.74-5 plus SDL3 3.4.20 through the unversioned MSYS2 SDL2 package request. Both Windows applications compiled, but ASIO disconnect and wheel event tests failed; the release job also failed an audio reconfiguration test. Linux passed. The dependency substitution is the leading explanation, not yet a confirmed fix.

Both Windows workflows now fetch the exact official archived native UCRT64 SDL2 package, verify its detached signature using the MSYS2 keyring, install it and assert the actual package name/version before configuring. No test has been skipped or relaxed. The native release job additionally runs the Hostile Recall sender regression tests. The package remains pinned until a tested SDL migration or a deliberate update.

The original failed Windows runs were 46213235402 and 46213235436; the previous successful native release run was 46072220382. Re-run the unchanged assertions under the pinned native runtime to confirm the diagnosis.

## Follow-up: runner permissions

Run 46215662049 downloaded both the exact SDL2 package and its signature, but the separate `pacman-key --verify` command failed its keyring permissions check before configuring CMake. The Linux baseline passed again. Use pacman's own signature verification when installing the downloaded package, with an isolated configuration that requires a trusted signature for local package files. Do not disable signature verification or modify the global keyring. Changes to the dependency installer now explicitly trigger the native release workflow; previously an installer-only update could run the baseline without packaging.
