# One run of a build in RPCS3 with nobody at the pads: log and pictures in port\build\pruebas\runs\<label>.
#   pwsh port/ps3/dev/pruebas/probar.ps1 -Build base -Label b720 -Set "scene_height=720,fps60=1" [-Seconds 50] [-Rpcs3 E:\Emuladores\RPCS3]
# -Build: a folder of port\build\pruebas with EBOOT.BIN and EBOOT.BIN.dat, or 'ultima': the one build.sh just made.
# -Pads: a test_pads.txt input script for this run.
param([Parameter(Mandatory)][string]$Build, [Parameter(Mandatory)][string]$Label, [string]$Set, [int]$Seconds = 50, [string]$Rpcs3 = 'E:\Emuladores\RPCS3', [string]$Pads)
$ErrorActionPreference = 'Stop'
$port = (Resolve-Path "$PSScriptRoot\..\..\..").Path; $p = "$port\build\pruebas"; $out = "$p\runs\$Label"
$keep = "$p\ultima"
$padPath = "$Rpcs3\dev_hdd0\game\BT3P00001\USRDIR\test_pads.txt"
$padCreated = $false
if ($Build -eq 'ultima') { New-Item -ItemType Directory -Force $keep | Out-Null; Copy-Item "$port\build\ps3\EBOOT.BIN", "$port\build\ps3\EBOOT.BIN.dat" $keep -Force }
Copy-Item "$p\$Build\EBOOT.BIN", "$p\$Build\EBOOT.BIN.dat" "$port\build\ps3\" -Force
try {
    if ($Pads) {
        if (Get-Process rpcs3 -ErrorAction SilentlyContinue) { throw 'RPCS3 ya está abierto' }
        $inputBytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Pads).Path)
        $padFile = [IO.File]::Open($padPath, [IO.FileMode]::CreateNew)
        $padCreated = $true
        try { $padFile.Write($inputBytes, 0, $inputBytes.Length) } finally { $padFile.Dispose() }
        $Set = if ($Set) { "$Set,test_pads=1" } else { 'test_pads=1' }
    }
    pwsh -NoProfile -File "$port\ps3\dev\run.ps1" -Rpcs3 $Rpcs3 -Seconds $Seconds -Config "$p\rpcs3.yml" -Set "test_demo=1,frame_skip=0,test_console_log=1,test_stderr_log=1,test_size_turn=0$(if ($Set) { ",$Set" })"
    if ($LASTEXITCODE -ne 0) { throw "RPCS3 terminó con código $LASTEXITCODE" }
} finally {
    if ($padCreated) { Remove-Item -LiteralPath $padPath }
    if (Test-Path "$keep\EBOOT.BIN") { Copy-Item "$keep\EBOOT.BIN", "$keep\EBOOT.BIN.dat" "$port\build\ps3\" -Force } # package.sh takes the last build from here
}
if (Test-Path $out) { Remove-Item "$out\frame_*.bmp", "$out\bt3log.txt" -ErrorAction SilentlyContinue }
New-Item -ItemType Directory -Force $out | Out-Null
Copy-Item "$port\build\run\bt3log.txt" $out
Copy-Item "$port\build\run\frame_*.bmp" $out -ErrorAction SilentlyContinue
"$Label ($Build): $(@(Get-ChildItem "$out\frame_*.bmp").Count) capturas en $out"
