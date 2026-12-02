#!/usr/bin/env bash
# Fail before an expensive build if the installed headers or actual runtime
# differ from the supported native SDL2 release. Recheck the copied DLL after
# the build and record provenance inside the existing Windows package.
set -euo pipefail
if [[ "$MSYSTEM" != UCRT64 ]]; then
    echo "TapeSister Windows builds require MSYS2 UCRT64." >&2
    exit 1
fi
name=mingw-w64-ucrt-x86_64-SDL2
version=2.32.10-1
prefix=/ucrt64
installed=$(pacman -Q "$name" 2>/dev/null || true)
if [[ "$installed" != "$name $version" ]] ||
   pacman -Q mingw-w64-ucrt-x86_64-sdl2-compat >/dev/null 2>&1; then
    echo "Expected native SDL2 $version, not SDL2-compat. Run bash .github/install-native-sdl2.sh." >&2
    exit 1
fi
dll="$prefix/bin/SDL2.dll"
test -f "$dll"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/check.c" <<'C'
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
int main(void) {
    SDL_version compiled, runtime;
    SDL_VERSION(&compiled);
    SDL_GetVersion(&runtime);
    printf("SDL headers: %u.%u.%u; runtime: %u.%u.%u\n",
           (unsigned)compiled.major, (unsigned)compiled.minor, (unsigned)compiled.patch,
           (unsigned)runtime.major, (unsigned)runtime.minor, (unsigned)runtime.patch);
    return !(compiled.major==2 && compiled.minor==32 && compiled.patch==10 &&
             runtime.major==2 && runtime.minor==32 && runtime.patch==10);
}
C
gcc -I"$prefix/include/SDL2" "$tmp/check.c" -L"$prefix/lib" -lSDL2 -o "$tmp/check.exe"
cp "$dll" "$tmp/SDL2.dll"
"$tmp/check.exe"
objdump -p "$dll" > "$tmp/imports.txt"
if grep -qiE 'DLL Name: SDL3[.]dll' "$tmp/imports.txt"; then
    echo "Unexpected SDL3 dependency in native SDL2 runtime." >&2
    exit 1
fi
if [[ $# -gt 0 ]]; then
    build_dir=$1
    test -f "$build_dir/SDL2.dll"
    cmp "$dll" "$build_dir/SDL2.dll"
    {
        printf 'TapeSister build environment\n'
        printf 'Source revision: '; git rev-parse HEAD 2>/dev/null || echo unknown
        printf 'Runner OS: %s / image %s\n' "${RUNNER_OS:-local}" "${ImageVersion:-unknown}"
        "$tmp/check.exe"
        printf '\nCompiler:\n'; gcc --version
        printf '\nCMake:\n'; cmake --version
        printf '\nNinja:\n'; ninja --version
        printf '\nSDL2 DLL SHA-256:\n'; sha256sum "$build_dir/SDL2.dll"
        printf '\nInstalled MSYS2 packages:\n'; pacman -Q
    } > "$build_dir/BUILD-ENVIRONMENT.txt"
    cat "$build_dir/BUILD-ENVIRONMENT.txt"
fi
