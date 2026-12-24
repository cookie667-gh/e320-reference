#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: $0 /path/to/edk2 /path/to/new-build-artifacts" >&2
    exit 2
fi
project=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
edk2=$(cd -- "$1" && pwd)
mkdir -p -- "$2"
destination=$(cd -- "$2" && pwd)
expected=46548b1adac82211d8d11da12dd914f41e7aa775
if [[ $(git -C "$edk2" rev-parse HEAD) != "$expected" ]]; then
    echo "Expected EDK II edk2-stable202511 at $expected" >&2
    exit 2
fi
export SOURCE_DATE_EPOCH=1764547200
export PACKAGES_PATH="$project"
export EDK_TOOLS_PATH="$edk2/BaseTools"

cd -- "$edk2"
make -C BaseTools -j "${JOBS:-4}"
# EDK II setup scripts access unset variables under Bash.
set +u
source ./edksetup.sh BaseTools
set -u
base="$edk2/Build/E320Inspector/RELEASE_GCC/X64/E320Inspector.efi"
test_components=()
if [[ ${E320_BUILD_DRIVER_FIXTURES:-0} == 1 ]]; then
    test_components=(-D DRIVER_FIXTURES=1)
fi
build -a X64 -b RELEASE -t GCC -n "${JOBS:-4}" -p E320Inspector.dsc -D VM_EXPORT=0 "${test_components[@]}"
if [[ ${#test_components[@]} != 0 ]]; then
    cp -- "${base%/*}/HiiImageFixtures.efi" "$destination/"
fi
cp -- "$base" "$destination/E320Inspector.efi"
if [[ ${E320_KEEP_TEST_SYMBOLS:-0} == 1 ]]; then
    cp -- "${base%.efi}.debug" "$destination/E320Inspector-passive.debug"
fi
build -a X64 -b RELEASE -t GCC -n "${JOBS:-4}" -p E320Inspector.dsc -D VM_EXPORT=1
cp -- "$base" "$destination/E320Inspector-OVMF.efi"

if [[ ${E320_BUILD_LANGUAGE_INVENTORY:-0} == 1 ]]; then
    build -a X64 -b RELEASE -t GCC -n "${JOBS:-4}" -p E320Inspector.dsc -D VM_EXPORT=0 -D HII_LANGUAGES=1
    cp -- "$base" "$destination/E320Inspector-Languages.efi"
    if [[ ${E320_KEEP_TEST_SYMBOLS:-0} == 1 ]]; then
        cp -- "${base%.efi}.debug" "$destination/E320Inspector-Languages.debug"
    fi
fi
