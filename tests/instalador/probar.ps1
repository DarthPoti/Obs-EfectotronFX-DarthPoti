# EfectotronFX by DarthPoti - prueba del instalador en Windows (CI). Copyright (C) 2026 DarthPoti. GPL-3.0-or-later
$ErrorActionPreference = 'Stop'
$raiz = (Get-Location).Path
$w = Join-Path $raiz 'prueba'; New-Item -ItemType Directory -Force $w | Out-Null
$informe = Join-Path $w 'resultado.txt'
$fallos = 0
function Nota($t) { Write-Host $t; Add-Content $informe $t }
function Comprobar($ok, $texto) {
  if ($ok) { Nota "OK    $texto" } else { Nota "FALLO $texto"; $script:fallos++ }
}

# --- 1) el instalador que se va a publicar (artefacto del trabajo «windows»)
$exe = (Get-ChildItem "$raiz\paquete" -Recurse -Filter '*-instalador.exe' | Select-Object -First 1).FullName
if (-not $exe) { throw 'no está el instalador en paquete\' }
Nota "Instalador: $(Split-Path $exe -Leaf)"

# --- 2) OBS 32 y 33 reales (zips oficiales)
function BajarOBS($mayor) {
  $tag = (gh release list -R obsproject/obs-studio --limit 80 --json tagName,isPrerelease | ConvertFrom-Json |
          Where-Object { -not $_.isPrerelease -and $_.tagName -like "$mayor.*" } | Select-Object -First 1).tagName
  $assets = (gh release view $tag -R obsproject/obs-studio --json assets | ConvertFrom-Json).assets |
            Where-Object { $_.name -like '*Windows*.zip' -and $_.name -notlike '*PDB*' -and $_.name -notlike '*arm64*' }
  $a = $assets | Select-Object -First 1
  gh release download $tag -R obsproject/obs-studio -p $a.name -D $w --clobber
  $dest = "$w\obs$mayor"
  Expand-Archive "$w\$($a.name)" -DestinationPath $dest -Force
  $obs = (Get-ChildItem $dest -Recurse -Filter obs64.exe | Select-Object -First 1).Directory.Parent.Parent.FullName
  Nota "OBS $mayor = $tag ($($a.name)) en $obs"
  return $obs
}
$obs32 = BajarOBS 32
$obs33 = BajarOBS 33

$pd = Join-Path $env:ProgramData 'obs-studio\plugins\efectotronfx'
$clave = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\EfectotronFX'
$clave32 = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\EfectotronFX'

function OBSRegistro($dir) {
  New-Item -Force 'HKLM:\SOFTWARE\OBS Studio' | Out-Null
  Set-ItemProperty 'HKLM:\SOFTWARE\OBS Studio' -Name '(default)' -Value $dir
}
function CopiaVieja($dir) {
  # como dejaban las cosas los instaladores antiguos: EfectotronFX y, al lado, otro plugin (Clipatron)
  New-Item -ItemType Directory -Force "$dir\obs-plugins\64bit", "$dir\data\obs-plugins\efectotronfx" | Out-Null
  foreach ($f in 'efectotronfx.dll','clipatron.dll') { Set-Content "$dir\obs-plugins\64bit\$f" 'viejo' }
  Set-Content "$dir\data\obs-plugins\efectotronfx\viejo.ini" 'viejo'
  New-Item -Force $clave32 | Out-Null; Set-ItemProperty $clave32 -Name DisplayName -Value 'EfectotronFX viejo'
}
function Instalar($opciones) {
  $p = Start-Process $exe -ArgumentList $opciones -Wait -PassThru
  Nota "instalador $opciones -> código $($p.ExitCode)"
}
function Desinstalar($dir) {
  $p = Start-Process "$dir\desinstalar-efectotronfx.exe" -ArgumentList '/S' -Wait -PassThru
  for ($i = 0; $i -lt 60 -and (Test-Path "$dir\efectotronfx.dll"); $i++) { Start-Sleep 1 }
  Start-Sleep 3
}

Nota "`n== A) OBS 33 normal, encima de una instalación antigua"
OBSRegistro $obs33; CopiaVieja $obs33
Instalar '/S'
Comprobar (Test-Path "$pd\efectotronfx.dll") 'módulo en la ruta nueva (ProgramData\...\efectotronfx\efectotronfx.dll)'
Comprobar (Test-Path "$pd\data\locale") 'datos en ...\efectotronfx\data'
Comprobar (-not (Test-Path "$pd\bin")) 'sin copia bin\64bit (OBS 33 no la necesita)'
Comprobar (-not (Test-Path "$obs33\obs-plugins\64bit\efectotronfx.dll")) 'copia antigua de efectotronfx.dll borrada'
Comprobar (-not (Test-Path "$obs33\data\obs-plugins\efectotronfx")) 'datos antiguos borrados'
Comprobar (Test-Path "$obs33\obs-plugins\64bit\clipatron.dll") 'Clipatron antiguo intacto'
Comprobar (-not (Test-Path $clave32)) 'entrada vieja de Programas (32 bits) quitada'
Comprobar (Test-Path $clave) 'entrada nueva de Programas'
$ini = Get-Content "$pd\codepoti-instalacion.ini" -Raw; Nota $ini
Comprobar ($ini -match 'obs_mayor=33') 'detecta OBS 33'

Nota "`n== B) Desinstalar"
Desinstalar $pd
Comprobar (-not (Test-Path $pd)) 'carpeta del plugin borrada'
Comprobar (-not (Test-Path $clave)) 'entrada de Programas borrada'

Nota "`n== C) OBS 32 normal"
OBSRegistro $obs32
Instalar '/S'
Comprobar (Test-Path "$pd\efectotronfx.dll") 'ruta nueva (para cuando actualice a OBS 33/34)'
Comprobar (Test-Path "$pd\bin\64bit\efectotronfx.dll") 'copia bin\64bit (la que carga OBS 32)'
Comprobar ((Get-Content "$pd\codepoti-instalacion.ini" -Raw) -match 'obs_mayor=32') 'detecta OBS 32'

Nota "`n== D) Actualiza a OBS 33 y vuelve a instalar (siguiente versión del plugin)"
OBSRegistro $obs33
Instalar '/S'
Comprobar (-not (Test-Path "$pd\bin")) 'quita la copia bin\64bit sobrante'
Comprobar (Test-Path "$pd\efectotronfx.dll") 'sigue en la ruta nueva'
Desinstalar $pd

Nota "`n== E) OBS 32 portátil"
CopiaVieja $obs32
Instalar "/S /PORTATIL=$obs32"
Comprobar (Test-Path "$obs32\plugins\efectotronfx\efectotronfx.dll") 'ruta nueva del portátil (<OBS>\plugins\efectotronfx)'
Comprobar (Test-Path "$obs32\obs-plugins\64bit\efectotronfx.dll") 'copia en obs-plugins\64bit (la que carga OBS 32 portátil)'
Comprobar ((Get-Content "$obs32\obs-plugins\64bit\efectotronfx.dll" -Raw) -notmatch 'viejo') 'la copia antigua se ha sustituido por la nueva'
Comprobar (-not (Test-Path "$pd\efectotronfx.dll")) 'no toca ProgramData en modo portátil'
Desinstalar "$obs32\plugins\efectotronfx"
Comprobar (-not (Test-Path "$obs32\plugins\efectotronfx")) 'desinstalar portátil: carpeta nueva borrada'
Comprobar (-not (Test-Path "$obs32\obs-plugins\64bit\efectotronfx.dll")) 'desinstalar portátil: copia obs-plugins borrada'
Comprobar (Test-Path "$obs32\obs-plugins\64bit\clipatron.dll") 'desinstalar portátil: Clipatron intacto'

Nota "`n== F) OBS 33 portátil"
Instalar "/S /PORTATIL=$obs33"
Comprobar (Test-Path "$obs33\plugins\efectotronfx\efectotronfx.dll") 'ruta nueva del portátil'
Comprobar (-not (Test-Path "$obs33\obs-plugins\64bit\efectotronfx.dll")) 'sin copia antigua en OBS 33 portátil'


Nota "`n== G) Abrir OBS de verdad y mirar su registro"
# EfectotronFX instalado para OBS 32 (ruta nueva + copia bin\64bit). OBS 33 debe cargar la nueva y saltarse la otra;
# OBS 32 debe cargar la de bin\64bit. Si OBS no arranca (sin GPU) solo se anota; si arranca, el plugin tiene que cargar.
OBSRegistro $obs32
Instalar '/S'
$cfg = Join-Path $env:APPDATA 'obs-studio'
New-Item -ItemType Directory -Force $cfg | Out-Null
foreach ($f in 'global.ini','user.ini') { Set-Content (Join-Path $cfg $f) "[General]`r`nFirstRun=false`r`nEnableAutoUpdates=false`r`n" }
function AbrirOBS($dir, $nombre) {
  $logs = Join-Path $cfg 'logs'
  if (Test-Path $logs) { Remove-Item "$logs\*" -Force -ErrorAction SilentlyContinue }
  # sin aviso de «cierre inesperado» (el OBS anterior se cerró a la fuerza)
  Remove-Item (Join-Path $cfg '.sentinel') -Recurse -Force -ErrorAction SilentlyContinue
  $p = Start-Process "$dir\bin\64bit\obs64.exe" -WorkingDirectory "$dir\bin\64bit" -ArgumentList '--disable-updater','--disable-shutdown-check','--minimize-to-tray' -PassThru
  Start-Sleep 45
  $null = $p.CloseMainWindow(); Start-Sleep 5
  Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
  Start-Sleep 2
  $log = Get-ChildItem $logs -Filter *.txt -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1
  if (-not $log) { Nota "$nombre : sin registro (OBS no llegó a arrancar en este equipo sin GPU)"; return }
  Copy-Item $log.FullName (Join-Path $w "registro-$nombre.txt")
  $lineas = Select-String -Path $log.FullName -Pattern 'efectotronfx' -SimpleMatch | ForEach-Object { $_.Line }
  Nota "$nombre : líneas con efectotronfx en el registro:"
  $lineas | ForEach-Object { Nota "   $_" }
  $malas = $lineas | Where-Object { $_ -match 'not loaded|Failed|error' -and $_ -notmatch 'Skipping legacy' }
  Comprobar ([bool]$lineas -and -not $malas) "$nombre carga EfectotronFX"
}
try { AbrirOBS $obs32 'obs32' } catch { Nota "obs32: $_" }
try { AbrirOBS $obs33 'obs33' } catch { Nota "obs33: $_" }

Nota "`nFallos: $fallos"
if ($fallos -gt 0) { exit 1 }
