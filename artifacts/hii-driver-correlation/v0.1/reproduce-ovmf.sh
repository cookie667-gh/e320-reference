#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 4 ]]; then
    echo "Usage: $0 /path/to/edk2 /path/to/OVMF_CODE.fd /path/to/OVMF_VARS.fd /path/to/new-results" >&2
    exit 2
fi
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../../.." && pwd)
mkdir -m 700 -- "$4"
results=$(cd -- "$4" && pwd)
export PYTHONDONTWRITEBYTECODE=1

E320_BUILD_DRIVER_FIXTURES=1 E320_KEEP_TEST_SYMBOLS=1 \
    "$repo/efi/tools/build.sh" "$1" "$results/build" > "$results/build.log" 2>&1
vm=(python3 "$repo/efi/tools/ovmf_smoke.py" --code "$2" --vars "$3")
if [[ -n ${E320_QEMU_DATA:-} ]]; then
    vm+=(--qemu-data "$E320_QEMU_DATA")
fi
binaries=$results/build
passive=(--efi "$binaries/E320Inspector.efi" --passive --mbr
         --watch-hii-export "$binaries/E320Inspector-passive.debug")
"${vm[@]}" "${passive[@]}" --work "$results/pass-1" | tee "$results/pass-1.log"
"${vm[@]}" "${passive[@]}" --work "$results/pass-2" \
    --compare-hii-with "$results/pass-1/E320-0001/report.json" | tee "$results/pass-2.log"
"${vm[@]}" --work "$results/fixtures" --efi "$binaries/HiiImageFixtures.efi" \
    --driver-fixtures | tee "$results/fixtures.log"
