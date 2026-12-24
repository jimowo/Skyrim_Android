param([Parameter(Mandatory)][string]$GameDir,[string]$GenDir="$PSScriptRoot/../../../rgds-sdk/private/gen",[switch]$InputsOnly)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/modules.ps1"
$GameDir=(Resolve-Path -LiteralPath $GameDir).Path
$issues=@()
$inputs=@{exe='TESV_unpacked.exe';d3dx9='d3dx9_42.dll';x3da='X3DAudio1_7.dll';bink='binkw32.dll'}
foreach($file in 'TESV.exe','Data/Skyrim.esm','Data/Skyrim - Meshes.bsa','Data/Skyrim - Textures.bsa','Data/Skyrim - Interface.bsa'){
    if(!(Get-Item -LiteralPath "$GameDir/$file" -ErrorAction SilentlyContinue).Length){$issues+="Missing or empty $GameDir/$file"}
}
if(Test-Path -LiteralPath "$GameDir/TESV.exe" -PathType Leaf){
    $sha=(Get-FileHash -LiteralPath "$GameDir/TESV.exe" -Algorithm SHA1).Hash
    if($sha -notlike 'f39aeceb*'){$issues+="Unexpected TESV.exe ($sha). Expected Steam classic 1.9.32.0.8"}
}
foreach($name in $inputs.Keys){
    $file=$inputs[$name]
    $src=Get-ClassicInput $GameDir $file
    if(!(Test-Path -LiteralPath $src -PathType Leaf)){$issues+="Missing $file";continue}
    $br=[IO.BinaryReader]::new([IO.File]::OpenRead($src))
    try {
        if($br.ReadUInt16() -ne 0x5a4d){throw "Invalid MZ: $file"}
        $br.BaseStream.Position=60
        $br.BaseStream.Position=$br.ReadUInt32()
        if($br.ReadUInt32() -ne 17744 -or $br.ReadUInt16() -ne 332){throw "Not x86 PE: $file"}
        $sections=$br.ReadUInt16()
        $br.BaseStream.Position+=12
        $size=$br.ReadUInt16()
        $table=$br.BaseStream.Position+2+$size
        $br.BaseStream.Position+=2
        if($br.ReadUInt16() -ne 0x10b -or !$sections -or $table+40*$sections -gt $br.BaseStream.Length){throw "Invalid PE32: $file"}
        for($i=0;$i -lt $sections;$i++){
            $br.BaseStream.Position=$table+40*$i
            if([Text.Encoding]::ASCII.GetString($br.ReadBytes(6)) -eq ".bind`0"){throw "Runtime rejects .bind in $file"}
        }
    } finally {$br.Dispose()}
    if(!$InputsOnly){
        if(!(Test-GeneratedModule $GenDir $name (Get-FileHash -LiteralPath $src).Hash)){
            $issues+="Incomplete or mismatched $name in $GenDir. Run generate.ps1 for this input."
        }
    }
}
if($issues){throw ($issues -join "`n")}
Write-Output 'Classic edition input checks passed'
