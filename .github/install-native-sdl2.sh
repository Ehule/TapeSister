#!/usr/bin/env bash
# The native Windows build and regression tests rely on SDL2 semantics.
# MSYS2's unversioned SDL2 package can now resolve to sdl2-compat (SDL3).
# Keep the last known-good native release until a separately tested migration.
set -euo pipefail
if [[ "$MSYSTEM" != UCRT64 ]]; then
    echo "This installer is for UCRT64 only." >&2
    exit 1
fi
name=mingw-w64-ucrt-x86_64-SDL2
version=2.32.10-1
compat=mingw-w64-ucrt-x86_64-sdl2-compat
package="$name-$version-any.pkg.tar.zst"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
base=https://repo.msys2.org/mingw/ucrt64
curl --fail --location --retry 3 "$base/$package" -o "$tmp/$package"
curl --fail --location --retry 3 "$base/$package.sig" -o "$tmp/$package.sig"
# Let pacman itself authenticate the adjacent detached signature, using its
# existing trusted keyring. The separate pacman-key command checks keyring
# ownership and fails on the hosted Windows runner even after pacman -S works.
# Require signatures for local files, overriding the ordinary Optional policy
# in a temporary copy of pacman.conf; do not modify global trust settings.
awk '
    /^[[:space:]#]*LocalFileSigLevel[[:space:]]*=/ { next }
    { print }
    /^[[:space:]]*\[options\][[:space:]]*$/ {
        print "LocalFileSigLevel = Required TrustedOnly"
    }
' /etc/pacman.conf > "$tmp/pacman.conf"
grep -Fx 'LocalFileSigLevel = Required TrustedOnly' "$tmp/pacman.conf"
if pacman -Q "$compat" >/dev/null 2>&1; then
    pacman -R --noconfirm "$compat"
fi
pacman --config "$tmp/pacman.conf" -U --noconfirm "$tmp/$package"
installed=$(pacman -Q "$name")
printf '%s\n' "$installed"
if [[ "$installed" != "$name $version" ]] || pacman -Q "$compat" >/dev/null 2>&1; then
    echo "Expected native SDL2 $version, without SDL2-compat." >&2
    exit 1
fi
