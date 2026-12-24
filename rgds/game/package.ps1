# Private overlay for an existing classic installation. Never archive gamedata.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDir,
    [ValidateRange(1,128)][int]$Jobs=4,
    [string]$Python,
    [string]$Device,
    [string]$Key="$HOME/.ssh/rgds",
    [switch]$Preflight,
    [switch]$ScalarFP
)
$ErrorActionPreference='Stop'
$GameDir=(Resolve-Path -LiteralPath $GameDir).Path
$sdk=(Resolve-Path -LiteralPath "$PSScriptRoot/../../../rgds-sdk").Path
& "$PSScriptRoot/check.ps1" -GameDir $GameDir -InputsOnly
foreach($tool in 'tools/cmake/data/bin/cmake.exe','tools/bin/ninja.exe','ziglang/zig.exe','sysroot/lib/libvulkan.so'){
    if(!(Test-Path -LiteralPath "$sdk/$tool" -PathType Leaf)){throw "Missing $sdk/$tool"}
}
if(!$Python){$Python="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"}
$env:PYTHONPATH="$sdk/tools"
& $Python -c 'import capstone, pefile'
if($LASTEXITCODE){throw 'Python requires capstone and pefile'}

$ports='/data/roms/ports'
$opts=@('-i',$Key,'-o','BatchMode=yes','-o','ConnectTimeout=6','-o','StrictHostKeyChecking=yes')
function Invoke-Device([string]$Command){
    $result=ssh @opts $Device "set -e; cd $ports; $Command"
    if($LASTEXITCODE){throw "Remote check failed: $Command"}
    return $result
}
if($Device){
    if($Device.StartsWith('-')){throw 'Invalid SSH destination'}
    . "$PSScriptRoot/modules.ps1"
    Invoke-Device 'test "$(uname -m)" = aarch64; test -r /data/store/apps/peel3ds/runtime/vulkan.sh; test -w .; cd skyrim; test -w bin; test -w gamedata; test ! -e /run/peel-gpu'
    foreach($file in 'TESV.exe','binkw32.dll','d3dx9_42.dll','X3DAudio1_7.dll'){
        $hash=(Get-FileHash -LiteralPath (Get-ClassicInput $GameDir $file)).Hash.ToLowerInvariant()
        Invoke-Device "echo '$hash  skyrim/gamedata/$file' | sha256sum -c -"
    }
    foreach($file in 'Skyrim.esm','Skyrim - Interface.bsa','Skyrim - Meshes.bsa','Skyrim - Textures.bsa'){
        $size=(Get-Item -LiteralPath "$GameDir/Data/$file").Length
        Invoke-Device "test `"`$(stat -c %s 'skyrim/gamedata/Data/$file')`" = $size"
    }
}
if($Preflight){return}

& "$PSScriptRoot/generate.ps1" -GameDir $GameDir -Python $Python
& "$PSScriptRoot/build.ps1" -GameDir $GameDir -Jobs $Jobs -Python $Python -ScalarFP:$ScalarFP
$kit="$sdk/private/classic-kit/ports"
$files=[ordered]@{
    'Skyrim.sh'="$PSScriptRoot/Skyrim.sh"
    'skyrim/minimum.py'="$PSScriptRoot/minimum.py"
    'skyrim/bin/display_test'="$sdk/game-bin/display_test"
    'skyrim/bin/libdxvk_d3d9.so'="$sdk/game-bin/libdxvk_d3d9.so"
    'skyrim/bin/lb'="$sdk/game-bin/lb"
}
foreach($file in @($files.Keys)){
    $src=$files[$file]
    if($file -like 'skyrim/bin/*'){
        $header=Get-Content -LiteralPath $src -AsByteStream -TotalCount 20
        if([BitConverter]::ToString($header,0,6) -ne '7F-45-4C-46-02-01' -or
            [BitConverter]::ToUInt16($header,18) -ne 183){throw "Expected AArch64 ELF: $src"}
    }
    New-Item -ItemType Directory -Force (Split-Path "$kit/$file") | Out-Null
    if($file -like '*.sh'){
        [IO.File]::WriteAllText("$kit/$file",[IO.File]::ReadAllText($src).Replace("`r`n","`n"))
    }else{Copy-Item -LiteralPath $src -Destination "$kit/$file"}
    $files[$file]="$kit/$file"
}
Write-Output "Private overlay: $kit"
if(!$Device){return}

# The EXE goes directly from the user's installation to their own device.
$files['skyrim/gamedata/TESV_unpacked.exe']="$GameDir/TESV_unpacked.exe"
foreach($file in @($files.Keys)){
    $src=$files[$file]
    $hash=(Get-FileHash -LiteralPath $src).Hash.ToLowerInvariant()
    $old=Invoke-Device "if test -e '$file'; then sha256sum '$file'; fi"
    if($old){
        if(($old -split ' ')[0] -ne $hash){throw "Existing $file differs. Back it up and move it aside before retrying."}
        Write-Output "Already verified $file"
        continue
    }
    $tmp="$file.$([guid]::NewGuid()).tmp"
    scp -O @opts $src "${Device}:$ports/$tmp"
    if($LASTEXITCODE){throw "Copy failed: $tmp"}
    Invoke-Device "echo '$hash  $tmp' | sha256sum -c -; test ! -e '$file'; mv '$tmp' '$file'; echo '$hash  $file' | sha256sum -c -"
}


# Ask the loader to resolve dependencies without starting lb or switching drivers.
Invoke-Device 'cd skyrim; rt=$(sh /data/store/apps/peel3ds/runtime/vulkan.sh pick); test -s "$rt/lib/libmali.so.1"; test -s "$rt/lib/mali.json"; LD_LIBRARY_PATH="$PWD/bin:$rt/lib" /lib/ld-linux-aarch64.so.1 --list bin/lb >/dev/null'
Write-Output 'Verified lb shared libraries with Peel3DS'
