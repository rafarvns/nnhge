#!/usr/bin/env sh
# The static rules of the CI and release workflows (spec 034 FR-23, FR-26, AC-7; constitution X). Reads only.
#   scripts/release/check_workflows.sh [<ci.yml> <release.yml>]   (default: .github/workflows/ of this repository)
# Rules: release.yml starts only by hand (`on:` holds workflow_dispatch and nothing else) with a dry_run input that
# defaults to true; every `uses:` of both files is pinned by a 40-hex commit SHA; every container image (and every
# devkitpro/devkitarm reference) is pinned by @sha256:; no job runs in the devkitPro container (its glibc is older than
# the prebuilt makerom and bannertool need); the devkitPro image has the same digest in both files; release.yml's top-level permissions are exactly
# `contents: read` and the only `: write` permission is `contents: write` in the job `draft`; WinLibs is pinned by a
# 64-hex WINLIBS_SHA256; no `run:` block pastes `${{ inputs.* }}` or `${{ github.event.* }}` (they go through `env:`);
# nothing is downloaded into the checkout (curl/wget outputs go to $RUNNER_TEMP: the scripts want a clean tree); every
# checkout has `persist-credentials: false`.
# Prints "check_workflows: ok" or each broken rule, and exits 0 or 1. Tested by tests/test_workflows.sh.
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

# Prints each finding of one awk rule over a file as "file:line: text"; any finding is a problem.
findings() { # name, file, message, awk program
    found=$(awk "$4" "$2")
    if [ -n "$found" ]; then
        printf '%s\n' "$found" | while IFS= read -r line; do echo "check_workflows: $(basename "$2"):$line: $3" >&2; done
        bad=1
    fi
}

for f in "$ci" "$release"; do
    # grep -E for the counted repetitions (some awks have none)
    for line in $(grep -nE '^[[:space:]]*-?[[:space:]]*uses:' "$f" | grep -vE 'uses:[[:space:]]*\./' |
        grep -vE 'uses:[[:space:]]*[^ @]+@[0-9a-f]{40}([[:space:]]|$)' | cut -d: -f1); do
        problem "$(basename "$f"):$line: an action not pinned by a commit SHA"
    done
    for line in $( (grep -nE '^[[:space:]]*(container|image):[[:space:]]*[^ ]' "$f" || true; grep -nE 'devkitpro/devkitarm' "$f" |
        grep -vE '^[0-9]+:[[:space:]]*#') | grep -vE '@sha256:[0-9a-f]{64}' | cut -d: -f1 | sort -un); do
        problem "$(basename "$f"):$line: a container image not pinned by @sha256:"
    done
    # The image's Debian 12 has glibc 2.36; the prebuilt makerom and bannertool (cmake/nnh_fetch_ctr_tools.cmake) need
    # 2.38, so a .cia or banner build fails inside it. The jobs copy /opt/devkitpro out of the image instead.
    for line in $(grep -nE '^[[:space:]]*container:[[:space:]]*devkitpro/' "$f" | cut -d: -f1); do
        problem "$(basename "$f"):$line: a job runs in the devkitPro container (copy /opt/devkitpro out of the image)"
    done
    # A run block: the `run:` line and every deeper (or blank) line after it.
    findings expressions "$f" "\${{ inputs.* }} or \${{ github.event.* }} pasted into a run: block (pass it through env:)" '
        { match($0, /^ */); indent = RLENGTH }
        in_run && $0 !~ /^[[:space:]]*$/ && indent <= run_indent { in_run = 0 }
        /^[[:space:]]*(- )?run:/ { in_run = 1; match($0, /^ *(- )?/); run_indent = RLENGTH }
        in_run && /\$\{\{[[:space:]]*(inputs\.|github\.event\.)/ { print NR }'
    findings downloads "$f" "a download into the checkout (write it to \$RUNNER_TEMP)" '
        /(curl|wget)[[:space:]]/ && !/^[[:space:]]*#/ {
            if ($0 ~ /curl.*[[:space:]](-O|--remote-name)([[:space:]]|$)/) { print NR; next }
            if ($0 ~ /(curl.*[[:space:]](-o|--output)|wget.*[[:space:]](-O|--output-document))[[:space:]]/ &&
                $0 !~ /(-o|--output|-O|--output-document)[[:space:]]+"?\$\{?RUNNER_TEMP/) print NR
        }'
    findings credentials "$f" "a checkout without persist-credentials: false" '
        function close_step() { if (pending) print pending; pending = 0 }
        /^[[:space:]]*- / { close_step() }
        /^  [A-Za-z0-9_-]+:[[:space:]]*$/ { close_step() }
        /uses:[[:space:]]*actions\/checkout@/ { pending = NR }
        /persist-credentials:[[:space:]]*false/ { pending = 0 }
        END { close_step() }'
done

digests() { grep -oE 'devkitpro/devkitarm@sha256:[0-9a-f]{64}' "$1" | sort -u | tr '\n' ' '; }
ci_digest=$(digests "$ci")
release_digest=$(digests "$release")
[ -n "$release_digest" ] || problem "release.yml: no devkitpro/devkitarm@sha256: image"
[ "$ci_digest" = "$release_digest" ] || problem "the devkitPro image differs: ci.yml \"$ci_digest\", release.yml \"$release_digest\""

top=$(awk '/^permissions:/ { p = 1; next } p && /^[^ ]/ { p = 0 } p && !/^[[:space:]]*(#.*)?$/ { sub(/^[[:space:]]+/, ""); sub(/[[:space:]]*#.*$/, ""); print }' \
    "$release" | tr '\n' ';')
[ "$top" = "contents: read;" ] || problem "release.yml: top-level permissions are \"$top\" (exactly contents: read)"
writes=$(awk '/^  [A-Za-z0-9_-]+:[[:space:]]*$/ { job = $1; sub(/:$/, "", job) } /^jobs:/ { in_jobs = 1 }
    /^[[:space:]]+[a-z-]+:[[:space:]]*write[[:space:]]*(#.*)?$/ { key = $1; sub(/:$/, "", key); print (in_jobs ? job : "<top level>") "/" key }' \
    "$release" | tr '\n' ' ')
[ "$writes" = "draft/contents " ] || problem "release.yml: write permissions \"$writes\" (only contents: write, in the job draft)"

grep -qE '^[[:space:]]*WINLIBS_SHA256:[[:space:]]*[0-9a-f]{64}([[:space:]]|$)' "$release" ||
    problem "release.yml: WinLibs is not pinned by a 64-hex WINLIBS_SHA256"
grep -q 'sha256sum -c' "$release" || problem "release.yml: the WinLibs download is not checked (sha256sum -c)"

[ "$bad" = 0 ] || exit 1
echo "check_workflows: ok ($(basename "$ci"), $(basename "$release"))"
