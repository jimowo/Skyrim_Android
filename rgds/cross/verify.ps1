param([Parameter(Mandatory)][string]$Device,[string]$Key="$HOME/.ssh/rgds")
$ErrorActionPreference='Stop'
$sdk=Resolve-Path "$PSScriptRoot/../../../rgds-sdk"
$opts=@('-i',$Key,'-o','BatchMode=yes','-o','ConnectTimeout=6','-o','StrictHostKeyChecking=yes')
$dir=ssh @opts $Device 'mktemp -d /tmp/rgds-arm64-XXXXXX'
if($LASTEXITCODE -or $dir -notmatch '^/tmp/rgds-arm64-[a-zA-Z0-9]{6}$'){throw 'SSH temp directory failed'}
try {
    scp -O @opts "$sdk/sky/skydream_host_smoke" "$sdk/current-dxvk.so" "$sdk/sky-dxvk.so" "$PSScriptRoot/verify.sh" "${Device}:$dir/"
    if($LASTEXITCODE){throw 'copy failed'}
    ssh @opts $Device "cd $dir && sh verify.sh"
    if($LASTEXITCODE){throw 'device test failed'}
} finally {
    ssh @opts $Device "cd $dir && rm -f verify.sh skydream_host_smoke current-dxvk.so sky-dxvk.so *_d3d9.log && rmdir $dir"
}
