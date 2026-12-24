function Get-ClassicInput($GameDir,$File) {
    if($GameDir -and (Test-Path -LiteralPath "$GameDir/$File" -PathType Leaf)){
        return (Get-Item -LiteralPath "$GameDir/$File").FullName
    }
    if($File -in 'd3dx9_42.dll','X3DAudio1_7.dll'){return "$env:WINDIR/SysWOW64/$File"}
    return "$GameDir/$File"
}

function Test-GeneratedModule($GenDir,$Name,$Hash) {
    $stamp="$GenDir/$Name.sha256"
    if(!(Test-Path -LiteralPath $stamp -PathType Leaf) -or
        ([string](Get-Content -LiteralPath $stamp -Raw)).Trim() -ne $Hash){return $false}
    # Match tools/lift.py defaults and reject stale extra chunks picked up by CMake.
    $count=if($Name -eq 'exe'){64}else{24}
    $parts=@(Get-ChildItem -LiteralPath $GenDir -File -Filter "${Name}_*.c")
    if($parts.Count -ne $count+1){return $false}
    $expected=@("funcs_$Name.h","${Name}_table.c")
    for($i=0;$i -lt $count;$i++){$expected+=('{0}_{1:D2}.c' -f $Name,$i)}
    foreach($file in $expected){
        if(!(Get-Item -LiteralPath "$GenDir/$file" -ErrorAction SilentlyContinue).Length){return $false}
    }
    return $true
}
