#!/usr/bin/env sh
# ctest release_scripts (spec 034 T6.1-T6.3, T6.12; AC-6, FR-5, FR-6, FR-16, FR-21, FR-22, FR-25): the release scripts
# on a scratch git repository (fixed author and dates, local tags only, no remote) holding a copy of them, a version
# header and a few files. Prints "release_scripts: PASS" or each failed check and "release_scripts: FAIL".
#   scripts/release/tests/test_scripts.sh <scratch dir>
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
work=${1:?usage: test_scripts.sh <scratch dir>}
rm -rf "$work"
mkdir -p "$work"
work=$(cd "$work" && pwd)
repo="$work/repo"
failures=0
fail() {
    echo "release_scripts: $*"
    failures=$((failures + 1))
}
expect_ok() { # what, command...
    what=$1
    shift
    "$@" > "$work/last.log" 2>&1 || fail "$what: exit $? ($(tr '\n' ' ' < "$work/last.log" | cut -c1-300))"
}
expect_fail() { # what, pattern of the message, command...
    what=$1
    pattern=$2
    shift 2
    if "$@" > "$work/last.log" 2>&1; then
        fail "$what: succeeded"
    elif ! grep -qE "$pattern" "$work/last.log"; then
        fail "$what: no \"$pattern\" in: $(tr '\n' ' ' < "$work/last.log" | cut -c1-300)"
    fi
}

# The names in a zip (unzip, else Python: the build VM has no unzip).
zip_list() {
    if command -v unzip > /dev/null 2>&1; then
        unzip -Z1 "$1"
    else
        "$(command -v python3 || command -v python)" -c \
            'import sys, zipfile; [print(n) for n in zipfile.ZipFile(sys.argv[1]).namelist()]' "$1"
    fi
}

# --- the scratch repository ------------------------------------------------------------------------------------------
export GIT_AUTHOR_NAME="NNHGE test" GIT_AUTHOR_EMAIL="test@example.org" GIT_COMMITTER_NAME="NNHGE test"
export GIT_COMMITTER_EMAIL="test@example.org" GIT_AUTHOR_DATE="2026-01-02T03:04:05Z" GIT_COMMITTER_DATE="2026-01-02T03:04:05Z"
export NNH_RELEASE_MAIN=main
mkdir -p "$repo/scripts/release" "$repo/cmake" "$repo/engine/core/include/nnh" "$repo/docs/api"
cp "$root"/scripts/release/*.sh "$root"/scripts/release/*.cmake "$repo/scripts/release/"
cp "$root/cmake/nnh_version_read.cmake" "$repo/cmake/"
cp "$root/engine/core/include/nnh/version.hpp" "$repo/engine/core/include/nnh/"
cmake -DVERSION=1.2.3 -DHEADER="$repo/engine/core/include/nnh/version.hpp" -P "$root/scripts/release/set_version.cmake" > /dev/null
printf '* text=auto eol=lf\ncrlf.txt -text\n' > "$repo/.gitattributes"
printf 'kept\r\nas committed\r\n' > "$repo/crlf.txt"
printf '# Read me\n' > "$repo/README.md"
printf '# Changelog\n' > "$repo/CHANGELOG.md"
printf '# Contributing\n' > "$repo/CONTRIBUTING.md"
printf 'zlib\n' > "$repo/LICENSE"
printf '# API\n' > "$repo/docs/api/a.md"
printf 'not shipped\n' > "$repo/docs/notes.txt"
git -C "$repo" init -q -b main
git -C "$repo" config core.autocrlf true # the archive must not depend on it
git -C "$repo" add -A
git -C "$repo" commit -q -m "first"
out="$work/out" # outside the repository: nothing may be written anywhere else
script() { _script=$1; shift; sh "$repo/scripts/release/$_script" "$@"; }

# --- versions (T6.1, FR-5) -------------------------------------------------------------------------------------------
header="$repo/engine/core/include/nnh/version.hpp"
cp "$header" "$work/header.before"
expect_fail "set_version 1.0" "is not MAJOR.MINOR.PATCH" cmake -DVERSION=1.0 -DHEADER="$header" -P "$repo/scripts/release/set_version.cmake"
expect_fail "set_version 1.0.0-rc.1000" "is not MAJOR" cmake -DVERSION=1.0.0-rc.1000 -DHEADER="$header" -P "$repo/scripts/release/set_version.cmake"
expect_fail "set_version 1.0.0-beta" "is not MAJOR" cmake -DVERSION=1.0.0-beta -DHEADER="$header" -P "$repo/scripts/release/set_version.cmake"
cmp -s "$header" "$work/header.before" || fail "a refused set_version changed the header"
expect_ok "set_version 1.2.3-rc.1" cmake -DVERSION=1.2.3-rc.1 -DHEADER="$header" -P "$repo/scripts/release/set_version.cmake"
changed=$(diff "$work/header.before" "$header" | grep -c '^>' || true)
[ "$changed" -le 5 ] || fail "set_version changed $changed lines (the five at most)"
[ "$(cmake -DHEADER="$header" -P "$repo/scripts/release/print_version.cmake")" = 1.2.3-rc.1 ] || fail "print_version after set_version"
cp "$work/header.before" "$header"

# --- tags (T6.1, FR-6) -----------------------------------------------------------------------------------------------
git -C "$repo" tag v1.2.3
expect_fail "a lightweight tag" "lightweight" script check_tag.sh v1.2.3
git -C "$repo" tag -d v1.2.3 > /dev/null
git -C "$repo" tag -a v1.2.4 -m "wrong version"
expect_fail "a tag on a commit with another version" "says 1.2.3" script check_tag.sh v1.2.4
git -C "$repo" tag -a v1.2.3 -m "NNHGE 1.2.3"
expect_ok "the right annotated tag" script check_tag.sh v1.2.3
git -C "$repo" checkout -q -b side
printf 'side\n' > "$repo/side.txt"
git -C "$repo" add side.txt && git -C "$repo" commit -q -m side
git -C "$repo" tag -a side-tag -m side
expect_fail "a tag off main" "not on main" script check_tag.sh side-tag
git -C "$repo" checkout -q main

# --- modes (T6.1, FR-22) ---------------------------------------------------------------------------------------------
printf 'dirty\n' >> "$repo/README.md"
expect_fail "release mode on a dirty tree" "not clean" script source_archive.sh --ref v1.2.3 --out "$out/r" --release
expect_fail "preview mode on a dirty tree" "not clean" script source_archive.sh --ref main --out "$out/p" --preview
git -C "$repo" checkout -q -- README.md
printf 'stray\n' > "$repo/untracked.txt" # an untracked file (a download, a leftover) is not clean either
expect_fail "release mode with an untracked file" "not clean" script source_archive.sh --ref v1.2.3 --out "$out/r" --release
rm -f "$repo/untracked.txt"
expect_fail "release mode on a commit without its tag" "not a release tag" script source_archive.sh --ref side --out "$out/r" --release
cmake -DVERSION=1.3.0-dev -DHEADER="$header" -P "$repo/scripts/release/set_version.cmake" > /dev/null
git -C "$repo" commit -q -am "dev"
expect_fail "preview mode with a dev version" "needs a release or candidate" script source_archive.sh --ref main --out "$out/p" --preview
expect_ok "release mode on the tag" script source_archive.sh --ref v1.2.3 --out "$out/r" --release
[ -f "$out/r/nnhge-1.2.3-src.tar.gz" ] || fail "release names: no nnhge-1.2.3-src.tar.gz"
grep -q "^URL=https://github.com/rafarvns/nnhge/releases/download/v1.2.3/nnhge-1.2.3-src.tar.gz$" "$out/r/source.env" ||
    fail "release URL: $(grep URL "$out/r/source.env")"
# A branch with the tag's name, elsewhere: the workflow's full form refs/tags/vX.Y.Z names the tag's commit.
git -C "$repo" branch v1.2.3 side
expect_ok "release mode on refs/tags/<tag> beside a same-name branch" \
    script source_archive.sh --ref refs/tags/v1.2.3 --out "$out/rt" --release
grep -q "^COMMIT=$(git -C "$repo" rev-parse 'refs/tags/v1.2.3^{commit}')$" "$out/rt/source.env" ||
    fail "refs/tags/v1.2.3 archived another commit: $(grep COMMIT "$out/rt/source.env")"
cmp -s "$out/r/nnhge-1.2.3-src.tar.gz" "$out/rt/nnhge-1.2.3-src.tar.gz" || fail "refs/tags/v1.2.3 and v1.2.3 archives differ"
git -C "$repo" branch -D v1.2.3 > /dev/null

# --- the source archive (T6.2, FR-16) --------------------------------------------------------------------------------
expect_ok "snapshot 1" script source_archive.sh --ref v1.2.3 --out "$out/s1" --snapshot
expect_ok "snapshot 2" script source_archive.sh --ref v1.2.3 --out "$out/s2" --snapshot
name=g$(git -C "$repo" rev-parse v1.2.3^{commit} | cut -c1-12)
a1="$out/s1/nnhge-$name-src.tar.gz"
[ -f "$a1" ] || fail "snapshot names: no nnhge-$name-src.tar.gz"
cmp -s "$a1" "$out/s2/nnhge-$name-src.tar.gz" || fail "two snapshots of one commit differ"
# The gzip header holds no name and no time (flags and MTIME zero: gzip -n), so the bytes don't depend on the clock.
[ "$(od -An -tx1 -j3 -N5 "$a1" | tr -d ' \n')" = 0000000000 ] || fail "the gzip header has a name or a time: $(od -An -tx1 -N10 "$a1")"
tar -tzf "$a1" | grep -v '/$' | LC_ALL=C sort > "$work/archive.list"
git -C "$repo" ls-tree -r --name-only v1.2.3 | sed "s|^|nnhge-$name/|" | LC_ALL=C sort > "$work/tree.list"
cmp -s "$work/archive.list" "$work/tree.list" || fail "the archive's files are not the commit's tracked files"
grep -q '\.git/' "$work/archive.list" && fail "the archive holds .git"
mkdir -p "$work/unpacked" && tar -xzf "$a1" -C "$work/unpacked"
git -C "$repo" cat-file blob v1.2.3:crlf.txt > "$work/crlf.blob"
cmp -s "$work/unpacked/nnhge-$name/crlf.txt" "$work/crlf.blob" || fail "the -text file is not byte for byte the commit's"
grep -q "$(cut -d' ' -f1 "$a1.sha256")" -r "$work/unpacked" && fail "the archive contains its own hash"
grep -q "^URL=file://.*/nnhge-$name-src.tar.gz$" "$out/s1/source.env" || fail "snapshot URL: $(grep URL "$out/s1/source.env")"
[ -d "$out/s1/work" ] && fail "the work folder was left behind"

# --- checksums and the docs snapshot (T6.3, FR-20, FR-21) ------------------------------------------------------------
expect_ok "docs snapshot" script docs_snapshot.sh --ref v1.2.3 --out "$out/s1" --snapshot
zip_list "$out/s1/nnhge-$name-docs.zip" | grep -v '/$' | LC_ALL=C sort | tr '\n' ' ' > "$work/docs.list"
want="nnhge-$name-docs/CHANGELOG.md nnhge-$name-docs/CONTRIBUTING.md nnhge-$name-docs/LICENSE nnhge-$name-docs/README.md nnhge-$name-docs/docs/api/a.md nnhge-$name-docs/docs/notes.txt "
[ "$(cat "$work/docs.list")" = "$want" ] || fail "docs zip files: $(cat "$work/docs.list")"
expect_ok "checksums" script checksums.sh "$out/s1"
[ "$(cut -c67- "$out/s1/SHA256SUMS" | tr '\n' ' ')" = "nnhge-$name-docs.zip nnhge-$name-src.tar.gz " ] ||
    fail "SHA256SUMS names/order: $(cut -c67- "$out/s1/SHA256SUMS" | tr '\n' ' ')"
grep -qE '^[0-9a-f]{64}  nnhge-' "$out/s1/SHA256SUMS" || fail "SHA256SUMS format"
printf 'x' >> "$out/s1/nnhge-$name-docs.zip"
expect_fail "a changed asset fails sha256sum -c" "FAILED" sh -c "cd '$out/s1' && sha256sum -c SHA256SUMS"

# --- nothing outside <out>, nothing published (FR-22, FR-25) ---------------------------------------------------------
after_files=$(git -C "$repo" status --porcelain --untracked-files=all --ignored)
[ -z "$after_files" ] || fail "the scripts left files in the repository: $after_files"
others=$(ls -A "$work" | grep -vxE 'repo|out|last\.log|header\.before|archive\.list|tree\.list|unpacked|crlf\.blob|docs\.list|publish\.txt' || true)
[ -z "$others" ] || fail "files written outside <out>: $others"
for f in "$root"/scripts/release/*.sh "$root"/scripts/release/*.py "$root"/scripts/release/*.cmake; do
    [ -f "$f" ] || continue
    if grep -nE '^[^#]*(git( -C "?[^ ]*"?)?( -c [^ ]*)? (tag|push)( |$)|(^|[;&|( ])gh [a-z])' "$f" > "$work/publish.txt"; then
        fail "$(basename "$f") tags, pushes or calls gh: $(head -n 1 "$work/publish.txt")"
    fi
done

if [ "$failures" -gt 0 ]; then
    echo "release_scripts: FAIL ($failures)"
    exit 1
fi
echo "release_scripts: PASS"
