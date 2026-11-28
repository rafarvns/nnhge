#!/usr/bin/env sh
# A local run of the whole release (spec 034 FR-22, T6.11): the scripts in the workflow's order on this machine —
# Windows (the Windows nnh, 3DS through devkitPro's MSYS2) or Linux / the build VM (the Linux nnh, 3DS with DEVKITPRO).
#   scripts/release/make_all.sh --ref <ref> --out <dir> (--release | --preview | --snapshot) [--only source,nnh,3ds,docs,sums,notes]
#       [--cxx <c++>] [--cc <c>] [--sdl3-source <dir>] [--glibc report|<max>] [--issue <URL>] [--keep-work]
# Parts: source (the archive), nnh (this host's prebuilt nnh), 3ds (the 3DS package; skipped without devkitPro), docs,
# sums (SHA256SUMS, then the pin of every nnh built here checked against the archive's line), notes (notes.md).
# Writes only below <out>; never tags, pushes, uploads or publishes.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
only="source,nnh,3ds,docs,sums,notes"
common="" passthrough="" out="" ref="" mode="" issue=""
while [ $# -gt 0 ]; do
    case "$1" in
    --only) only=$2; shift 2 ;;
    --issue) issue=$2; shift 2 ;;
    --cxx | --cc | --sdl3-source | --glibc) passthrough="$passthrough $1 $2"; shift 2 ;;
    --out) out=$2; common="$common $1 $2"; shift 2 ;;
    --ref) ref=$2; common="$common $1 $2"; shift 2 ;;
    --repo) common="$common $1 $2"; shift 2 ;;
    --release | --preview | --snapshot) mode=${1#--}; common="$common $1"; shift ;;
    --keep-work) common="$common $1"; shift ;;
    *) echo "make_all: unknown option $1" >&2; exit 2 ;;
    esac
done
[ -n "$out" ] && [ -n "$ref" ] && [ -n "$mode" ] || { echo "make_all: --ref, --out and a mode are required" >&2; exit 2; }
wants() { case ",$only," in *",$1,"*) return 0 ;; *) return 1 ;; esac; }
step() {
    name=$1
    shift
    start=$(date +%s)
    echo "make_all: $name ..."
    "$@"
    echo "make_all: $name done in $(($(date +%s) - start)) s"
}

# shellcheck disable=SC2086 # the option lists are word lists on purpose (no spaces in their values)
wants source && step source sh "$here/source_archive.sh" $common
# shellcheck disable=SC2086
wants nnh && step nnh sh "$here/build_nnh.sh" $common $passthrough
if wants 3ds; then
    if [ -d "${DEVKITPRO:-/nonexistent}" ] || [ -d /c/devkitPro ] || [ -d /opt/devkitpro ]; then
        # shellcheck disable=SC2086
        step 3ds sh "$here/build_3ds.sh" $common
    else
        echo "make_all: 3ds skipped (no devkitPro on this machine)"
    fi
fi
# shellcheck disable=SC2086
wants docs && step docs sh "$here/docs_snapshot.sh" $common
out=$(cd "$out" && pwd)
. "$out/source.env"
if wants sums; then
    step sums sh "$here/checksums.sh" "$out"
    archive_line=$(grep "  nnhge-$NAME-src.tar.gz\$" "$out/SHA256SUMS" | cut -d' ' -f1)
    for pin in "$out"/pin-*.txt; do
        [ -f "$pin" ] || continue
        [ "$(cat "$pin")" = "$URL $archive_line" ] ||
            { echo "make_all: $(basename "$pin") ($(cat "$pin")) is not the archive's SHA256SUMS line ($archive_line)" >&2; exit 1; }
        echo "make_all: $(basename "$pin") pins the archive's SHA256SUMS line"
    done
fi
if wants notes; then
    root=$(cd "$here/../.." && pwd)
    git -C "$root" show "$COMMIT:CHANGELOG.md" > "$out/changelog-at-ref.md"
    step notes python -I "$here/release_notes.py" --version "$VERSION" --name "$NAME" --mode "$mode" --changelog "$out/changelog-at-ref.md" \
        --url "$URL" --sha256 "$SHA256" --tools "$out" --issue "$issue" --out "$out/notes.md"
    rm -f "$out/changelog-at-ref.md"
fi
echo "make_all: $mode of $ref in $out:"
ls -l "$out" | grep -v '^total'
