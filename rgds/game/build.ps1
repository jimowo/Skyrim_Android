param([ValidateRange(1,128)][int]$Jobs=4,[string]$GameDir,[string]$GenDir="$PSScriptRoot/../../../rgds-sdk/private/gen",
      [string]$Python="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe",
      [switch]$ScalarFP)
$ErrorActionPreference='Stop'
$sdk=Resolve-Path "$PSScriptRoot/../../../rgds-sdk"
$GenDir=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($GenDir)
$env:RGDS_SDK=$sdk
$env:Path="$sdk/tools/cmake/data/bin;$sdk/tools/bin;$sdk/ziglang;$env:Path"
$link='OFF'
$targets=@('lb_runtime','dxvk_d3d9','display_test')
if(Test-Path -LiteralPath "$GenDir/bink.sha256"){$targets+='bink_test'}
if(!$GameDir -and (Get-ChildItem -LiteralPath $GenDir -Filter '*.sha256' -ErrorAction SilentlyContinue)){$targets+='rgds_modules'}
if($GameDir){
    & "$PSScriptRoot/check.ps1" -GameDir $GameDir -GenDir $GenDir
    $link='ON'
    $targets+='lb'
}
Push-Location $sdk
try {
    $fpPython=''
    if($ScalarFP){
        $fpPython=(Get-Command $Python -CommandType Application -ErrorAction Stop).Source
        & $fpPython -c 'import sys; sys.exit(sys.version_info < (3,9))'
        if($LASTEXITCODE){throw 'ScalarFP requires Python 3.9 or later'}
    }
    cmake -S "$PSScriptRoot/../cross" -B game -G Ninja "-DCMAKE_TOOLCHAIN_FILE=$PSScriptRoot/../cross/linux.cmake" -DRGDS_GAME=ON "-DRGDS_LINK_GAME=$link" "-DGEN_DIR=$GenDir" "-DRGDS_FP_PYTHON:FILEPATH=$fpPython"
    if($LASTEXITCODE){throw 'configure'}
    ninja -C game "-j$Jobs" @targets
    if($LASTEXITCODE){throw 'build'}
    New-Item -ItemType Directory -Force game-bin | Out-Null
    $files=@('display_test','dxvk/libdxvk_d3d9.so')
    if($targets -contains 'bink_test'){$files+='bink_test'}
    if($GameDir){$files+='lb'}
    foreach($f in $files){
        zig objcopy --strip-all "game/$f" "game-bin/$(Split-Path $f -Leaf)"
        if($LASTEXITCODE){throw 'strip'}
    }
} finally {Pop-Location }
