#!/usr/bin/env sh
# The source archive nnhge-<name>-src.tar.gz (spec 034 FR-16, AC-6): the tracked files of one commit under
# nnhge-<name>/, from git objects only (no .git, no build output, never the release pin), reproducible: git archive's
# fixed order, the commit's time and owner 0, then gzip -n (no name, no time). The bytes of text files are what
# .gitattributes makes them (LF; a -text file as committed), whatever core.autocrlf says.
#   scripts/release/source_archive.sh --ref <ref> --out <dir> (--release | --preview | --snapshot)
# Writes <out>/nnhge-<name>-src.tar.gz and its .sha256 (`sha256sum` format); prints the SHA-256 and the URL a release
# nnh pins (<out>/source.env: NAME, VERSION, SHA256, URL, for the next scripts).
set -eu
. "$(dirname "$0")/common.sh"
release_parse_args "$@"

archive="nnhge-$NAME-src.tar.gz"
# tar.umask pinned to git's default (0002) so a user setting can't change the modes; the repository uses no
# export-subst/export-ignore attributes (they would make the bytes depend on more than the commit).
git -C "$ROOT" -c core.autocrlf=false -c tar.umask=0002 archive --format=tar --prefix="nnhge-$NAME/" "$COMMIT" | gzip -n -9 > "$OUT/$archive"
sha=$(sha256_of "$OUT/$archive")
printf '%s  %s\n' "$sha" "$archive" > "$OUT/$archive.sha256"
printf 'NAME=%s\nVERSION=%s\nCOMMIT=%s\nSHA256=%s\nURL=%s\n' "$NAME" "$VERSION" "$COMMIT" "$sha" "$URL" > "$OUT/source.env"
sh "$RELEASE_DIR/tool_versions.sh" source "$OUT" git gzip
release_cleanup
echo "source_archive: $archive $sha"
echo "source_archive: pin URL $URL"
