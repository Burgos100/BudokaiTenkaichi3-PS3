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
$es = (Get-UICulture).TwoLetterISOLanguageName -eq 'es'
function Di($a, $b) { if ($es) { $a } else { $b } }
$ErrorActionPreference = 'Stop'
$juego = Join-Path $env:BT3_AQUI 'GAMES\BT3-Online\PS3_GAME\USRDIR'
$iso = $env:BT3_ISO
$montada = $false
$rc = 1
try {
    if (-not (Test-Path -LiteralPath "$juego\EBOOT.BIN")) { throw (Di 'No encuentro la carpeta GAMES junto a este archivo. Descomprime todo el zip primero.' 'The GAMES folder is not next to this file. Unpack the whole zip first.') }
    if (-not $iso) {
        Add-Type -AssemblyName System.Windows.Forms
        $d = New-Object Windows.Forms.OpenFileDialog
        $d.Title = Di 'Elige tu ISO de Budokai Tenkaichi 3 (USA)' 'Choose your image of Budokai Tenkaichi 3 (USA)'; $d.Filter = 'ISO|*.iso'
        if ($d.ShowDialog() -ne 'OK') { throw (Di 'No elegiste ninguna ISO.' 'No image was chosen.') }
        $iso = $d.FileName
    }
    Write-Host (Di 'Abriendo la ISO...' 'Opening the image...')
    if (-not (Get-DiskImage -ImagePath $iso).Attached) { [void](Mount-DiskImage -ImagePath $iso -Access ReadOnly); $montada = $true }
    $letra = (Get-DiskImage -ImagePath $iso | Get-Volume).DriveLetter
    if (-not $letra) { throw (Di 'Windows no pudo abrir la ISO.' 'Windows could not open the image.') }
    $disco = "${letra}:"
    foreach ($f in 'SLUS_216.78', 'BIN\DBZP.BIN', 'DATA\PZS3US0.AFS', 'DATA\PZS3US1.AFS', 'DATA\PZS3US2.AFS') {
        if (-not (Test-Path -LiteralPath "$disco\$f")) { throw (Di "Esta ISO no sirve: le falta $f. Tiene que ser Budokai Tenkaichi 3 de PS2, version USA (o una traducida hecha sobre ella)." "This image will not do: it has no $f. It has to be Budokai Tenkaichi 3 for PS2, USA version (or a translation made from it).") }
    }
    $datos = "$juego\bt3-usa"
    $lista = @(Get-Item -LiteralPath "$disco\SLUS_216.78", "$disco\BIN\DBZP.BIN") + @(Get-ChildItem -LiteralPath "$disco\DATA" -File)
    $total = ($lista | Measure-Object Length -Sum).Sum
    $hay = (Get-ChildItem -LiteralPath $datos -Recurse -File -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
    $libre = (New-Object IO.DriveInfo ([IO.Path]::GetPathRoot($juego))).AvailableFreeSpace
    if ($libre + $hay -lt $total + 50MB) { throw ((Di 'Falta espacio: se necesitan {0:N1} GB libres.' 'Not enough room: {0:N1} GB free are needed.') -f ($total / 1GB)) }
    $n = 0
    foreach ($f in $lista) {
        $n++
        $a = Join-Path $datos $f.FullName.Substring(3)
        [void](New-Item -ItemType Directory -Force (Split-Path $a))
        Write-Host ((Di "Copiando {0} de {1}: {2} ({3:N0} MB)" "Copying {0} of {1}: {2} ({3:N0} MB)") -f $n, $lista.Count, $f.Name, ($f.Length / 1MB))
        Copy-Item -LiteralPath $f.FullName -Destination $a -Force
        (Get-Item -LiteralPath $a).IsReadOnly = $false
        if ((Get-Item -LiteralPath $a).Length -ne $f.Length) { throw (Di "$($f.Name) quedo a medias." "$($f.Name) was not copied whole.") }
    }
    Write-Host ''
    Write-Host (Di 'LISTO. Copia la carpeta GAMES a la raiz del pendrive (FAT32) y abrela con webMAN.' 'DONE. Copy the GAMES folder to the root of the USB drive (FAT32) and open it with webMAN.') -ForegroundColor Green
    $rc = 0
} catch {
    Write-Host ''
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
} finally {
    if ($montada) { [void](Dismount-DiskImage -ImagePath $iso) }
}
exit $rc
