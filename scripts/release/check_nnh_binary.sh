#!/usr/bin/env sh
# A prebuilt nnh runs on a machine with nothing installed (spec 034 FR-17, AC-8). Reads the binary only.
#   scripts/release/check_nnh_binary.sh <nnh or nnh.exe> [--max-glibc 2.35 | --report-glibc]
# Linux (ELF): `readelf -d` lists no libstdc++ / libgcc_s, and the newest GLIBC_ symbol version `objdump -T` shows is
# no newer than --max-glibc (2.35, Ubuntu 22.04's, by default; --report-glibc only prints it: the build VM is 24.04).
# Windows (PE): every DLL `objdump -p` names is a system DLL (the allow-list below, measured on a MinGW-w64 UCRT nnh.exe:
# KERNEL32, WS2_32, IPHLPAPI and the Universal CRT's api-ms-win-crt-*; a few more Windows ones are allowed).
# Prints "check_nnh_binary: ok ..." and exits 0, or names what is wrong and exits 1.
set -eu
bin=${1:?usage: check_nnh_binary.sh <nnh> [--max-glibc X.Y | --report-glibc]}
max_glibc=2.35
report_only=0
case "${2:-}" in
--max-glibc) max_glibc=${3:?--max-glibc needs a version} ;;
--report-glibc) report_only=1 ;;
esac
[ -f "$bin" ] || { echo "check_nnh_binary: no file $bin" >&2; exit 1; }

if objdump -p "$bin" 2> /dev/null | grep -q "DLL Name"; then
    dlls=$(objdump -p "$bin" | sed -n 's/^[[:space:]]*DLL Name: //p' | tr -d '\r' | sort -u)
    bad=""
    for dll in $dlls; do
        lower=$(printf '%s' "$dll" | tr 'A-Z' 'a-z')
        case "$lower" in
        kernel32.dll | ws2_32.dll | iphlpapi.dll | advapi32.dll | shell32.dll | user32.dll | ole32.dll | bcrypt.dll | \
            ntdll.dll | userenv.dll | api-ms-win-crt-*.dll | api-ms-win-core-*.dll) ;;
        *) bad="$bad $dll" ;;
        esac
    done
    if [ -n "$bad" ]; then
        echo "check_nnh_binary: $bin needs DLLs a clean Windows lacks:$bad" >&2
        exit 1
    fi
    echo "check_nnh_binary: ok, $bin needs only system DLLs: $(printf '%s ' $dlls)"
    exit 0
fi

needed=$(readelf -d "$bin" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
case "$needed" in
*libstdc++* | *libgcc_s*)
    echo "check_nnh_binary: $bin needs a C++ runtime: $(printf '%s ' $needed)(build with NNH_TOOL_STATIC_RUNTIME=ON)" >&2
    exit 1
    ;;
esac
newest=$(objdump -T "$bin" | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' | sort -t. -k1,1n -k2,2n -k3,3n | tail -n 1)
newest=${newest:-none}
if [ "$report_only" = 0 ] && [ "$newest" != none ]; then
    highest=$(printf '%s\n%s\n' "$newest" "$max_glibc" | sort -t. -k1,1n -k2,2n -k3,3n | tail -n 1)
    if [ "$highest" != "$max_glibc" ]; then
        echo "check_nnh_binary: $bin needs glibc $newest, newer than $max_glibc (build it on Ubuntu 22.04)" >&2
        exit 1
    fi
fi
echo "check_nnh_binary: ok, $bin needs $(printf '%s ' $needed)(newest glibc symbol $newest)"
