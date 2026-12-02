# GRIFFON : déploie la dernière compilation dans un nouveau dossier griffon-app-N et met
# le lanceur stable à jour. Griffon (s'il est ouvert) propose alors « Mettre à jour ».
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File deployer_griffon.ps1
#   options : -Build <dossier _build>  -Racine <dossier des versions, I:\GRIFFON par défaut>
#
# Rien n'est écrasé : chaque version a son propre dossier. Seules les 2 dernières sont gardées
# (sauf une version encore ouverte). Pour revenir en arrière, renommer ou supprimer le dossier
# de la version la plus récente.
param(
  [string]$Build = (Join-Path $PSScriptRoot '..\src\_build'),
  [string]$Racine = 'I:\GRIFFON'
)
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path $Build).Path

foreach ($f in @('griffon.exe', 'corelib.dll', 'lanceur-griffon.exe')) {
  if (-not (Test-Path (Join-Path $Build $f))) { throw "Compilation incomplète : $f manque dans $Build" }
}

# 0. Numéro de version de Griffon (src/core/griffon_version.h)
$entete = Join-Path $PSScriptRoot '..\src\core\griffon_version.h'
$version = $null
if ((Get-Content -Raw -Path $entete) -match '#define\s+GRIFFON_VERSION\s+"([0-9][0-9A-Za-z.\-]*)"') { $version = $Matches[1] }
if (-not $version) { throw "GRIFFON_VERSION introuvable dans $entete" }

# 1. Numéro de dossier suivant
$max = 0
$dernier = $null
Get-ChildItem -Path $Racine -Directory | ForEach-Object {
  if ($_.Name -match '^griffon-app(?:-(\d{1,6}))?$') {
    $n = if ($Matches[1]) { [int]$Matches[1] } else { 1 }
    if ($n -gt $max) { $max = $n; $dernier = $_.FullName }
  }
}
if ($dernier) {
  $fichierVersion = Join-Path $dernier 'griffon-version.txt'
  if ((Test-Path $fichierVersion) -and ((Get-Content -Raw $fichierVersion).Trim() -eq $version)) {
    throw "La version $version est déjà déployée ($dernier). Incrémente GRIFFON_VERSION dans src\core\griffon_version.h puis recompile."
  }
}
$num = $max + 1
$cible = Join-Path $Racine "griffon-app-$num"
Write-Host "=== Déploiement de Griffon $version dans $cible ==="

# 2. Copie, avec un marqueur posé AVANT et retiré APRÈS : tant qu'il est là, ni Griffon ni le
#    lanceur ne considèrent ce dossier comme une version prête
New-Item -ItemType Directory -Path $cible | Out-Null
$marqueur = Join-Path $cible 'deploiement-en-cours.txt'
Set-Content -Path $marqueur -Value "Copie en cours $(Get-Date -Format s)"
robocopy $Build $cible /E /XF *.pdb *.obj *.lib *.exp *.ilk lanceur-griffon.exe deploiement-en-cours.txt /XD libs /R:2 /W:1 /NFL /NDL /NP /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw "Copie en échec (robocopy $LASTEXITCODE). Le dossier $cible reste marqué incomplet." }
if (-not (Test-Path (Join-Path $cible 'griffon.exe'))) { throw "griffon.exe absent de $cible" }
[IO.File]::WriteAllText((Join-Path $cible 'griffon-version.txt'), $version)
Copy-Item (Join-Path $PSScriptRoot 'MENTIONS_LEGALES.txt') $cible -Force
Copy-Item (Join-Path $PSScriptRoot '..\LICENSE') (Join-Path $cible 'LICENSE.txt') -Force
Remove-Item $marqueur

# 3. Lanceur stable à la racine (il ne tourne que quelques secondes, on réessaie si besoin)
$lanceur = Join-Path $Racine 'lanceur-griffon.exe'
$ok = $false
for ($i = 0; $i -lt 10 -and -not $ok; $i++) {
  try { Copy-Item (Join-Path $Build 'lanceur-griffon.exe') $lanceur -Force; $ok = $true } catch { Start-Sleep -Seconds 1 }
}
if (-not $ok) { Write-Warning "Lanceur non remplacé (en cours d'utilisation ?) : l'ancien reste en place." }

# 4. Raccourcis GRIFFON (dossier des versions + Bureau) -> lanceur. Une fois faits, ils ne
#    bougent plus. On ne touche qu'aux raccourcis qui visent déjà Griffon.
$ws = New-Object -ComObject WScript.Shell
$raccourcis = @(Join-Path $Racine 'GRIFFON.lnk')
$bureau = [Environment]::GetFolderPath('Desktop')
if ($bureau) { $raccourcis += Get-ChildItem -Path $bureau -Filter '*.lnk' -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName } }
foreach ($lnkPath in $raccourcis) {
  try {
    $existe = Test-Path $lnkPath
    $lnk = $ws.CreateShortcut($lnkPath)
    $vise = $lnk.TargetPath
    $estGriffon = (-not $existe) -or ($vise -like "$Racine\griffon-app*\griffon.exe") -or ($vise -eq $lanceur)
    if (-not $estGriffon -or $vise -eq $lanceur) { continue }
    $lnk.TargetPath = $lanceur
    $lnk.Arguments = ''
    $lnk.WorkingDirectory = $Racine
    $lnk.IconLocation = "$lanceur,0"
    $lnk.Description = 'Griffon, éditeur de scénario, par Paradoxal'
    $lnk.Save()
    Write-Host "Raccourci $lnkPath -> $lanceur"
  } catch {
    Write-Warning "Raccourci $lnkPath non modifié ($($_.Exception.Message)). Faites-le pointer à la main sur $lanceur."
  }
}

# 5. Ménage : on ne garde que les 2 dernières versions (la nouvelle et la précédente, pour
#    revenir en arrière). Une version encore ouverte n'est jamais supprimée : elle le sera au
#    déploiement suivant.
$garder = 2
$ouverts = @(Get-CimInstance Win32_Process -Filter "Name='griffon.exe'" -ErrorAction SilentlyContinue |
  ForEach-Object { $_.ExecutablePath } | Where-Object { $_ })
$versions = @(Get-ChildItem -Path $Racine -Directory | ForEach-Object {
  if ($_.Name -match '^griffon-app(?:-(\d{1,6}))?$') {
    [pscustomobject]@{ N = $(if ($Matches[1]) { [int]$Matches[1] } else { 1 }); Dir = $_ }
  }
} | Sort-Object N -Descending)
foreach ($v in ($versions | Select-Object -Skip $garder)) {
  $chemin = $v.Dir.FullName
  if ($ouverts | Where-Object { $_ -like "$chemin\*" }) {
    Write-Host "Ancienne version gardée pour l'instant (Griffon y est ouvert) : $chemin"
    continue
  }
  try {
    Remove-Item -LiteralPath $chemin -Recurse -Force
    Write-Host "Ancienne version supprimée : $chemin"
  } catch {
    Write-Warning "Impossible de supprimer $chemin ($($_.Exception.Message))"
  }
}

Write-Host "=== Griffon $version prête. Dans Griffon : « Mettre à jour » (proposé tout seul sous 30 s). ==="
