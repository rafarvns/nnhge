#!/usr/bin/env sh
# The 3DS package nnhge-<name>-3ds.zip (spec 034 FR-19): the 3ds-release build of the unpacked source archive (never
# the checkout) — every game of its nnh_games.txt as 3ds/nnhge/<game>.3dsx, the .cia of the games that declare one
# (audio, nnh-link) as cia/<game>.cia, README.txt and NOTICES.txt — after the Release checks on hello
# (check_release_strings.sh, check_no_3d_symbols.sh) and the command-line length of the build folder, default and dist.
#   scripts/release/build_3ds.sh --ref <ref> --out <dir> (--release | --preview | --snapshot)
# Needs the source archive and source.env of source_archive.sh in <out>, devkitPro (Windows: its MSYS2 through the
# archive's scripts/dkp.sh; Linux/the container: DEVKITPRO set) and a host C++ compiler (NNH_HOST_CXX or on PATH).
set -eu
. "$(dirname "$0")/common.sh"
release_parse_args "$@"

[ -f "$OUT/source.env" ] || die "no $OUT/source.env: run source_archive.sh first"
wanted="$NAME $COMMIT $URL"
. "$OUT/source.env"
[ "$NAME $COMMIT $URL" = "$wanted" ] || die "$OUT/source.env is for another ref or mode ($NAME $COMMIT)"
archive="$OUT/nnhge-$NAME-src.tar.gz"
[ "$(sha256_of "$archive")" = "$SHA256" ] || die "$archive does not have the SHA-256 of source.env"
for data in NOTICES-3ds.txt 3ds-README.txt.in; do
    [ -f "$RELEASE_DIR/data/$data" ] || die "no scripts/release/data/$data: the package needs it (T8.1)"
done

mkdir -p "$OUT/work/src"
tar -xzf "$archive" -C "$OUT/work/src"
src="$OUT/work/src/nnhge-$NAME"
build="$src/build/3ds-release"
jobs=${NNH_RELEASE_JOBS:+-j$NNH_RELEASE_JOBS}
(cd "$src" && sh scripts/dkp.sh cmake --preset 3ds-release > "$OUT/work/configure.log" 2>&1) ||
    { tail -n 30 "$OUT/work/configure.log" >&2; die "the 3ds-release configure failed"; }
(cd "$src" && sh scripts/dkp.sh cmake --build --preset 3ds-release -- $jobs > "$OUT/work/build.log" 2>&1 &&
    sh scripts/dkp.sh cmake --build --preset 3ds-release --target dist -- $jobs >> "$OUT/work/build.log" 2>&1) ||
    { grep -E "error|FAILED" "$OUT/work/build.log" | head -n 20 >&2; die "the 3ds-release build failed"; }
warnings=$(grep -c "warning:" "$OUT/work/build.log" || true)
[ "$warnings" = 0 ] || die "the 3ds-release build has $warnings warnings (see the build log with --keep-work)"

sh "$src/scripts/check_release_strings.sh" "$build/examples/hello/hello.3dsx"
sh "$src/scripts/check_no_3d_symbols.sh" "$build/examples/hello/hello.elf"
sh "$src/scripts/check_command_length.sh" "$build"
sh "$src/scripts/check_command_length.sh" "$build" 16383 dist

package="$OUT/work/pkg"
mkdir -p "$package/3ds/nnhge" "$package/cia"
games=$(cut -d'|' -f1 "$build/nnh_games.txt")
[ -n "$games" ] || die "no games in $build/nnh_games.txt"
for game in $games; do
    [ -f "$build/dist/$game/$game.3dsx" ] || die "no dist/$game/$game.3dsx"
    cp "$build/dist/$game/$game.3dsx" "$package/3ds/nnhge/"
    [ ! -f "$build/dist/$game/$game.cia" ] || cp "$build/dist/$game/$game.cia" "$package/cia/"
done
for cia in audio nnh-link; do
    [ -f "$package/cia/$cia.cia" ] || die "no $cia.cia (spec 034 FR-19, Q10)"
done
docs="https://github.com/$REPO/blob/$TAG/docs"
sed -e "s|@NAME@|$NAME|g" -e "s|@DOCS@|$docs|g" "$RELEASE_DIR/data/3ds-README.txt.in" > "$package/README.txt"
cp "$RELEASE_DIR/data/NOTICES-3ds.txt" "$package/NOTICES.txt"
zip="nnhge-$NAME-3ds.zip"
(cd "$package" && cmake -E tar cf "$OUT/$zip" --format=zip 3ds cia README.txt NOTICES.txt)
sh "$RELEASE_DIR/tool_versions.sh" 3ds "$OUT" cmake ninja devkitarm libctru citro2d citro3d
release_cleanup
echo "build_3ds: $zip ($(wc -c < "$OUT/$zip" | tr -d ' ') bytes, $(echo $games | wc -w | tr -d ' ') games)"
