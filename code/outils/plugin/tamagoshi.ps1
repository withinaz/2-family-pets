#requires -Version 5.1
<#
  Tamagoshi - atelier des montres.

  Menu interactif pour preparer, compiler et flasher chaque montre avec son
  propre compagnon (GIF), sa propre icone de lanceur et, si on veut, son nom.

      .\plugin\tamagoshi.ps1

  Mode automatique (pas de menu) :

      .\plugin\tamagoshi.ps1 -Action build  -Variant montre1
      .\plugin\tamagoshi.ps1 -Action flash  -Variant montre1 -Port COM5
      .\plugin\tamagoshi.ps1 -Action reset  -Port COM5
      .\plugin\tamagoshi.ps1 -Action list

  Chaque variante est decrite dans plugin\variants\<nom>.json :

      { "Name": "montre1", "Gif": "...", "Icon": "...",
        "PetName": "", "Port": "COM5" }

  Le GIF est normalise en 190x190, 60 ms par image, et converti en images
  RGB565 (pet_asset.c). L'icone est ramenee en 150x150 ARGB8888
  (app_icon_tamagoshi.c). Les deux sont compiles dans le firmware : deux
  montres differentes demandent donc deux compilations, et ce script s'en
  charge (une variante par montre).
#>
[CmdletBinding()]
param(
    [ValidateSet('menu', 'list', 'apply', 'build', 'flash', 'reset', 'customize', 'studio')]
    [string]$Action = 'menu',
    [string]$Variant = 'montre1',
    [string]$Port = '',
    [string]$Gif = '',
    [string]$Icon = '',
    [string]$Divorce = '',
    [string]$Marry = '',
    [string]$Fight = '',
    [string]$PetName = ''
)

$ErrorActionPreference = 'Stop'

$Root         = Split-Path $PSScriptRoot -Parent
$Comp         = Join-Path $Root 'components\tamagoshi'
$Tools        = Join-Path $Comp 'tools'
$VariantsDir  = Join-Path $PSScriptRoot 'variants'
$DistRoot     = Join-Path $Root 'dist'
$BuildDir     = Join-Path $Root 'build'
$VariantHeader = Join-Path $Comp 'include\tama_variant.h'

function Write-Step($msg) { Write-Host "==> $msg" -ForegroundColor Cyan }
function Write-Warn($msg) { Write-Host "    ! $msg" -ForegroundColor Yellow }
function Write-Ok($msg)   { Write-Host "    ok  $msg" -ForegroundColor Green }


# ------------------------------------------------------------------ #
# ESP-IDF                                                            #
# ------------------------------------------------------------------ #
function Initialize-Idf {
    if (Get-Command idf.py -ErrorAction SilentlyContinue) { return }

    $idf = $env:IDF_PATH
    if (-not $idf -or -not (Test-Path (Join-Path $idf 'export.ps1'))) {
        $idf = 'C:\Espressif\frameworks\esp-idf-v5.5.1'
    }
    if (-not (Test-Path (Join-Path $idf 'export.ps1'))) {
        throw "ESP-IDF introuvable. Ouvre un terminal 'ESP-IDF PowerShell', ou renseigne IDF_PATH."
    }

    $env:IDF_PATH = $idf
    if (-not $env:IDF_TOOLS_PATH) {
        $env:IDF_TOOLS_PATH = Split-Path (Split-Path $idf -Parent) -Parent
    }
    if (-not $env:IDF_PYTHON_ENV_PATH) {
        $envs = Get-ChildItem (Join-Path $env:IDF_TOOLS_PATH 'python_env') -Directory -ErrorAction SilentlyContinue |
                Where-Object { Test-Path (Join-Path $_.FullName 'Scripts\python.exe') }
        if ($envs) { $env:IDF_PYTHON_ENV_PATH = $envs[0].FullName }
    }

    Push-Location $idf
    try { . (Join-Path $idf 'export.ps1') | Out-Null } finally { Pop-Location }
}

# ------------------------------------------------------------------ #
# variantes                                                          #
# ------------------------------------------------------------------ #
function Get-VariantPath([string]$name) {
    return (Join-Path $VariantsDir ("{0}.json" -f $name))
}

function New-DefaultVariant([string]$name) {
    $defaultGif = Join-Path $Comp 'pet.gif'
    $defaultIcon = Join-Path $Comp 'icons\app_icon_tamagoshi.png'
    return [pscustomobject]@{
        Name    = $name
        Gif     = $defaultGif
        Icon    = $defaultIcon
        Divorce = ''
        Marry   = ''
        Fight   = ''
        PetName = ''
        Port    = ''
    }
}

function Read-Variant([string]$name) {
    $path = Get-VariantPath $name
    if (Test-Path $path) {
        $v = Get-Content $path -Raw | ConvertFrom-Json
        if (-not $v.Name) { $v | Add-Member -NotePropertyName Name -NotePropertyValue $name -Force }
        foreach ($f in 'Gif', 'Icon', 'Divorce', 'Marry', 'Fight', 'PetName', 'Port') {
            if (-not ($v.PSObject.Properties.Name -contains $f)) {
                $v | Add-Member -NotePropertyName $f -NotePropertyValue '' -Force
            }
        }
        return $v
    }
    $v = New-DefaultVariant $name
    Save-Variant $v
    return $v
}

function Save-Variant($v) {
    if (-not (Test-Path $VariantsDir)) {
        New-Item -ItemType Directory -Path $VariantsDir -Force | Out-Null
    }
    $v | ConvertTo-Json -Depth 4 | Set-Content -Path (Get-VariantPath $v.Name) -Encoding UTF8
}

function Write-VariantHeader($v) {
    $name = ($v.Name -replace '[^A-Za-z0-9_-]', '')
    $pet = ($v.PetName -replace '["\\]', '').Trim()
    $text = @"
/*
 * Variante de la montre : generee par plugin/tamagoshi.ps1.
 * Ne pas editer a la main (elle est reecrite a chaque compilation).
 */
#pragma once

#define TAMA_VARIANT_NAME "$name"
#define TAMA_DEFAULT_PET_NAME "$pet"
"@
    Set-Content -Path $VariantHeader -Value $text -Encoding ASCII
}

# ------------------------------------------------------------------ #
# assets                                                             #
# ------------------------------------------------------------------ #
function Resolve-UserPath([string]$p) {
    if (-not $p) { return '' }
    $clean = $p.Trim().Trim('"').Trim("'")
    if (-not (Test-Path $clean)) { throw "Fichier introuvable : $clean" }
    return (Resolve-Path $clean).Path
}

function Apply-Variant($v) {
    Write-Step "preparation de $($v.Name)"

    Initialize-Idf

    if ($v.Gif) {
        $gif = Resolve-UserPath $v.Gif
        if ($gif) {
            $dest = [System.IO.Path]::GetFullPath((Join-Path $Comp 'pet.gif'))
            if ([System.IO.Path]::GetFullPath($gif) -ne $dest) {
                Copy-Item $gif $dest -Force
            }
            Write-Ok ("GIF  : " + $gif)
        }
    }
    Push-Location $Comp
    try {
        & python (Join-Path $Tools 'pet_gif.py') 'pet.gif'
        if ($LASTEXITCODE -ne 0) { throw "pet_gif.py a echoue." }

        # Animations d'action : chacune la sienne, sinon la demonstration.
        # (champ de la fiche, nom du GIF dans le composant, --as de l'outil)
        $actions = @(
            @{ Field = 'Divorce'; File = 'divorce.gif'; Kind = 'divorce'; Label = 'divorce' },
            @{ Field = 'Marry';   File = 'marry.gif';   Kind = 'marry';   Label = 'mariage' },
            @{ Field = 'Fight';   File = 'fight.gif';   Kind = 'fight';   Label = 'combat'  }
        )
        foreach ($a in $actions) {
            $chosen = $v.($a.Field)
            $dest = [System.IO.Path]::GetFullPath((Join-Path $Comp $a.File))
            $from = if ($chosen) { Resolve-UserPath $chosen } else { $null }
            if ($from) {
                if ([System.IO.Path]::GetFullPath($from) -ne $dest) {
                    Copy-Item $from $dest -Force
                }
                Write-Ok ("GIF " + $a.Label + " : " + $from)
                & python (Join-Path $Tools 'pet_gif.py') '--as' $a.Kind $a.File
                if ($LASTEXITCODE -ne 0) { throw "pet_gif.py --as $($a.Kind) a echoue." }
            } else {
                & python (Join-Path $Tools 'pet_gif.py') '--as' $a.Kind '--demo'
                if ($LASTEXITCODE -ne 0) { throw "pet_gif.py --as $($a.Kind) --demo a echoue." }
            }
        }

        if ($v.Icon) {
            $icon = Resolve-UserPath $v.Icon
            if ($icon) {
                & python (Join-Path $Tools 'tama_icon.py') $icon
                if ($LASTEXITCODE -ne 0) { throw "tama_icon.py a echoue." }
            }
        } else {
            & python (Join-Path $Tools 'tama_icon.py')
            if ($LASTEXITCODE -ne 0) { throw "tama_icon.py a echoue." }
        }
    } finally {
        Pop-Location
    }

    Write-VariantHeader $v
    Write-Ok ("variante : " + $v.Name + ", compagnon : " + $(if ($v.PetName) { $v.PetName } else { "nom automatique" }))
}

# ------------------------------------------------------------------ #
# compilation et flash                                               #
# ------------------------------------------------------------------ #
# ------------------------------------------------------------------ #
# fraicheur du binaire                                               #
# ------------------------------------------------------------------ #
# Un binaire de dist\ peut etre plus vieux que la fiche : c'est arrive, et la
# montre a recu le compagnon par defaut alors que le GIF venait d'etre choisi
# (on flashe, on ne compile pas). Chaque compilation ecrit donc l'empreinte des
# ressources dans build.json, et le flash refuse un binaire qui n'y correspond
# plus.
function Get-AssetHash([string]$path) {
    if (-not $path) { return '' }
    if (-not (Test-Path $path)) { return 'absent' }
    # SHA-256 du .NET, pas Get-FileHash : lance par le plugin, ce script tourne
    # dans un PowerShell ou l'applet Get-FileHash est absente (module Utility
    # tronque), alors que le reste fonctionne. Le .NET, lui, est toujours la.
    $sha = [System.Security.Cryptography.SHA256]::Create()
    $fs = $null
    try {
        $fs = [System.IO.File]::OpenRead($path)
        $bytes = $sha.ComputeHash($fs)
        return ([System.BitConverter]::ToString($bytes)).Replace('-', '').ToLower()
    } finally {
        if ($fs) { $fs.Dispose() }
        $sha.Dispose()
    }
}

function Get-CleanPetName($v) {
    return ($v.PetName -replace '["\\]', '').Trim()
}

function Write-BuildStamp($v, [string]$dist) {
    $stamp = [ordered]@{
        Variant   = $v.Name
        PetName   = Get-CleanPetName $v
        Gif       = Get-AssetHash $v.Gif
        Icon      = Get-AssetHash $v.Icon
        Divorce   = Get-AssetHash $v.Divorce
        Marry     = Get-AssetHash $v.Marry
        Fight     = Get-AssetHash $v.Fight
        BinSha256 = Get-AssetHash (Join-Path $dist 'montre.bin')
        Built     = (Get-Date).ToString('yyyy-MM-dd HH:mm:ss')
    }
    $stamp | ConvertTo-Json | Set-Content (Join-Path $dist 'build.json') -Encoding UTF8
}

# Sources dont un changement doit rendre le binaire perime : sans cela, une
# montre compilee hier passe pour a jour alors que le code a bouge (les
# empreintes ne couvrent que les GIF, l'icone et le nom).
$SourceFiles = @(
    'tamagoshi_app.cpp', 'tamagoshi_app.hpp',
    'tama_ble.c', 'tama_ble.h',
    'tama_core.c', 'tama_msg.c', 'tama_codec.c', 'tama_store.c',
    'CMakeLists.txt'
)

function Get-NewerSource([string]$bin) {
    if (-not (Test-Path $bin)) { return $null }
    $when = (Get-Item $bin).LastWriteTime
    foreach ($f in $SourceFiles) {
        $p = Join-Path $Comp $f
        if ((Test-Path $p) -and ((Get-Item $p).LastWriteTime -gt $when)) {
            return $f
        }
    }
    return $null
}

function Assert-FreshBuild($v, [string]$dist) {
    $stampPath = Join-Path $dist 'build.json'
    if (-not (Test-Path $stampPath)) {
        Write-Warn "pas d'empreinte pour $($v.Name) : binaire suppose a jour"
        return
    }
    $s = Get-Content $stampPath -Raw | ConvertFrom-Json
    $pourquoi = @()
    if ($s.BinSha256 -and ($s.BinSha256 -ne (Get-AssetHash (Join-Path $dist 'montre.bin')))) {
        $pourquoi += 'le binaire a ete remplace'
    }
    if ($s.Gif -ne (Get-AssetHash $v.Gif)) { $pourquoi += 'le GIF a change' }
    if ($s.Icon -ne (Get-AssetHash $v.Icon)) { $pourquoi += "l'icone a change" }
    if ($s.Divorce -ne (Get-AssetHash $v.Divorce)) { $pourquoi += "l'animation de divorce a change" }
    if ($s.Marry -ne (Get-AssetHash $v.Marry)) { $pourquoi += "l'animation de mariage a change" }
    if ($s.Fight -ne (Get-AssetHash $v.Fight)) { $pourquoi += "l'animation de combat a change" }
    if ($s.PetName -ne (Get-CleanPetName $v)) { $pourquoi += 'le nom a change' }
    $newer = Get-NewerSource (Join-Path $dist 'montre.bin')
    if ($newer) { $pourquoi += "le code a change depuis la compilation ($newer)" }
    if ($pourquoi.Count -gt 0) {
        $msg = "Le binaire de $($v.Name) ne correspond plus a sa fiche ($($pourquoi -join ', '), compile le $($s.Built))."
        $msg += "`nCompile d'abord : sinon la montre recevrait l'ancien compagnon."
        throw $msg
    }
}

function Build-Variant($v) {
    Apply-Variant $v

    Write-Step "compilation de $($v.Name) (1 a 3 minutes)"
    Initialize-Idf
    Push-Location $Root
    try {
        idf.py build
        if ($LASTEXITCODE -ne 0) { throw "idf.py build a echoue." }
    } finally {
        Pop-Location
    }

    $dist = Join-Path $DistRoot $v.Name
    New-Item -ItemType Directory -Path $dist -Force | Out-Null
    Copy-Item (Join-Path $BuildDir 'bootloader\bootloader.bin')        $dist -Force
    Copy-Item (Join-Path $BuildDir 'partition_table\partition-table.bin') $dist -Force
    Copy-Item (Join-Path $BuildDir 'ota_data_initial.bin')             $dist -Force
    Copy-Item (Join-Path $BuildDir 'montre.bin')                       $dist -Force

    Write-BuildStamp $v $dist

    $size = [math]::Round((Get-Item (Join-Path $dist 'montre.bin')).Length / 1MB, 2)
    Write-Ok ("$($v.Name) : dist\$($v.Name)\montre.bin ({0} Mo)" -f $size)
}

function Get-Port([string]$port) {
    if ($port) { return $port }
    $names = [System.IO.Ports.SerialPort]::getportnames()
    if ($names -and $names.Count -eq 1) { return $names[0] }
    if ($names) { Write-Host ("Ports detectes : " + ($names -join ', ')) }
    return (Read-Host "Port serie de la montre (ex. COM5)")
}

function Flash-Variant($v) {
    $dist = Join-Path $DistRoot $v.Name
    $bin = Join-Path $dist 'montre.bin'
    if (-not (Test-Path $bin)) {
        throw "Compile d'abord la variante $($v.Name) (menu 3 ou 4)."
    }

    # Garde-fou : un binaire d'une autre epoque enverrait l'ancien compagnon.
    Assert-FreshBuild $v $dist

    $com = Get-Port $(if ($Port) { $Port } else { $v.Port })
    Initialize-Idf

    Write-Step "flash de $($v.Name) sur $com"
    & python -m esptool --chip esp32s3 -p $com -b 460800 `
        --before default_reset --after hard_reset write_flash `
        --flash_mode dio --flash_size 32MB --flash_freq 80m `
        0x0 (Join-Path $dist 'bootloader.bin') `
        0x8000 (Join-Path $dist 'partition-table.bin') `
        0x10d000 (Join-Path $dist 'ota_data_initial.bin') `
        0x200000 $bin
    if ($LASTEXITCODE -ne 0) { throw "esptool a echoue." }

    $v.Port = $com
    Save-Variant $v
    Write-Ok "$($v.Name) flashee"
}

function Reset-Nvs([string]$port) {
    $com = Get-Port $(if ($port) { $port } else { $Port })
    Initialize-Idf
    Write-Step "effacement de la memoire (NVS) sur $com"
    & python -m esptool --chip esp32s3 -p $com erase_region 0x9000 0x32000
    if ($LASTEXITCODE -ne 0) { throw "esptool a echoue." }
    & python -m esptool --chip esp32s3 -p $com erase_region 0x3B000 0xD2000
    if ($LASTEXITCODE -ne 0) { throw "esptool a echoue." }
    # Redemarrage : le firmware recree un compagnon tout neuf.
    & python -m esptool --chip esp32s3 -p $com --after hard_reset run
    Write-Ok "memoire effacee : la montre repartira avec un nouveau compagnon"
}

# ------------------------------------------------------------------ #
# personnalisation                                                   #
# ------------------------------------------------------------------ #
function Customize-Variant([string]$name) {
    $v = Read-Variant $name

    Write-Host ""
    Write-Host "--- $name ---" -ForegroundColor White
    Write-Host ("GIF     : " + $(if ($v.Gif) { $v.Gif } else { "(aucun)" }))
    Write-Host ("Icone   : " + $(if ($v.Icon) { $v.Icon } else { "(aucune)" }))
    Write-Host ("Divorce : " + $(if ($v.Divorce) { $v.Divorce } else { "(animation par defaut)" }))
    Write-Host ("Mariage : " + $(if ($v.Marry) { $v.Marry } else { "(animation par defaut)" }))
    Write-Host ("Combat  : " + $(if ($v.Fight) { $v.Fight } else { "(animation par defaut)" }))
    Write-Host ("Nom     : " + $(if ($v.PetName) { $v.PetName } else { "(automatique)" }))
    Write-Host ("Port    : " + $(if ($v.Port) { $v.Port } else { "(a choisir au flash)" }))

    $g = Read-Host "Nouveau GIF anime (.gif), Entree pour garder"
    if ($g) { $v.Gif = Resolve-UserPath $g }

    $i = Read-Host "Nouvelle icone de lanceur (.png), Entree pour garder"
    if ($i) { $v.Icon = Resolve-UserPath $i }

    $d = Read-Host "GIF d'animation de divorce (.gif), Entree pour garder"
    if ($d) { $v.Divorce = Resolve-UserPath $d }

    $m = Read-Host "GIF d'animation de mariage (.gif), Entree pour garder"
    if ($m) { $v.Marry = Resolve-UserPath $m }

    $f = Read-Host "GIF d'animation de combat (.gif), Entree pour garder"
    if ($f) { $v.Fight = Resolve-UserPath $f }

    $n = Read-Host "Nom du compagnon (12 caracteres max), Entree pour garder"
    if ($n) { $v.PetName = $n.Trim() }

    $p = Read-Host "Port serie (ex. COM5), Entree pour garder"
    if ($p) { $v.Port = $p.Trim() }

    Save-Variant $v
    Write-Ok "enregistre dans plugin\variants\$name.json"

    $go = Read-Host "Appliquer et compiler tout de suite ? (o/N)"
    if ($go -eq 'o' -or $go -eq 'O') { Build-Variant $v }
}

function Show-Variants {
    Write-Host ""
    foreach ($name in 'montre1', 'montre2') {
        $v = Read-Variant $name
        $dist = Join-Path $DistRoot $name
        $built = Test-Path (Join-Path $dist 'montre.bin')
        $when = ''
        if ($built) {
            $when = (Get-Item (Join-Path $dist 'montre.bin')).LastWriteTime.ToString('dd/MM HH:mm')
        }
        Write-Host ("{0} : GIF {1}" -f $name, $(if ($v.Gif) { Split-Path $v.Gif -Leaf } else { '-' }))
        Write-Host ("         icone {0}, divorce {1}, mariage {2}, combat {3}, nom {4}, port {5}, compile {6}" -f `
            $(if ($v.Icon) { Split-Path $v.Icon -Leaf } else { '-' }), `
            $(if ($v.Divorce) { Split-Path $v.Divorce -Leaf } else { 'defaut' }), `
            $(if ($v.Marry) { Split-Path $v.Marry -Leaf } else { 'defaut' }), `
            $(if ($v.Fight) { Split-Path $v.Fight -Leaf } else { 'defaut' }), `
            $(if ($v.PetName) { $v.PetName } else { 'auto' }), `
            $(if ($v.Port) { $v.Port } else { '-' }), `
            $(if ($built) { $when } else { 'non' }))
    }
}

# ------------------------------------------------------------------ #
# studio (panneau web)                                               #
# ------------------------------------------------------------------ #
# Le studio ne remplace pas ce script : il l'appelle. Il sert a voir l'ecran
# pendant qu'on choisit, ce qu'un menu texte ne sait pas faire.
function Start-Studio {
    $script = Join-Path $Root 'studio\studio.py'
    if (-not (Test-Path $script)) { throw "studio introuvable : $script" }

    $py = 'C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe'
    if (-not (Test-Path $py)) { $py = 'python' }

    Write-Step "studio : http://127.0.0.1:8099 (Ctrl+C pour revenir au menu)"
    & $py $script
}

# ------------------------------------------------------------------ #
# menu                                                               #
# ------------------------------------------------------------------ #
function Show-Menu {
    Write-Host ""
    Write-Host "==============================================" -ForegroundColor DarkGray
    Write-Host "  TAMAGOSHI - atelier des montres" -ForegroundColor White
    Write-Host "==============================================" -ForegroundColor DarkGray
    Write-Host "  1) Personnaliser la montre 1 (GIF, icone, nom)"
    Write-Host "  2) Personnaliser la montre 2"
    Write-Host "  3) Compiler montre 1 - principale"
    Write-Host "  4) Compiler montre 2 - partenaire"
    Write-Host "  5) Compiler les deux"
    Write-Host "  6) Flasher montre 1"
    Write-Host "  7) Flasher montre 2"
    Write-Host "  8) Effacer la memoire d'une montre (nouveau compagnon)"
    Write-Host "  9) Voir les variantes"
    Write-Host "  S) Ouvrir le studio (panneau web : nom, GIF, icone, compilation)" -ForegroundColor Gray
    Write-Host "  0) Quitter"
    Write-Host ""
}

switch ($Action) {
    'list' { Show-Variants; return }
    'apply' { Apply-Variant (Read-Variant $Variant); return }
    'build' { Build-Variant (Read-Variant $Variant); return }
    'flash' { Flash-Variant (Read-Variant $Variant); return }
    'reset' { Reset-Nvs $Port; return }
    'studio' { Start-Studio; return }
    'customize' {
        $v = Read-Variant $Variant
        if ($Gif) { $v.Gif = Resolve-UserPath $Gif }
        if ($Icon) { $v.Icon = Resolve-UserPath $Icon }
        if ($Divorce) { $v.Divorce = Resolve-UserPath $Divorce }
        if ($Marry) { $v.Marry = Resolve-UserPath $Marry }
        if ($Fight) { $v.Fight = Resolve-UserPath $Fight }
        if ($PetName) { $v.PetName = $PetName }
        if ($Port) { $v.Port = $Port }
        Save-Variant $v
        Write-Ok "variante $($v.Name) mise a jour"
        return
    }
    'menu' { }
}

while ($true) {
    Show-Menu
    $choice = Read-Host "Choix"
    switch ($choice) {
        '1' { Customize-Variant 'montre1' }
        '2' { Customize-Variant 'montre2' }
        '3' { Build-Variant (Read-Variant 'montre1') }
        '4' { Build-Variant (Read-Variant 'montre2') }
        '5' { Build-Variant (Read-Variant 'montre1'); Build-Variant (Read-Variant 'montre2') }
        '6' { Flash-Variant (Read-Variant 'montre1') }
        '7' { Flash-Variant (Read-Variant 'montre2') }
        '8' { Reset-Nvs $Port }
        '9' { Show-Variants }
        's' { Start-Studio }
        'S' { Start-Studio }
        '0' { return }
        default { Write-Warn "choix inconnu" }
    }
}
