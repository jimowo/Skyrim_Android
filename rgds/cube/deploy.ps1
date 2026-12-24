param([Parameter(Mandatory)][string]$Device,[string]$Key="$HOME/.ssh/rgds")
$ErrorActionPreference='Stop'
$kit=Resolve-Path "$PSScriptRoot/../../../rgds-sdk/cube-kit/ports"
$opts=@('-i',$Key,'-o','BatchMode=yes','-o','ConnectTimeout=6','-o','StrictHostKeyChecking=yes')
$files='skyrim-cube/cube','skyrim-cube/libdxvk_d3d9.so','Skyrim Cube.sh'
ssh @opts $Device 'test -r /data/store/apps/peel3ds/runtime/vulkan.sh && test -d /roms/ports && test ! -e /run/peel-gpu && mkdir -p /roms/ports/skyrim-cube'
if($LASTEXITCODE){throw 'Check Peel3DS, Ports and active GPU owner'}
foreach($file in $files){
    $dst=if($file.StartsWith('skyrim-cube/')){'/roms/ports/skyrim-cube/'}else{'/roms/ports/'}
    scp -O @opts "$kit/$file" "${Device}:$dst"
    if($LASTEXITCODE){throw "copy failed $file"}
    $hash=(Get-FileHash "$kit/$file").Hash
    $result=ssh @opts $Device "sha256sum '/roms/ports/$file'"
    if($LASTEXITCODE -or ($result -split ' ')[0] -ne $hash){throw "checksum failed $file"}
    Write-Output "Verified $file"
}
