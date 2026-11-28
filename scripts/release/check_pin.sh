#!/usr/bin/env sh
# The pin a release nnh writes (spec 034 FR-18, AC-9): `nnh new pin-probe` in <work dir>, then the project's
# set(nnhge_url ...) and set(nnhge_sha256 ...) must be exactly <url> and <sha256>. Writes only below <work dir>.
#   scripts/release/check_pin.sh <nnh> <url> <sha256> <work dir>
set -eu
nnh=${1:?usage: check_pin.sh <nnh> <url> <sha256> <work dir>}
url=${2:?}
sha=${3:?}
work=${4:?}
rm -rf "$work/pin-probe"
mkdir -p "$work"
(cd "$work" && env -u NNHGE_ENGINE_DIR "$nnh" new pin-probe > "$work/pin-probe.log" 2>&1) || {
    echo "check_pin: nnh new failed:" >&2
    cat "$work/pin-probe.log" >&2
    exit 1
}
lists="$work/pin-probe/CMakeLists.txt"
got_url=$(sed -n 's/^set(nnhge_url "\(.*\)")$/\1/p' "$lists" | tr -d '\r')
got_sha=$(sed -n 's/^set(nnhge_sha256 "\(.*\)")$/\1/p' "$lists" | tr -d '\r')
[ "$got_url" = "$url" ] || { echo "check_pin: nnh new pins the URL \"$got_url\", expected \"$url\"" >&2; exit 1; }
[ "$got_sha" = "$sha" ] || { echo "check_pin: nnh new pins the SHA-256 \"$got_sha\", expected \"$sha\"" >&2; exit 1; }
rm -rf "$work/pin-probe" "$work/pin-probe.log"
echo "check_pin: ok, nnh new pins $url ($sha)"
