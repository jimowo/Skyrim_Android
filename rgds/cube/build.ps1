param([int]$Jobs=6)
$ErrorActionPreference='Stop'
$sdk=Resolve-Path "$PSScriptRoot/../../../rgds-sdk"
$env:RGDS_SDK=$sdk
$env:Path="$sdk/tools/cmake/data/bin;$sdk/tools/bin;$sdk/ziglang;$env:Path"
Push-Location $sdk
try {
    cmake -S $PSScriptRoot -B cube-build -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$PSScriptRoot/../cross/linux.cmake"
    if($LASTEXITCODE){throw 'configure'}
    ninja -C cube-build "-j$Jobs" cube
    if($LASTEXITCODE){throw 'build'}
    New-Item -ItemType Directory -Force 'cube-kit/ports/skyrim-cube' | Out-Null
    foreach($f in 'cube','dxvk/libdxvk_d3d9.so'){
        zig objcopy --strip-all "cube-build/$f" "cube-kit/ports/skyrim-cube/$(Split-Path $f -Leaf)"
        if($LASTEXITCODE){throw 'strip'}
    }
    Copy-Item "$PSScriptRoot/Skyrim Cube.sh" cube-kit/ports/
} finally {Pop-Location}
