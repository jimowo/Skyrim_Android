set -eu
uname -rm
chmod 700 skydream_host_smoke
./skydream_host_smoke
export LD_LIBRARY_PATH=/data/store/apps/peel3ds/runtime/vulkan/g29p1-7.2.7-banana/lib
for f in current-dxvk.so sky-dxvk.so; do
    python3 -c "import ctypes,sys; d=ctypes.CDLL(sys.argv[1]); d.Direct3DCreate9; d.Direct3DCreate9Ex; print(sys.argv[1], 'PASS dlopen + Direct3DCreate9/Ex')" "./$f"
done
