# Recupere SDL2 et SDL2_mixer, et pose les deux variables d'environnement
# que le projet Visual Studio attend.
#
#   .\setup-sdl.ps1
#
# Les bibliotheques atterrissent dans HalloweenSrc\thirdparty\, hors du
# depot. Les variables sont posees pour l'utilisateur courant : il faut
# relancer Visual Studio apres, sinon il garde l'ancien environnement.

$ErrorActionPreference = "Stop"

$sdlVersion   = "2.30.9"
$mixerVersion = "2.8.0"

$racine = Join-Path (Split-Path $PSScriptRoot -Parent) "thirdparty"
New-Item -ItemType Directory -Force -Path $racine | Out-Null

function Recupere($nom, $url, $dossier) {
    $cible = Join-Path $racine $dossier

    if (Test-Path $cible) {
        Write-Host "$nom : deja present, on garde ($cible)"
        return $cible
    }

    $zip = Join-Path $env:TEMP "$dossier.zip"
    Write-Host "$nom : telechargement..."
    Invoke-WebRequest -Uri $url -OutFile $zip

    Write-Host "$nom : extraction..."
    Expand-Archive -Path $zip -DestinationPath $racine -Force
    Remove-Item $zip

    return $cible
}

$sdl = Recupere "SDL2" `
    "https://github.com/libsdl-org/SDL/releases/download/release-$sdlVersion/SDL2-devel-$sdlVersion-VC.zip" `
    "SDL2-$sdlVersion"

# SDL_mixer est FACULTATIF : sans lui le jeu se compile et tourne, muet.
# Voir le commentaire en tete de musicplayer_sdl.cpp.
$mixer = $null
try {
    $mixer = Recupere "SDL2_mixer" `
        "https://github.com/libsdl-org/SDL_mixer/releases/download/release-$mixerVersion/SDL2_mixer-devel-$mixerVersion-VC.zip" `
        "SDL2_mixer-$mixerVersion"
} catch {
    Write-Warning "SDL2_mixer indisponible : le jeu se compilera sans musique."
}

[Environment]::SetEnvironmentVariable("SDL2DIR", $sdl, "User")
Write-Host "SDL2DIR = $sdl"

if ($mixer) {
    [Environment]::SetEnvironmentVariable("SDL2MIXERDIR", $mixer, "User")
    Write-Host "SDL2MIXERDIR = $mixer"
}

Write-Host ""
Write-Host "Fait. Ferme et rouvre Visual Studio, puis ouvre Halloween.sln."
