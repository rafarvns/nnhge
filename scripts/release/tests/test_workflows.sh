#!/usr/bin/env sh
# ctest release_workflows (spec 034 T7.1, FR-23, FR-26, AC-7 static part): check_workflows.sh passes on the real
# workflow files, and fails on copies of them with each rule broken once (the copies are the fixtures, made here so
# they follow the real files). Prints "release_workflows: PASS" or each failed case.
#   scripts/release/tests/test_workflows.sh <scratch dir>
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
work=${1:?usage: test_workflows.sh <scratch dir>}
rm -rf "$work" && mkdir -p "$work"
check="$root/scripts/release/check_workflows.sh"
ci="$root/.github/workflows/ci.yml"
release="$root/.github/workflows/release.yml"
failures=0

sh "$check" "$ci" "$release" > "$work/real.log" 2>&1 || { echo "release_workflows: the real files fail:"; cat "$work/real.log"; failures=1; }

# name | file (ci or release) | sed expression | the message expected
broken() {
    name=$1 which=$2 expr=$3 want=$4
    cp "$ci" "$work/ci.yml" && cp "$release" "$work/release.yml"
    sed -i.bak -e "$expr" "$work/$which.yml"
    if cmp -s "$work/$which.yml" "$work/$which.yml.bak"; then
        echo "release_workflows: $name: the edit changed nothing (fixture out of date)"
        failures=$((failures + 1))
        return
    fi
    if sh "$check" "$work/ci.yml" "$work/release.yml" > "$work/$name.log" 2>&1; then
        echo "release_workflows: $name: check_workflows passed"
        failures=$((failures + 1))
    elif ! grep -q "$want" "$work/$name.log"; then
        echo "release_workflows: $name: no \"$want\" in: $(tr '\n' ' ' < "$work/$name.log")"
        failures=$((failures + 1))
    fi
}
broken push_trigger release 's/^  workflow_dispatch:$/  push:\n    tags: ["v*"]\n  workflow_dispatch:/' "only workflow_dispatch"
broken dry_run_false release '/^      dry_run:/,/default:/s/default: true/default: false/' "dry_run input must default to true"
broken action_by_tag release '0,/actions\/checkout@[0-9a-f]\{40\}/s//actions\/checkout@v5/' "not pinned by a commit SHA"
broken ci_action_by_tag ci '0,/actions\/upload-artifact@[0-9a-f]\{40\}/s//actions\/upload-artifact@main/' "not pinned by a commit SHA"
broken image_by_tag release 's/devkitpro\/devkitarm@sha256:[0-9a-f]*/devkitpro\/devkitarm:latest/' "not pinned by @sha256:"
broken other_digest ci 's/devkitarm@sha256:1/devkitarm@sha256:0/' "the devkitPro image differs"
broken write_elsewhere release '/^  source:$/,/^    steps:$/s/^    runs-on: ubuntu-22.04$/    runs-on: ubuntu-22.04\n    permissions:\n      contents: write/' "exactly once, in the job draft"
broken write_top release 's/^  contents: read$/  contents: write/' "top-level permissions must be contents: read"

if [ "$failures" -gt 0 ]; then
    echo "release_workflows: FAIL ($failures)"
    exit 1
fi
echo "release_workflows: PASS"
