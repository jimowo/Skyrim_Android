#!/bin/sh
set -eu
base="$(cd "$(dirname "$0")" && pwd)/skyrim-cube"
helper=/data/store/apps/peel3ds/runtime/vulkan.sh
exec >>"$base/test.log" 2>&1
date -u
mode=${1:-}
case "$mode" in ""|--offscreen) ;; *) exit 2;; esac
[ ! -e /run/peel-gpu ] || exit 1
rt=$(sh "$helper" pick) || { echo "$rt"; exit 1; }
echo "$rt"
[ -r "$rt/lib/libvulkan.so.1" ] && [ -r "$rt/lib/libmali.so.1" ] || exit 1
gov=/sys/class/devfreq/fde60000.gpu/governor
before=$(cat "$gov")
echo "before=$before"
work=$(mktemp -d /tmp/rgds-cube.XXXXXX)
finish(){
    trap - EXIT
    trap '' HUP INT TERM
    if [ "$(cat /run/peel-gpu 2>/dev/null || true)" = "$$" ]; then
        sh "$helper" restore || echo "restore error"
    fi
    rm -f "$work/cube" "$work/libdxvk_d3d9.so"
    rmdir "$work"
    if [ -d /sys/module/panfrost ] && [ ! -d /sys/module/mali_kbase ] &&
       [ -c /dev/dri/renderD128 ] && [ "$(cat "$gov")" = "$before" ]; then
        echo "RESTORED panfrost governor=$before"
    else
        echo "CHECK RESTORE"; exit 3
    fi
}
trap finish EXIT
trap 'exit 143' HUP INT TERM
cp "$base/cube" "$work/cube"
cp "$base/libdxvk_d3d9.so" "$work/"
cd "$work"
export DXVK_STATE_CACHE=0 DXVK_LOG_PATH="$base" DXVK_LOG_LEVEL=info
chmod 700 "$work/cube"
setsid sh "$helper" watch "$$" </dev/null >/dev/null 2>&1 &
sh "$helper" load "$rt" "$$"
[ -c /dev/mali0 ]
LD_LIBRARY_PATH="$work:$rt/lib" VK_ICD_FILENAMES="$rt/lib/mali.json" VK_DRIVER_FILES="$rt/lib/mali.json" timeout 35 "$work/cube" $mode
echo "probe OK"
