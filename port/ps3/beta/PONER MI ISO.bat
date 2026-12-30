@echo off
setlocal
title BT3 Online (beta)
set "BT3_AQUI=%~dp0"
set "BT3_BAT=%~f0"
set "BT3_ISO=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t = [IO.File]::ReadAllText($env:BT3_BAT); Invoke-Expression $t.Substring($t.LastIndexOf('#PS1#'))"
set BT3_RC=%errorlevel%
echo.
if not defined BT3_SIN_PAUSA pause
exit /b %BT3_RC%
#PS1#
# Copia los datos de la ISO de cada uno dentro de la carpeta del juego.
$ErrorActionPreference = 'Stop'
$juego = Join-Path $env:BT3_AQUI 'GAMES\BT3-Online\PS3_GAME\USRDIR'
$iso = $env:BT3_ISO
$montada = $false
$rc = 1
try {
    if (-not (Test-Path -LiteralPath "$juego\EBOOT.BIN")) { throw 'No encuentro la carpeta GAMES junto a este archivo. Descomprime todo el zip primero.' }
    if (-not $iso) {
        Add-Type -AssemblyName System.Windows.Forms
        $d = New-Object Windows.Forms.OpenFileDialog
        $d.Title = 'Elige tu ISO de Budokai Tenkaichi 3 (USA)'; $d.Filter = 'ISO|*.iso'
        if ($d.ShowDialog() -ne 'OK') { throw 'No elegiste ninguna ISO.' }
        $iso = $d.FileName
    }
    Write-Host 'Abriendo la ISO...'
    if (-not (Get-DiskImage -ImagePath $iso).Attached) { [void](Mount-DiskImage -ImagePath $iso -Access ReadOnly); $montada = $true }
    $letra = (Get-DiskImage -ImagePath $iso | Get-Volume).DriveLetter
    if (-not $letra) { throw 'Windows no pudo abrir la ISO.' }
    $disco = "${letra}:"
    foreach ($f in 'SLUS_216.78', 'BIN\DBZP.BIN', 'DATA\PZS3US0.AFS', 'DATA\PZS3US1.AFS', 'DATA\PZS3US2.AFS') {
        if (-not (Test-Path -LiteralPath "$disco\$f")) { throw "Esta ISO no sirve: le falta $f. Tiene que ser Budokai Tenkaichi 3 de PS2, version USA (o una traducida hecha sobre ella)." }
    }
    $datos = "$juego\bt3-usa"
    $lista = @(Get-Item -LiteralPath "$disco\SLUS_216.78", "$disco\BIN\DBZP.BIN") + @(Get-ChildItem -LiteralPath "$disco\DATA" -File)
    $total = ($lista | Measure-Object Length -Sum).Sum
    $hay = (Get-ChildItem -LiteralPath $datos -Recurse -File -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
    $libre = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($juego))).AvailableFreeSpace
    if ($libre + $hay -lt $total + 50MB) { throw ('Falta espacio: se necesitan {0:N1} GB libres.' -f ($total / 1GB)) }
    $n = 0
    foreach ($f in $lista) {
        $n++
        $a = Join-Path $datos $f.FullName.Substring(3)
        [void](New-Item -ItemType Directory -Force (Split-Path $a))
        Write-Host ("Copiando {0} de {1}: {2} ({3:N0} MB)" -f $n, $lista.Count, $f.Name, ($f.Length / 1MB))
        Copy-Item -LiteralPath $f.FullName -Destination $a -Force
        (Get-Item -LiteralPath $a).IsReadOnly = $false
        if ((Get-Item -LiteralPath $a).Length -ne $f.Length) { throw "$($f.Name) quedo a medias." }
    }
    Write-Host ''
    Write-Host 'LISTO. Copia la carpeta GAMES a la raiz del pendrive (FAT32) y abrela con webMAN.' -ForegroundColor Green
    $rc = 0
} catch {
    Write-Host ''
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
} finally {
    if ($montada) { [void](Dismount-DiskImage -ImagePath $iso) }
}
exit $rc
