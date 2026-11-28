#!/usr/bin/env sh
# The prebuilt nnh of a release (spec 034 FR-17, FR-18): built from the unpacked source archive (never the checkout),
# with the archive's URL and SHA-256 as its pin, the C++ runtime linked statically; its unit tests run, the pin read
# back through `nnh new`, the binary's dependencies checked; packed as nnh-<name>-windows-x64.zip or
# nnh-<name>-linux-x64.tar.gz (nnh, LICENSE, NOTICES.txt, README.txt).
#   scripts/release/build_nnh.sh --ref <ref> --out <dir> (--release | --preview | --snapshot)
#       [--cxx <c++ compiler>] [--cc <c compiler>] [--sdl3-source <SDL3 download>] [--glibc report|<max>]
# Needs <out>/nnhge-<name>-src.tar.gz and <out>/source.env from source_archive.sh (same ref, mode and out). Writes
# only below <out>; the build happens in <out>/work (removed at the end unless --keep-work).
set -eu
. "$(dirname "$0")/common.sh"
release_parse_args "$@"
cxx=$(extra_arg --cxx "")
cc=$(extra_arg --cc "")
sdl3=$(extra_arg --sdl3-source "")
glibc=$(extra_arg --glibc 2.35)

[ -f "$OUT/source.env" ] || die "no $OUT/source.env: run source_archive.sh first"
wanted="$NAME $COMMIT $URL"
. "$OUT/source.env"
[ "$NAME $COMMIT $URL" = "$wanted" ] || die "$OUT/source.env is for another ref or mode ($NAME $COMMIT)"
archive="$OUT/nnhge-$NAME-src.tar.gz"
[ -f "$archive" ] || die "no $archive"
[ "$(sha256_of "$archive")" = "$SHA256" ] || die "$archive does not have the SHA-256 of source.env ($SHA256)"
for data in NOTICES-nnh.txt nnh-README.txt.in; do
    [ -f "$RELEASE_DIR/data/$data" ] || die "no scripts/release/data/$data: the package needs it (T8.1)"
done

case "$(uname -s)" in
MINGW* | MSYS* | CYGWIN*) os=windows exe=.exe ;;
Darwin) os=macos exe= ;;
*) os=linux exe= ;;
esac

src="$OUT/work/src"
build="$OUT/work/build"
mkdir -p "$src"
tar -xzf "$archive" -C "$src"
src="$src/nnhge-$NAME"
if grep -rqF "$SHA256" "$src"; then die "the unpacked archive contains its own SHA-256"; fi

set -- -S "$(native_path "$src")" -B "$(native_path "$build")" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DNNH_BUILD_EXAMPLES=OFF -DNNH_BUILD_APPS=OFF -DNNH_BUILD_TESTS=ON -DNNH_BUILD_TOOLS=ON -DNNH_CCACHE= \
    -DNNH_TOOL_STATIC_RUNTIME=ON "-DNNH_RELEASE_ENGINE_URL=$URL" "-DNNH_RELEASE_ENGINE_SHA256=$SHA256"
[ -z "$cxx" ] || set -- "$@" "-DCMAKE_CXX_COMPILER=$cxx"
[ -z "$cc" ] || set -- "$@" "-DCMAKE_C_COMPILER=$cc"
[ -z "$sdl3" ] || set -- "$@" "-DFETCHCONTENT_SOURCE_DIR_NNH_SDL3_PREBUILT=$sdl3" "-DFETCHCONTENT_SOURCE_DIR_NNH_SDL3=$sdl3"
cmake "$@" > "$OUT/work/configure.log" 2>&1 || { tail -n 30 "$OUT/work/configure.log" >&2; die "configure failed"; }
cmake --build "$build" --target nnh nnh_tool_tests ${NNH_RELEASE_JOBS:+--parallel "$NNH_RELEASE_JOBS"} \
    > "$OUT/work/build.log" 2>&1 || { tail -n 30 "$OUT/work/build.log" >&2; die "the build failed"; }
nnh="$build/tools/nnh/nnh$exe"
(cd "$build/tools/nnh" && env -u NNHGE_ENGINE_DIR "./nnh_tool_tests$exe" > "$OUT/work/tests.log" 2>&1) ||
    { grep -E "FAIL" "$OUT/work/tests.log" | head -n 20 >&2; die "nnh_tool_tests failed"; }
tail -n 1 "$OUT/work/tests.log"
"$nnh" --version
sh "$RELEASE_DIR/check_pin.sh" "$nnh" "$URL" "$SHA256" "$OUT/work/pin"
if [ "$glibc" = report ]; then
    sh "$RELEASE_DIR/check_nnh_binary.sh" "$nnh" --report-glibc
else
    sh "$RELEASE_DIR/check_nnh_binary.sh" "$nnh" --max-glibc "$glibc"
fi

package="nnh-$NAME-$os-x64"
docs="https://github.com/$REPO/blob/$TAG/docs"
pkg="$OUT/work/pkg/$package"
mkdir -p "$pkg"
cp "$nnh" "$pkg/"
cp "$src/LICENSE" "$pkg/LICENSE"
cp "$RELEASE_DIR/data/NOTICES-nnh.txt" "$pkg/NOTICES.txt"
sed -e "s|@NAME@|$NAME|g" -e "s|@OS@|$os|g" -e "s|@DOCS@|$docs|g" -e "s|@TAG@|$TAG|g" -e "s|@REPO@|$REPO|g" \
    "$RELEASE_DIR/data/nnh-README.txt.in" > "$pkg/README.txt"
if [ "$os" = windows ]; then
    file="$package.zip"
    (cd "$OUT/work/pkg" && cmake -E tar cf "$OUT/$file" --format=zip "$package")
else
    file="$package.tar.gz"
    (cd "$OUT/work/pkg" && tar --owner=0 --group=0 --numeric-owner -czf "$OUT/$file" "$package" 2> /dev/null ||
        tar -czf "$OUT/$file" "$package")
fi
printf '%s %s\n' "$URL" "$SHA256" > "$OUT/pin-$os.txt"
CXX=${cxx:-c++} sh "$RELEASE_DIR/tool_versions.sh" "nnh-$os" "$OUT" cmake ninja cxx sdl3
release_cleanup
echo "build_nnh: $file ($(wc -c < "$OUT/$file" | tr -d ' ') bytes), pin $URL"
