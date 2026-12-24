#!/bin/sh
set -eu
base="$(CDPATH= cd "$(dirname "$0")" && pwd)"
root="$base/skyrim"
# Also support the original launcher beside gamedata.
if [ "${base##*/}" = skyrim ] && [ -d "$base/gamedata" ]; then root="$base"; fi
game="$root/gamedata"
helper=/data/store/apps/peel3ds/runtime/vulkan.sh
mkdir -p "$root/logs" "$root/save" "$root/cache"
exec >>"$root/logs/start.log" 2>&1
date -u
unset RGDS_OFFSCREEN
case "${1:-}" in
    --test) binary=display_test; set -- --offscreen ;;
    --offscreen) export RGDS_OFFSCREEN=1; binary=lb; set -- "$game" "$root/save" ;;
    "") binary=lb; set -- "$game" "$root/save" ;;
    *) exit 2 ;;
esac
missing=0
need(){
    if [ ! -s "$1" ]; then echo "Missing: $1"; missing=1; fi
}
need "$helper"
need "$root/bin/$binary"
need "$root/bin/libdxvk_d3d9.so"
if [ "$binary" = lb ]; then
    for file in TESV.exe TESV_unpacked.exe binkw32.dll d3dx9_42.dll X3DAudio1_7.dll Data/Skyrim.esm "Data/Skyrim - Meshes.bsa" "Data/Skyrim - Textures.bsa" "Data/Skyrim - Interface.bsa"; do
        need "$game/$file"
    done
fi
[ "$missing" = 0 ] || exit 2
[ ! -e /run/peel-gpu ] || exit 1
rt=$(sh "$helper" pick) || { echo "$rt"; exit 1; }
need "$rt/lib/libvulkan.so.1"
need "$rt/lib/libmali.so.1"
[ "$missing" = 0 ] || exit 2
gov=/sys/class/devfreq/fde60000.gpu/governor
before=$(cat "$gov")
work=$(mktemp -d /tmp/rgds-skyrim.XXXXXX)
child=
finish(){
    trap - EXIT
    trap '' HUP INT TERM
    if [ -n "$child" ]; then
        kill -TERM "$child" 2>/dev/null || true
        wait "$child" || true
    fi
    if [ "$(cat /run/peel-gpu 2>/dev/null || true)" = "$$" ]; then
        sh "$helper" restore || echo "restore failed"
    fi
    rm -f "$work/$binary" "$work/libdxvk_d3d9.so" "$work/frame.tmp" "$work/frame.bgra"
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
cp "$root/bin/$binary" "$root/bin/libdxvk_d3d9.so" "$work/"
chmod 700 "$work/$binary"
setsid sh "$helper" watch "$$" </dev/null >/dev/null 2>&1 &
sh "$helper" load "$rt" "$$"
[ -c /dev/mali0 ]
export DXVK_LOG_PATH="$root/logs" DXVK_STATE_CACHE_PATH="$root/cache"
export LB_WINDOW="${LB_WINDOW:-640x480}" LB_LOG=1 LB_BCEMU=1
# Report two guest CPUs while leaving all four cores available to the host.
export RGDS_GAME_CPUS="${RGDS_GAME_CPUS:-2}"
# Reuse CPU-cached managed data and rename complete draw buffers on Mali.
if [ "$binary" = lb ] && [ "${RGDS_FAST_UPLOAD:-1}" = 1 ]; then
    export RGDS_RENAME_UPLOAD=1 RGDS_EARLY_CACHE=1
else
    unset RGDS_RENAME_UPLOAD RGDS_EARLY_CACHE
fi
# The hidden SDL dummy window never receives keyboard focus.
export SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1
cd "$root"
if [ "${RGDS_CAPTURE:-}" = 1 ] && [ "$binary" = lb ]; then
    export RGDS_CAPTURE_DIR="$work"
    echo "Capture: $work/frame.bgra"
fi
LD_LIBRARY_PATH="$work:$rt/lib" VK_ICD_FILENAMES="$rt/lib/mali.json" VK_DRIVER_FILES="$rt/lib/mali.json" "$work/$binary" "$@" &
child=$!
status=0
wait "$child" || status=$?
child=
echo "$binary status=$status"
exit "$status"
