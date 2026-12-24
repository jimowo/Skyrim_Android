param([string]$GameDir,[switch]$DirectXOnly,[switch]$LibrariesOnly,[string]$Python="$HOME/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe")
$ErrorActionPreference='Stop'
. "$PSScriptRoot/modules.ps1"
if($env:LIFT_FILES){throw 'Unset LIFT_FILES to use the RGDS module layout'}
$sdk=Resolve-Path "$PSScriptRoot/../../../rgds-sdk"
$tools=Resolve-Path "$PSScriptRoot/../../tools"
$env:PYTHONPATH="$sdk/tools"
$env:PYTHONUTF8='1'
$env:LIFT_GAME='skyrim'
$gen="$sdk/private/gen"
New-Item -ItemType Directory -Force $gen,"$sdk/private/analysis" | Out-Null
$modules=@(
    @{name='x3da'; file='X3DAudio1_7.dll';base='0A000000'}
    @{name='d3dx9';file='d3dx9_42.dll';base='08000000'}
)
if(!$DirectXOnly){
    if(!$GameDir){throw 'Provide -GameDir or -DirectXOnly'}
    if(!(Test-Path -LiteralPath "$GameDir/binkw32.dll" -PathType Leaf)){throw 'Missing binkw32.dll'}
    $modules+=@{name='bink';file='binkw32.dll';base='09000000'}
    if(!$LibrariesOnly){
        & "$PSScriptRoot/check.ps1" -GameDir $GameDir -InputsOnly
        $modules+=@{name='exe';file='TESV_unpacked.exe';base=$null}
    }
}
foreach($module in $modules){
    $name=$module.name
    $file=$module.file
    $src=Get-ClassicInput $GameDir $file
    $src=(Resolve-Path -LiteralPath $src).Path
    $json="$sdk/private/analysis/$name.json"
    $hash=(Get-FileHash -LiteralPath $src).Hash
    if(Test-GeneratedModule $gen $name $hash){continue}
    if(Test-Path -LiteralPath "$gen/$name.sha256"){Remove-Item -LiteralPath "$gen/$name.sha256"}
    $extra=@()
    if($module.base){$extra+=$module.base}
    & $Python "$tools/discover.py" $src $json @extra
    if($LASTEXITCODE){throw "discovery failed $name"}
    & $Python "$tools/lift.py" $src $json $gen $name @extra
    if($LASTEXITCODE){throw "generation failed $name"}
    Set-Content "$gen/$name.sha256" $hash
}
