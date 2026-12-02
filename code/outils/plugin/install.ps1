#requires -Version 5.1
<#
  Installe le plugin Tamagoshi dans un projet derive de montre206.

    .\plugin\install.ps1 -Project C:\Herve\Download\esp32\ma-montre

  Le script :
    1. copie components\tamagoshi dans le projet ;
    2. ajoute la dependance au composant dans main/CMakeLists.txt ;
    3. ajoute l'include et l'installation de l'app dans main/main.cpp ;
    4. ajoute le bloc Bluetooth + GIF dans sdkconfig.defaults.

  Il ne touche pas au sdkconfig existant : voir la fin du message.
#>
param(
    [Parameter(Mandatory = $true)]
    [string]$Project,
    [string]$Source = (Join-Path $PSScriptRoot '..\components\tamagoshi')
)

$ErrorActionPreference = 'Stop'

function Write-Step($msg) { Write-Host "==> $msg" -ForegroundColor Cyan }
function Write-Warn($msg) { Write-Host "    ! $msg" -ForegroundColor Yellow }

$Project = (Resolve-Path $Project).Path
$Source = (Resolve-Path $Source).Path

$mainCpp = Join-Path $Project 'main\main.cpp'
$mainCmake = Join-Path $Project 'main\CMakeLists.txt'
$defaults = Join-Path $Project 'sdkconfig.defaults'

foreach ($f in @($mainCpp, $mainCmake)) {
    if (-not (Test-Path $f)) {
        throw "Projet inattendu : $f introuvable."
    }
}

# 1. copie du composant
Write-Step "copie du composant vers $Project\components\tamagoshi"
$dest = Join-Path $Project 'components\tamagoshi'
if (Test-Path $dest) {
    Write-Warn 'components\tamagoshi existe deja : remplacement du code, pet.gif conserve'
    $keepGif = Join-Path $dest 'pet.gif'
    $tmpGif = $null
    if (Test-Path $keepGif) {
        $tmpGif = Join-Path $env:TEMP 'tama-pet-keep.gif'
        Copy-Item $keepGif $tmpGif -Force
    }
    Remove-Item $dest -Recurse -Force
    robocopy $Source $dest /E /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($tmpGif) {
        Copy-Item $tmpGif (Join-Path $dest 'pet.gif') -Force
        Remove-Item $tmpGif -Force
        & python (Join-Path $dest 'tools\pet_gif.py') (Join-Path $dest 'pet.gif')
    }
} else {
    robocopy $Source $dest /E /NFL /NDL /NJH /NJS /NP | Out-Null
}

# 2. CMakeLists du main
#
# On ajoute le dossier d'en-tetes, PAS un REQUIRES : ajouter une dependance
# a un composant restreint la liste des dependances du main, ce qui casse
# des en-tetes systeme (esp_flash.h, spi_flash) tant que celles-ci ne sont
# pas toutes declarees. INCLUDE_DIRS ne touche pas aux dependances.
Write-Step 'dossier d''en-tetes dans main/CMakeLists.txt'
$cm = Get-Content $mainCmake -Raw
if ($cm -match 'tamagoshi') {
    Write-Warn 'deja present'
} elseif ($cm -match 'INCLUDE_DIRS') {
    $cm = $cm -replace 'INCLUDE_DIRS\s+([^\r\n\)]*)',
        'INCLUDE_DIRS $1 "../components/tamagoshi/include"'
    Set-Content -Path $mainCmake -Value $cm -NoNewline
} else {
    $idx = $cm.LastIndexOf(')')
    if ($idx -lt 0) { throw 'idf_component_register introuvable.' }
    $cm = $cm.Substring(0, $idx) + "    INCLUDE_DIRS `"../components/tamagoshi/include`"`r`n" +
          $cm.Substring($idx)
    Set-Content -Path $mainCmake -Value $cm -NoNewline
}

# 3. main.cpp : include + installation
Write-Step 'include et installation dans main/main.cpp'
$cpp = Get-Content $mainCpp -Raw
if ($cpp -notmatch 'tamagoshi_app\.hpp') {
    $m = [regex]::Matches($cpp, '(?m)^#include "app_[a-z_]+\.hpp"\s*$')
    if ($m.Count -eq 0) { throw 'Aucun include app_*.hpp : projet non reconnu.' }
    $last = $m[$m.Count - 1]
    $cpp = $cpp.Insert($last.Index + $last.Length,
        "`r`n#include `"tamagoshi_app.hpp`"")
}
if ($cpp -notmatch 'new AppTamagoshi') {
    $m = [regex]::Matches($cpp, 'installApp\s*\(')
    if ($m.Count -eq 0) { throw 'Aucun installApp(...) : projet non reconnu.' }
    $from = $m[$m.Count - 1].Index
    $end = $cpp.IndexOf(');', $from)
    if ($end -lt 0) { throw 'Fin de installApp introuvable.' }
    $end += 2
    $block = @"

    AppTamagoshi *tama = new AppTamagoshi();
    ESP_BROOKESIA_CHECK_NULL_EXIT(tama, "Creation de l'app Tamagoshi impossible");
    ESP_BROOKESIA_CHECK_FALSE_EXIT(
        (s_phone->installApp(tama) >= 0), "Installation de l'app Tamagoshi echouee");
"@
    $cpp = $cpp.Insert($end, $block)
}
Set-Content -Path $mainCpp -Value $cpp -NoNewline

# 4. sdkconfig.defaults
Write-Step 'Bluetooth NimBLE + GIF dans sdkconfig.defaults'
$block = @'

# Tamagoshi : transport BLE NimBLE (pas de Bluedroid).
CONFIG_BT_ENABLED=y
# CONFIG_BT_BLUEDROID_ENABLED is not set
CONFIG_BT_NIMBLE_ENABLED=y
CONFIG_BT_NIMBLE_MAX_CONNECTIONS=2
CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE=4096
CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU=247

# Tamagoshi : GIF anime.
CONFIG_LV_USE_GIF=y
'@
if (Test-Path $defaults) {
    $d = Get-Content $defaults -Raw
    if ($d -notmatch 'CONFIG_BT_NIMBLE_ENABLED') {
        Add-Content -Path $defaults -Value $block
    } else {
        Write-Warn 'bloc deja present'
    }
} else {
    Set-Content -Path $defaults -Value $block.TrimStart()
}

# 5. atelier : menu de personnalisation / compilation / flash
Write-Step 'atelier (plugin\tamagoshi.ps1)'
$pluginDir = Join-Path $Project 'plugin'
New-Item -ItemType Directory -Path $pluginDir -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $pluginDir 'variants') -Force | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'tamagoshi.ps1') (Join-Path $pluginDir 'tamagoshi.ps1') -Force
Write-Host '    pour personnaliser et flasher les montres :' -ForegroundColor DarkGray
Write-Host "      .\$('plugin\tamagoshi.ps1')" -ForegroundColor DarkGray

Write-Host ''
Write-Host 'Installation terminee.' -ForegroundColor Green
Write-Host ''
Write-Host 'Si le projet a deja un sdkconfig, il faut le regenerer pour que le'
Write-Host 'Bluetooth et le GIF soient pris en compte :'
Write-Host ''
Write-Host "  Remove-Item '$Project\sdkconfig'"
Write-Host '  idf.py reconfigure'
Write-Host ''
Write-Host 'Ne PAS lancer idf.py set-target : cela perdrait les reglages de la carte.'
Write-Host 'Pour changer de compagnon et flasher :'
Write-Host '  .\plugin\tamagoshi.ps1'
