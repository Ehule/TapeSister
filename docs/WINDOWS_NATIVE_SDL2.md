# Windows native SDL2 pin

The last known-good Windows release job for PR 242 installed native SDL2 2.32.10-1. In PR 243 both Windows jobs instead installed sdl2-compat 2.32.74-5 plus SDL3 3.4.20 through the unversioned MSYS2 SDL2 package request. Both Windows applications compiled, but ASIO disconnect and wheel event tests failed; the release job also failed an audio reconfiguration test. Linux passed. The dependency substitution is the leading explanation, not yet a confirmed fix.

Both Windows workflows now fetch the exact official archived native UCRT64 SDL2 package, verify its detached signature using the MSYS2 keyring, install it and assert the actual package name/version before configuring. No test has been skipped or relaxed. The native release job additionally runs the Hostile Recall sender regression tests. The package remains pinned until a tested SDL migration or a deliberate update.

The original failed Windows runs were 46213235402 and 46213235436; the previous successful native release run was 46072220382. Re-run the unchanged assertions under the pinned native runtime to confirm the diagnosis.

## Follow-up: runner permissions

Run 46215662049 downloaded both the exact SDL2 package and its signature, but the separate `pacman-key --verify` command failed its keyring permissions check before configuring CMake. The Linux baseline passed again. Use pacman's own signature verification when installing the downloaded package, with an isolated configuration that requires a trusted signature for local package files. Do not disable signature verification or modify the global keyring. Changes to the dependency installer now explicitly trigger the native release workflow; previously an installer-only update could run the baseline without packaging.

## Build environment stabilization

The follow-up baseline run 46217545341 successfully installed the authenticated native SDL2 package and configured CMake. The native release workflow itself also contained a malformed step from an earlier edit. Restore it from the last working main revision and add the checks using literal edits, preserving every existing regression and packaging step.

- Windows baseline and release target Windows Server 2025 rather than the moving windows-latest label. Linux baseline targets Ubuntu 24.04; portable Linux releases retain Ubuntu 22.04 for ABI compatibility.
- Checkout and MSYS2 setup use the exact action revisions from the successful PR 242 release. The upload/download actions were already pinned.
- Both Windows workflows and the local build helper verify the native SDL2 package, compile and execute a header/runtime version probe, reject SDL3 imports, and compare the built DLL byte-for-byte with the authenticated installed DLL. Windows releases include BUILD-ENVIRONMENT.txt recording the source revision, compiler, CMake, Ninja, DLL hash and installed package list.
- Linux dependency versions are logged in both workflows. System packages other than the critical Windows SDL2 runtime still receive upstream updates: the builds are better controlled and auditable, not fully hermetic or bit-for-bit reproducible. Do not freeze a complete untested toolchain.
- Keep regression gates and exact archive/extraction checks. Baseline runs already in progress are not intentionally canceled by the newest queued revision. Do not use a failed artifact for performance.

Local Windows builds: from an UCRT64 terminal with the ordinary build tools installed, run `bash .github/install-native-sdl2.sh` to install the supported native SDL2 version, then `bash build.sh`. The check itself does not change the installed packages.
