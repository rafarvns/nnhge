#!/usr/bin/env sh
# The static rules of the CI and release workflows (spec 034 FR-23, FR-26, AC-7; constitution X). Reads only.
#   scripts/release/check_workflows.sh [<ci.yml> <release.yml>]   (default: .github/workflows/ of this repository)
# Rules: release.yml starts only by hand (`on:` holds workflow_dispatch and nothing else) with a dry_run input that
# defaults to true; every `uses:` of both files is pinned by a 40-hex commit SHA; every container image is pinned by
# @sha256:; the devkitPro image has the same digest in both files; release.yml's top-level permissions are
# `contents: read` and `contents: write` appears exactly once, in the job `draft`.
# Prints "check_workflows: ok" or each broken rule, and exits 0 or 1.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
ci=${1:-$root/.github/workflows/ci.yml}
release=${2:-$root/.github/workflows/release.yml}
bad=0
problem() {
    echo "check_workflows: $*" >&2
    bad=1
}
for f in "$ci" "$release"; do
    [ -f "$f" ] || { echo "check_workflows: no $f" >&2; exit 1; }
done

triggers=$(awk '/^on:/ { in_on = 1; next } in_on && /^[^ #]/ { in_on = 0 }
    in_on && /^  [A-Za-z_]+:/ { sub(/^  /, ""); sub(/:.*/, ""); print }' "$release" | tr '\n' ' ')
[ "$triggers" = "workflow_dispatch " ] || problem "release.yml: triggers \"$triggers\" (only workflow_dispatch is allowed)"
awk '/^      dry_run:/ { d = 1; next } d && /^      [a-z_]+:/ { d = 0 } d && /default: *true *$/ { ok = 1 }
    END { exit ok ? 0 : 1 }' "$release" || problem "release.yml: the dry_run input must default to true"

for f in "$ci" "$release"; do
    grep -nE '^[[:space:]]*-?[[:space:]]*uses:' "$f" | grep -vE 'uses:[[:space:]]*\./' |
        grep -vE 'uses:[[:space:]]*[^ @]+@[0-9a-f]{40}([[:space:]]|$)' | while IFS= read -r line; do
        echo "check_workflows: $(basename "$f"):$line: an action not pinned by a commit SHA" >&2
        echo x
    done | grep -q x && bad=1
    grep -nE '^[[:space:]]*(container|image):[[:space:]]*[^ ]' "$f" | grep -vE '@sha256:[0-9a-f]{64}' |
        while IFS= read -r line; do
            echo "check_workflows: $(basename "$f"):$line: a container image not pinned by @sha256:" >&2
            echo x
        done | grep -q x && bad=1
done

digests() { grep -oE 'devkitpro/devkitarm@sha256:[0-9a-f]{64}' "$1" | sort -u | tr '\n' ' '; }
ci_digest=$(digests "$ci")
release_digest=$(digests "$release")
[ -n "$release_digest" ] || problem "release.yml: no devkitpro/devkitarm@sha256: image"
[ "$ci_digest" = "$release_digest" ] || problem "the devkitPro image differs: ci.yml \"$ci_digest\", release.yml \"$release_digest\""

awk '/^permissions:/ { p = 1; next } p && /^[^ ]/ { p = 0 } p && /contents: *read/ { ok = 1 } END { exit ok ? 0 : 1 }' \
    "$release" || problem "release.yml: top-level permissions must be contents: read"
writes=$(awk '/^  [A-Za-z0-9_-]+:[[:space:]]*$/ { job = $1; sub(/:$/, "", job) }
    /^jobs:/ { in_jobs = 1 } /contents: *write/ { print (in_jobs ? job : "<top level>") }' "$release" | tr '\n' ' ')
[ "$writes" = "draft " ] || problem "release.yml: contents: write in \"$writes\" (exactly once, in the job draft)"

[ "$bad" = 0 ] || exit 1
echo "check_workflows: ok ($(basename "$ci"), $(basename "$release"))"
