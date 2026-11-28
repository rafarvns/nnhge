#!/usr/bin/env sh
# SHA256SUMS of a release folder (spec 034 FR-21, AC-6): one line per asset of FR-15 found in the folder, in the format
# `sha256sum -c` reads (hash, two spaces, name), sorted by name; then `sha256sum -c` in the folder. Other files
# (notes.md, tools-*.txt, *.sha256, source.env) are not assets and are left out.
#   scripts/release/checksums.sh <folder>
set -eu
dir=${1:?usage: checksums.sh <folder>}
cd "$dir"
assets=$(ls | grep -E '^(nnhge-.+-src\.tar\.gz|nnh-.+-(windows-x64\.zip|linux-x64\.tar\.gz)|nnhge-.+-(3ds|docs)\.zip)$' |
    LC_ALL=C sort || true)
[ -n "$assets" ] || { echo "checksums: no release asset in $dir" >&2; exit 1; }
: > SHA256SUMS
for name in $assets; do
    if command -v sha256sum > /dev/null 2>&1; then sha=$(sha256sum "$name" | cut -d' ' -f1); else sha=$(shasum -a 256 "$name" | cut -d' ' -f1); fi
    printf '%s  %s\n' "$sha" "$name" >> SHA256SUMS
done
if command -v sha256sum > /dev/null 2>&1; then sha256sum -c SHA256SUMS; else shasum -a 256 -c SHA256SUMS; fi
echo "checksums: $(wc -l < SHA256SUMS | tr -d ' ') assets in SHA256SUMS"
