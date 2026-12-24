#!/usr/bin/env bash
set -euo pipefail
if [[ $# != 2 ]]; then
    echo "Usage: $0 /path/to/edk2 /path/to/build-output" >&2
    exit 2
fi
project=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
edk2=$(cd -- "$1" && pwd)
mkdir -p -- "$2"
destination=$(cd -- "$2" && pwd)
expected=46548b1adac82211d8d11da12dd914f41e7aa775
[[ $(git -C "$edk2" rev-parse HEAD) == "$expected" ]]
python3 "$project/efi/AdvancedViewer/catalog.py" "$project" "$destination/Catalog.inc"
export SOURCE_DATE_EPOCH=1764547200
export PACKAGES_PATH="$project/efi"
export EDK_TOOLS_PATH="$edk2/BaseTools"
cd -- "$edk2"
make -C BaseTools -j "${JOBS:-4}"
set +u
source ./edksetup.sh BaseTools
set -u
build -a X64 -b RELEASE -t GCC -n "${JOBS:-4}" -p AdvancedViewer/Viewer.dsc -D "VIEWER_CATALOG=$destination"
for suffix in efi debug; do
    cp -- "Build/E320AdvancedViewer/RELEASE_GCC/X64/E320AdvancedViewer.$suffix" "$destination/"
done
