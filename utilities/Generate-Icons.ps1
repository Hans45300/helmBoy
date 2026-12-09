<#
.SYNOPSIS
    Génère les icônes PNG, ICO (Windows 11) et XPM à partir d'une image source via ImageMagick.

.EXAMPLE
    .\Generate-Icons.ps1 -InputFile "C:\chemin\logo.svg" -OutputDir "C:\chemin\icons"
#>

[CmdletBinding()]
param (
    [Parameter(Mandatory = $true, Position = 0)]
    [ValidateScript({ Test-Path $_ -PathType Leaf })]
    [string]$InputFile,

    [Parameter(Mandatory = $true, Position = 1)]
    [string]$OutputDir
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

# Vérification de la présence d'ImageMagick v7 (magick)
if (-not (Get-Command "magick" -ErrorAction SilentlyContinue)) {
    throw "La commande 'magick' est introuvable. Vérifiez qu'ImageMagick est installé et présent dans le PATH."
}

# Résolution des chemins absolus et création du dossier de destination
$ResolvedInput = (Resolve-Path $InputFile).Path
if (-not (Test-Path $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}
$ResolvedOutput = (Resolve-Path $OutputDir).Path

# Options communes : fond transparent, densité élevée (utile si l'entrée est un SVG), redimensionnement centré
$BaseArgs = @("-background", "none", "-density", "384", $ResolvedInput)

# Liste exacte des fichiers PNG à produire (avec respect strict de la casse)
$PngTargets = @(
    @{ Name = "helmBoy_icon_16_1x.png";   Size = 16 },
    @{ Name = "helmBoy_icon_16_2x.png";   Size = 32 },
    @{ Name = "helmBoy_icon_22_1x.png";   Size = 22 },
    @{ Name = "helmBoy_icon_24_1x.png";   Size = 24 },
    @{ Name = "helmBoy_icon_32_1x.png";   Size = 32 },
    @{ Name = "helmBoy_icon_32_2x.png";   Size = 64 },
    @{ Name = "helmBoy_icon_48_1x.png";   Size = 48 },
    @{ Name = "helmBoy_icon_64_1x.png";   Size = 64 },
    @{ Name = "helmBoy_icon_128_1x.png";  Size = 128 },
    @{ Name = "helmBoy_icon_128_2x.png";  Size = 256 },
    @{ Name = "helmBoy_icon_256_1x.png";  Size = 256 },
    @{ Name = "helmBoy_icon_256_2x.png";  Size = 512 },
    @{ Name = "helmBoy_icon_512_1x.png";  Size = 512 },
    @{ Name = "helmBoy_icon_512_2x.png";  Size = 1024 },
    @{ Name = "helmBoy_icon_1024_1x.png"; Size = 1024 }
)

Write-Host "Génération des icônes PNG dans '$ResolvedOutput'..." -ForegroundColor Cyan

foreach ($Target in $PngTargets) {
    $OutPath = Join-Path $ResolvedOutput $Target.Name
    $Dim = "$($Target.Size)x$($Target.Size)"
    
    Write-Host "  -> $($Target.Name) ($Dim)"
    & magick @BaseArgs -resize $Dim -gravity center -extent $Dim "PNG32:$OutPath"
}

# Génération du fichier .ico multi-résolutions compatible Windows 11
# Tailles standard recommandées par Microsoft : 16, 24, 32, 48, 64, 128 et 256 px
$IcoPath = Join-Path $ResolvedOutput "helmBoy_icon.ico"
Write-Host "  -> helmBoy_icon.ico (multi-résolutions Windows 11 : 16..256px)"
& magick @BaseArgs `
    -define icon:auto-resize=256,128,64,48,32,24,16 `
    -gravity center `
    $IcoPath

# Génération du fichier .xpm (format X11 Pixmap)
# Le format XPM étant textuel et conçu pour les icônes de bureau classiques (sans alpha progressif),
# on le génère en 48x48 avec une palette limitée à 256 couleurs et une transparence binaire.
$XpmPath = Join-Path $ResolvedOutput "helmBoy_icon.xpm"
Write-Host "  -> helmBoy_icon.xpm (48x48, 256 couleurs)"
& magick @BaseArgs `
    -resize "48x48" `
    -gravity center `
    -extent "48x48" `
    -alpha set -channel A -threshold 50% +channel `
    -colors 256 `
    $XpmPath

Write-Host "Terminé avec succès !" -ForegroundColor Green
