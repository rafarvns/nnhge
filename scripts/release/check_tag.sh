#!/usr/bin/env sh
# A release tag is right (spec 034 FR-6): it exists, it is annotated, its commit is on main, and "v" + the version of
# <nnh/version.hpp> at that commit equals it. Reads only (git, the engine's parser through cmake -P); writes nothing.
#   scripts/release/check_tag.sh <tag> [<main ref>]     (main ref: $NNH_RELEASE_MAIN, else origin/main)
# Prints "check_tag: <tag> ok" and exits 0, or names the first rule broken and exits 1.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
tag=${1:?usage: check_tag.sh <tag> [<main ref>]}
tag=${tag#refs/tags/} # the full form too (the release workflow passes refs/tags/vX.Y.Z)
main=${2:-${NNH_RELEASE_MAIN:-origin/main}}
fail() {
    echo "check_tag: $tag: $*" >&2
    exit 1
}

git -C "$root" rev-parse --verify --quiet "refs/tags/$tag" > /dev/null || fail "no such tag"
[ "$(git -C "$root" cat-file -t "refs/tags/$tag")" = tag ] || fail "a lightweight tag: release tags are annotated"
commit=$(git -C "$root" rev-parse "refs/tags/$tag^{commit}")
git -C "$root" rev-parse --verify --quiet "$main^{commit}" > /dev/null || fail "no $main to check against (fetch it)"
git -C "$root" merge-base --is-ancestor "$commit" "$main" || fail "its commit is not on $main"
version=$(cmake -DREPO="$root" -DREF="$commit" -P "$here/print_version.cmake") || fail "no valid version header at its commit"
[ "v$version" = "$tag" ] || fail "its commit's <nnh/version.hpp> says $version (expected the tag v$version)"
echo "check_tag: $tag ok"
