#!/bin/sh
# Run beside bin/ and gamedata/. No module changes or screen ownership.
set -eu
root=$(CDPATH= cd "$(dirname "$0")" && pwd)
work=$(mktemp -d /tmp/rgds-video.XXXXXX)
cleanup(){
    rm -f "$work/bink_test" "$work/libdxvk_d3d9.so" "$work/frame001.ppm" "$work/frame030.ppm" "$work/frame090.ppm"
    rmdir "$work"
}
trap cleanup EXIT
trap 'exit 1' INT TERM HUP
mkdir -p "$root/save" "$root/logs"
cp "$root/bin/bink_test" "$root/bin/libdxvk_d3d9.so" "$work/"
chmod 700 "$work/bink_test"
cd "$root"
export DXVK_LOG_PATH="$root/logs" LB_LOG=1
export LD_LIBRARY_PATH="$work:/data/store/apps/peel3ds/runtime/vulkan/g29p1-7.2.7-banana/lib"
timeout 90 "$work/bink_test" "$root/gamedata" "$root/save" --bink-test Data/Video/BGS_Logo.bik "$work"
python3 - "$work" <<'PY'
from pathlib import Path
import sys, hashlib
hashes=set()
for index in (1,30,90):
    file=Path(sys.argv[1])/f"frame{index:03}.ppm"
    header,rgb=file.read_bytes().split(b"\n",1)
    tag,width,height,depth=header.split()
    assert tag==b"P6" and depth==b"255" and len(rgb)==int(width)*int(height)*3
    digest=hashlib.sha256(rgb).hexdigest()
    print(file.name,header.decode(),min(rgb),max(rgb),digest)
    hashes.add(digest)
if len(hashes)<2: raise SystemExit("No frame variation")
print("PASS Bink readback")
PY
