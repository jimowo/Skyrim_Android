param([int]$Jobs=6, [switch]$Fresh)
$ErrorActionPreference='Stop'
$parent=Resolve-Path "$PSScriptRoot/../../.."
$sdk="$parent/rgds-sdk"
$env:RGDS_SDK=$sdk
$env:Path="$sdk/tools/cmake/data/bin;$sdk/tools/bin;$sdk/ziglang;$env:Path"
function Invoke-BuildStep {
    $exe,$rest=$args
    & $exe @rest
    if ($LASTEXITCODE) {throw "$exe failed ($LASTEXITCODE)"}
}
Push-Location $sdk
try {
    $opts=@('-G','Ninja',"-DCMAKE_TOOLCHAIN_FILE=$PSScriptRoot/linux.cmake")
    if ($Fresh) { $opts+='--fresh' }
    Invoke-BuildStep cmake -S "$parent/skydream/desktop" -B sky @opts "-DCMAKE_PROJECT_Skydream_INCLUDE=$PSScriptRoot/sky.cmake" -DLB_BUILD_GAME=OFF -DSKYDREAM_FFMPEG=OFF -DBUILD_TESTING=ON
    Invoke-BuildStep ninja -C sky "-j$Jobs" sky_runtime dxvk_d3d9 skydream_host_smoke
    Invoke-BuildStep cmake -S $PSScriptRoot -B current @opts
    Invoke-BuildStep ninja -C current "-j$Jobs" lb_runtime dxvk_d3d9
    foreach ($p in 'sky','current') {
        Invoke-BuildStep zig objcopy --strip-all "$p/dxvk/libdxvk_d3d9.so" "$p-dxvk.so"
    }
} finally { Pop-Location }
