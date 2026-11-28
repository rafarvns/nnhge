#!/usr/bin/env sh
# The documentation snapshot nnhge-<name>-docs.zip (spec 034 FR-20, Q9): the repository's Markdown as of one commit
# (docs/, README.md, CHANGELOG.md, CONTRIBUTING.md, LICENSE) under nnhge-<name>-docs/, from git objects only.
#   scripts/release/docs_snapshot.sh --ref <ref> --out <dir> (--release | --preview | --snapshot)
set -eu
. "$(dirname "$0")/common.sh"
release_parse_args "$@"

zip="nnhge-$NAME-docs.zip"
git -C "$ROOT" -c core.autocrlf=false archive --format=zip --prefix="nnhge-$NAME-docs/" -o "$OUT/$zip" "$COMMIT" \
    docs README.md CHANGELOG.md CONTRIBUTING.md LICENSE
release_cleanup
echo "docs_snapshot: $zip ($(wc -c < "$OUT/$zip" | tr -d ' ') bytes)"
