# Publie une mise à jour du dépôt : copie le code, régénère les images,
# vérifie la version, commit, tag, push.
#
#   .\tools\publier.ps1 -Message "v0.17 — ..." -Version 0.17.0
#
# Le script ne rédige pas la documentation : il faut avoir mis à jour le
# README / docs/CHANGELOG avant de l'appeler.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Message,

    [string]$Version,

    [string]$Project = 'C:\Herve\Download\esp32\2pets',

    [switch]$SkipCode,
    [switch]$SkipImages,
    [switch]$NoPush
)

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root

function Say($msg, $color = 'Gray') { Write-Host $msg -ForegroundColor $color }
function Fail($msg) { Write-Host "ERREUR: $msg" -ForegroundColor Red; exit 1 }

if (-not (Test-Path (Join-Path $root '.git'))) { Fail "pas un dépôt git : $root" }

# --------------------------------------------------------------------------
# 1. code
# --------------------------------------------------------------------------
if (-not $SkipCode) {
    if (-not (Test-Path $Project)) { Fail "projet introuvable : $Project" }
    Say "== copie du code depuis $Project"

    $files = @(
        'components/tamagoshi/tama_core.c',
        'components/tamagoshi/tama_msg.c',
        'components/tamagoshi/tama_codec.c',
        'components/tamagoshi/tama_store.c',
        'components/tamagoshi/tama_ble.c',
        'components/tamagoshi/tamagoshi_app.cpp',
        'components/tamagoshi/CMakeLists.txt',
        'components/tamagoshi/README.md',
        'components/tamagoshi/tools/pet_gif.py',
        'components/tamagoshi/tools/tama_icon.py',
        'components/tamagoshi/test/test_core.c',
        'components/tamagoshi/test/coretest.c',
        'main/main.cpp',
        'CMakeLists.txt',
        'partitions.csv',
        'sdkconfig.defaults',
        'dependencies.lock'
    )
    foreach ($f in $files) {
        $src = Join-Path $Project $f
        if (-not (Test-Path $src)) { Say "  (absent) $f" 'DarkYellow'; continue }
        $dst = Join-Path $root "code/firmware/$f"
        New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
        Copy-Item $src $dst -Force
    }

    # en-têtes et autres sources de main/
    $mainOut = Join-Path $root 'code/firmware/main'
    New-Item -ItemType Directory -Force $mainOut | Out-Null
    Get-ChildItem (Join-Path $Project 'main') -File |
        Where-Object { $_.Extension -in '.cpp', '.hpp', '.h', '.txt', '.yml' } |
        Copy-Item -Destination $mainOut -Force

    # en-têtes du composant
    $inc = Join-Path $root 'code/firmware/components/tamagoshi/include'
    New-Item -ItemType Directory -Force $inc | Out-Null
    Get-ChildItem (Join-Path $Project 'components/tamagoshi/include') -File |
        Copy-Item -Destination $inc -Force

    # outils
    foreach ($pair in @(
        @('plugin/tamagoshi.ps1', 'code/outils/plugin'),
        @('plugin/install.ps1', 'code/outils/plugin'),
        @('studio/studio.py', 'code/outils/studio'),
        @('studio/assets.py', 'code/outils/studio')
    )) {
        $src = Join-Path $Project $pair[0]
        if (Test-Path $src) {
            $dst = Join-Path $root $pair[1]
            New-Item -ItemType Directory -Force $dst | Out-Null
            Copy-Item $src $dst -Force
        }
    }
    foreach ($sub in @('plugin/variants', 'studio/ui')) {
        $src = Join-Path $Project $sub
        if (Test-Path $src) {
            $dst = Join-Path $root "code/outils/$sub"
            New-Item -ItemType Directory -Force $dst | Out-Null
            Get-ChildItem $src -File | Copy-Item -Destination $dst -Force
        }
    }
    $toolsDst = Join-Path $root 'code/outils/tools'
    New-Item -ItemType Directory -Force $toolsDst | Out-Null
    Get-ChildItem (Join-Path $Project 'tools') -File |
        Where-Object { $_.Extension -in '.py', '.ps1' } |
        Copy-Item -Destination $toolsDst -Force
}

# --------------------------------------------------------------------------
# 2. version
# --------------------------------------------------------------------------
$verFile = Join-Path $root 'VERSION'
$current = (Get-Content $verFile -Raw).Trim()
if ($Version) {
    if ($Version -notmatch '^\d+\.\d+\.\d+$') { Fail "version invalide : $Version (attendu X.Y.Z)" }
    Set-Content $verFile $Version -NoNewline
    Add-Content $verFile ''
    Say "== version : $current -> $Version"
    $current = $Version
} else {
    Say "== version inchangée : $current"
}

$minor = ($current -split '\.')[0..1] -join '.'
$changelog = Get-Content (Join-Path $root 'CHANGELOG.md') -Raw
if ($changelog -notmatch "## v$minor") {
    Say "  attention : CHANGELOG.md ne contient pas d'entrée « ## v$minor »" 'DarkYellow'
}

# --------------------------------------------------------------------------
# 3. images
# --------------------------------------------------------------------------
if (-not $SkipImages) {
    Say "== régénération des maquettes"
    $py = 'python'
    if (-not (Get-Command $py -ErrorAction SilentlyContinue)) { Fail "python introuvable" }
    & $py (Join-Path $root 'tools/maquettes.py')
    if ($LASTEXITCODE -ne 0) { Fail "le rendu des maquettes a échoué" }
}

# --------------------------------------------------------------------------
# 4. contrôles
# --------------------------------------------------------------------------
Say "== contrôles"
$missing = @()
Get-ChildItem $root -Recurse -Filter '*.md' -File | ForEach-Object {
    $text = Get-Content $_.FullName -Raw
    foreach ($m in [regex]::Matches($text, '!?\[[^\]]*\]\(([^)#]+\.(png|md))\)')) {
        $rel = $m.Groups[1].Value
        if ($rel -match '^https?:') { continue }
        $target = Join-Path $_.DirectoryName $rel
        if (-not (Test-Path $target)) { $missing += "$($_.Name) -> $rel" }
    }
}
if ($missing.Count -gt 0) {
    $missing | Select-Object -Unique | ForEach-Object { Say "  lien mort : $_" 'DarkYellow' }
} else {
    Say "  liens relatifs : ok"
}

# --------------------------------------------------------------------------
# 5. git
# --------------------------------------------------------------------------
Say "== git"
git add -A
$staged = git status --porcelain
if (-not $staged) {
    Say "  aucun changement à committer"
} else {
    git commit -m $Message
    if ($LASTEXITCODE -ne 0) { Fail "commit impossible" }
}

$tag = "v$current"
$exists = git rev-parse -q --verify "refs/tags/$tag"
if ($exists) {
    Say "  tag $tag déjà présent, non recréé" 'DarkYellow'
} else {
    git tag -a $tag -m $Message
    Say "  tag $tag créé"
}

if ($NoPush) {
    Say "== -NoPush : rien n'a été poussé" 'DarkYellow'
} else {
    git push origin main
    if ($LASTEXITCODE -ne 0) { Fail "push impossible" }
    git push origin $tag
}
Say "== terminé" 'Green'
