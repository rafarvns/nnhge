#!/usr/bin/env sh
# The versions of the tools a release part was made with (spec 034 FR-22), for the release notes: appended to
# <out>/tools-<part>.txt, one "name: version" line per tool, the first line of its --version (or "not found").
#   scripts/release/tool_versions.sh <part> <out> <tool>...
# Tools: cmake ninja git gzip cxx (the C++ compiler in $CXX, else c++) devkitarm libctru citro2d citro3d (devkitPro's
# pacman database: $DEVKITPRO/../msys2/var/lib/pacman/local, /opt/devkitpro/pacman/var/lib/pacman/local or
# /var/lib/pacman/local, the folders `nnh doctor` reads) sdl3 (cmake/nnh_sdl3_pin.cmake). Reads only; writes the file.
set -eu
part=$1
out=$2
shift 2
root=$(cd "$(dirname "$0")/../.." && pwd)
file="$out/tools-$part.txt"

first_line() { "$@" 2>&1 | head -n 1 | tr -d '\r'; }

pacman_version() { # the package folder's version: libctru-2.4.1-1 -> 2.4.1-1
    for db in "${DEVKITPRO:-/opt/devkitpro}/../msys2/var/lib/pacman/local" /c/devkitPro/msys2/var/lib/pacman/local \
        /opt/devkitpro/pacman/var/lib/pacman/local /var/lib/pacman/local; do
        [ -d "$db" ] || continue
        found=$(ls "$db" 2>/dev/null | grep -E "^(3ds-)?$1-[0-9]" | head -n 1 || true)
        if [ -n "$found" ]; then
            printf '%s\n' "$found" | sed -E "s/^(3ds-)?$1-//"
            return
        fi
    done
    echo "not found"
}

devkitarm_gcc() {
    for gcc in "${DEVKITARM:-}/bin/arm-none-eabi-gcc" /opt/devkitpro/devkitARM/bin/arm-none-eabi-gcc \
        /c/devkitPro/devkitARM/bin/arm-none-eabi-gcc; do
        if [ -x "$gcc" ] || [ -x "$gcc.exe" ]; then
            first_line "$gcc" --version
            return
        fi
    done
    echo "not found"
}

for tool in "$@"; do
    case "$tool" in
    cmake | ninja | git | gzip)
        if command -v "$tool" > /dev/null 2>&1; then line=$(first_line "$tool" --version); else line="not found"; fi ;;
    cxx) line=$(first_line "${CXX:-c++}" --version || echo "not found") ;;
    devkitarm) line=$(devkitarm_gcc) ;;
    libctru | citro2d | citro3d) line=$(pacman_version "$tool") ;;
    sdl3) line=$(sed -n 's/^set(NNH_SDL3_VERSION "\{0,1\}\([0-9.]*\).*/\1/p' "$root/cmake/nnh_sdl3_pin.cmake" | head -n 1) ;;
    *) line="unknown tool" ;;
    esac
    printf '%s: %s\n' "$tool" "$line" >> "$file"
done
