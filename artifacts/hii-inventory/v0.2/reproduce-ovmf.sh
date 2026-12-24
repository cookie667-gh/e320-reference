#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 4 ]]; then
    echo "Usage: $0 /path/to/edk2 /path/to/OVMF_CODE.fd /path/to/OVMF_VARS.fd /path/to/new-results" >&2
    exit 2
fi

repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../../.." && pwd)
results=$4
mkdir -- "$results"
results=$(cd -- "$results" && pwd)
export PYTHONDONTWRITEBYTECODE=1

E320_KEEP_TEST_SYMBOLS=1 "$repo/efi/tools/build.sh" "$1" "$results/build" > "$results/build.log" 2>&1
binaries=$results/build
vm=(python3 "$repo/efi/tools/ovmf_smoke.py" --code "$2" --vars "$3" --efi "$binaries/E320Inspector.efi")
if [[ -n ${E320_QEMU_DATA:-} ]]; then
    vm+=(--qemu-data "$E320_QEMU_DATA")
fi
watch=(--passive --watch-hii-export "$binaries/E320Inspector-passive.debug")
"${vm[@]}" "${watch[@]}" --work "$results/pass-1" --mbr | tee "$results/pass-1.log"
"${vm[@]}" "${watch[@]}" --work "$results/pass-2" --mbr \
    --compare-hii-with "$results/pass-1/E320-0001/report.json" | tee "$results/pass-2.log"
"${vm[@]}" "${watch[@]}" --work "$results/fat16" --fat16 | tee "$results/fat16.log"
"${vm[@]}" --work "$results/non-usb" --non-usb | tee "$results/non-usb.log"
