# Shared code of the release scripts (spec 034 FR-22, D57): sourced, never run. POSIX sh (Git Bash on Windows, the
# build VM, a GitHub runner, devkitPro's container).
#
# Every script takes --ref <tag|commit|branch>, --out <dir> and one mode, writes only below <out> (its temporary files
# in <out>/work/, removed at the end unless --keep-work) and never tags, pushes, uploads or publishes:
#   --release   the real release: a clean tree, the ref is an annotated tag passing check_tag.sh; names X.Y.Z[-rc.N]
#   --preview   a dry run of a candidate before its tag: a clean tree, the header's label "" or rc.N, no tag vV yet (or
#               one pointing at the ref); names from the header
#   --snapshot  local tests of the tooling: no checks; names g<12 hex digits of the commit>; the pin URL is file://
# Variables after release_parse_args: REF COMMIT OUT MODE REPO NAME (the version or g<commit>) VERSION (the header's)
# TAG (vVERSION) URL (where the source archive will be downloaded from) ROOT (the repository). Tested by
# scripts/release/tests/test_scripts.sh.

RELEASE_DIR=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$RELEASE_DIR/../.." && pwd)
VERSION_HEADER=engine/core/include/nnh/version.hpp
export NNH_RELEASE_MAIN="${NNH_RELEASE_MAIN:-origin/main}" # where a release tag must be (check_tag.sh)

die() {
    echo "$(basename "$0"): $*" >&2
    exit 1
}

# The version (string) of <nnh/version.hpp> at a commit, through the engine's own parser (`git show`: no file written).
version_at() {
    cmake -DREPO="$ROOT" -DREF="$1" -P "$RELEASE_DIR/print_version.cmake" || die "no valid $VERSION_HEADER at $1"
}

# The working tree has no change to a tracked file and no untracked file (ignored files, build/, don't count).
require_clean_tree() {
    if [ -n "$(git -C "$ROOT" status --porcelain --untracked-files=normal)" ]; then
        die "the working tree is not clean (commit or stash first; --snapshot skips this check)"
    fi
}

# Absolute path in the form CMake and file:// URLs want (E:/x on Windows, /x elsewhere).
native_path() {
    if command -v cygpath > /dev/null 2>&1; then cygpath -m "$1"; else printf '%s\n' "$1"; fi
}

release_usage() {
    echo "usage: $(basename "$0") --ref <tag|commit> --out <dir> (--release | --preview | --snapshot) [--repo owner/name] $*" >&2
    exit 2
}

# Parses the common options; the script's own (--name value) are left in EXTRA_ARGS for it, one per line.
release_parse_args() {
    REF="" OUT="" MODE="" REPO="rafarvns/nnhge" EXTRA_ARGS="" KEEP_WORK=0
    while [ $# -gt 0 ]; do
        case "$1" in
        --ref) REF=$2; shift 2 ;;
        --out) OUT=$2; shift 2 ;;
        --repo) REPO=$2; shift 2 ;;
        --release | --preview | --snapshot) MODE=${1#--}; shift ;;
        --keep-work) KEEP_WORK=1; shift ;;
        --*) EXTRA_ARGS="$EXTRA_ARGS$1
$2
"; shift 2 ;;
        *) release_usage ;;
        esac
    done
    [ -n "$REF" ] && [ -n "$OUT" ] && [ -n "$MODE" ] || release_usage
    mkdir -p "$OUT/work"
    OUT=$(cd "$OUT" && pwd)
    COMMIT=$(git -C "$ROOT" rev-parse --verify --quiet "$REF^{commit}") || die "no commit $REF"
    VERSION=$(version_at "$COMMIT")
    case "$MODE" in
    release)
        require_clean_tree
        sh "$RELEASE_DIR/check_tag.sh" "$REF" > /dev/null || die "$REF is not a release tag (check_tag.sh $REF)"
        NAME=$VERSION
        ;;
    preview)
        require_clean_tree
        case "$VERSION" in
        *-dev) die "the header says $VERSION: a preview needs a release or candidate version (set_version.cmake)" ;;
        esac
        if tagged=$(git -C "$ROOT" rev-parse --verify --quiet "refs/tags/v$VERSION^{commit}"); then
            [ "$tagged" = "$COMMIT" ] || die "the tag v$VERSION exists on another commit"
        fi
        NAME=$VERSION
        ;;
    snapshot) NAME=g$(printf '%s' "$COMMIT" | cut -c1-12) ;;
    esac
    TAG=v$VERSION
    if [ "$MODE" = snapshot ]; then
        URL="file://$(native_path "$OUT")/nnhge-$NAME-src.tar.gz"
    else
        URL="https://github.com/$REPO/releases/download/$TAG/nnhge-$NAME-src.tar.gz"
    fi
}

# The value of one of the script's own options (--name), or $2 when it wasn't given.
extra_arg() {
    printf '%s' "$EXTRA_ARGS" | awk -v want="$1" -v fallback="$2" '
        prev == want { print; found = 1; exit } { prev = $0 } END { if (!found) print fallback }'
}

# Removes <out>/work unless --keep-work. On Windows a file just built can stay locked for a moment (the indexer, an
# antivirus scan, a build process still exiting): a few tries, then a warning, never a failure (the folder is inside
# <out> either way).
release_cleanup() {
    [ "$KEEP_WORK" = 1 ] && return 0
    for attempt in 1 2 3 4 5; do
        rm -rf "$OUT/work" 2> /dev/null && return 0
        sleep 3
    done
    echo "$(basename "$0"): could not remove $OUT/work yet (a file is in use): remove it later" >&2
}

# SHA-256 of a file (sha256sum, or shasum on macOS).
sha256_of() {
    if command -v sha256sum > /dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi
}
