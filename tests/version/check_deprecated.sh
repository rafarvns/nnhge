#!/usr/bin/env sh
# NNH_DEPRECATED warns at every use with its message, and only at uses (spec 034 FR-11, AC-2).
#   tests/version/check_deprecated.sh <c++ compiler> <engine include dir> <scratch dir>
# Runs with the host compiler in ctest (version_deprecated) and with devkitARM's arm-none-eabi-g++ at stage ends and in
# scripts/vm_check.sh final. Prints "version_deprecated: PASS" or the reason it failed.
set -u
cxx="$1"
include="$2"
work="$3"
here="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$work"
fail=0

out="$("$cxx" -std=c++20 -Wall -Wextra -Werror=deprecated-declarations -I"$include" -c "$here/deprecated/uses.cpp" \
    -o "$work/uses.o" 2>&1)"
if [ $? -eq 0 ]; then
    echo "version_deprecated: uses.cpp compiled under -Werror=deprecated-declarations"
    fail=1
fi
for kind in function type enumerator variable; do
    if ! printf '%s\n' "$out" | grep -q "removed in 2.0 \[$kind\]"; then
        echo "version_deprecated: no warning with the $kind's message"
        fail=1
    fi
done

if ! out="$("$cxx" -std=c++20 -Wall -Wextra -Werror -I"$include" -c "$here/deprecated/unused.cpp" -o "$work/unused.o" 2>&1)"; then
    echo "version_deprecated: unused.cpp warned or failed:"
    printf '%s\n' "$out"
    fail=1
fi

if [ "$fail" -ne 0 ]; then
    echo "version_deprecated: FAIL ($cxx)"
    exit 1
fi
echo "version_deprecated: PASS ($cxx)"
