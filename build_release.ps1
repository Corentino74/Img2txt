# build.ps1 - Script de build multi-plateforme pour Windows
param(
    [switch]$Clean = $false,
    [switch]$BuildOnly = $false,
    [switch]$PackageOnly = $false,
    [switch]$Help = $false
)

$ErrorActionPreference = "Stop"

# Afficher l'aide
if ($Help) {
    Write-Host @"
========================================
   IMG2TXT - Script de Build Windows
========================================

Usage: .\build.ps1 [options]

Options:
  -Clean         Nettoyer les fichiers de build avant compilation
  -BuildOnly     Compiler uniquement (pas de packaging)
  -PackageOnly   Créer l'installeur uniquement (suppose que le build existe)
  -Help          Afficher cette aide

Exemples:
  .\build.ps1                    # Build complet + installeur
  .\build.ps1 -Clean             # Nettoyer puis build + installeur
  .\build.ps1 -BuildOnly         # Compiler sans créer l'installeur
  .\build.ps1 -PackageOnly       # Créer uniquement l'installeur

"@ -ForegroundColor Cyan
    exit 0
}

# ============================================
# FONCTIONS UTILITAIRES
# ============================================

function Write-Step {
    param([string]$Message, [int]$Step, [int]$Total)
    Write-Host "`n[$Step/$Total] $Message" -ForegroundColor Yellow
    Write-Host ("=" * 60) -ForegroundColor DarkGray
}

function Write-Success {
    param([string]$Message)
    Write-Host "✓ $Message" -ForegroundColor Green
}

function Write-Error-Custom {
    param([string]$Message)
    Write-Host "✗ $Message" -ForegroundColor Red
}

function Read-Config {
    $ConfigPath = Join-Path $PSScriptRoot "build_config.json"
    if (-not (Test-Path $ConfigPath)) {
        Write-Error-Custom "Fichier build_config.json introuvable!"
        exit 1
    }
    return Get-Content $ConfigPath | ConvertFrom-Json
}

# ============================================
# CHARGEMENT DE LA CONFIGURATION
# ============================================

Write-Host @"
╔════════════════════════════════════════╗
║   IMG2TXT - BUILD SYSTEM (Windows)     ║
╚════════════════════════════════════════╝
"@ -ForegroundColor Cyan

$Config = Read-Config
$AppName = $Config.app.name
$AppVersion = $Config.app.version
$QtPath = $Config.paths.windows_qt
$NSISPath = $Config.paths.nsis
$BuildType = $Config.build.type
$Generator = $Config.build.generator_windows

Write-Host "`nConfiguration chargée:" -ForegroundColor Cyan
Write-Host "  Application : $AppName v$AppVersion"
Write-Host "  Build Type  : $BuildType"
Write-Host "  Générateur  : $Generator"

# ============================================
# VÉRIFICATIONS PRÉ-BUILD
# ============================================

$TotalSteps = 5
$CurrentStep = 0

if (-not $PackageOnly) {
    Write-Step "Vérification de l'environnement" (++$CurrentStep) $TotalSteps

    # Vérifier Qt
    $WinDeployQt = Join-Path $QtPath "bin\windeployqt.exe"
    if (-not (Test-Path $WinDeployQt)) {
        Write-Error-Custom "Qt non trouvé à: $QtPath"
        Write-Host "Modifiez le chemin dans build_config.json" -ForegroundColor Yellow
        exit 1
    }
    Write-Success "Qt trouvé: $QtPath"

    # Vérifier CMake
    try {
        $CmakeVersion = (cmake --version | Select-Object -First 1)
        Write-Success "CMake: $CmakeVersion"
    } catch {
        Write-Error-Custom "CMake non trouvé dans PATH"
        exit 1
    }
}

# Vérifier NSIS (seulement si packaging)
if (-not $BuildOnly) {
    if (-not (Test-Path $NSISPath)) {
        Write-Error-Custom "NSIS non trouvé à: $NSISPath"
        Write-Host "Installation: https://nsis.sourceforge.io/Download" -ForegroundColor Yellow
        exit 1
    }
    Write-Success "NSIS trouvé"
}

# ============================================
# NETTOYAGE (optionnel)
# ============================================

if ($Clean -and -not $PackageOnly) {
    Write-Step "Nettoyage des fichiers de build" (++$CurrentStep) $TotalSteps
    
    if (Test-Path "build") {
        Remove-Item -Recurse -Force "build"
        Write-Success "Répertoire build nettoyé"
    }
    
    # Supprimer les anciens installeurs
    Get-ChildItem -Filter "*.exe" | Where-Object { $_.Name -match "Img2txt.*Setup\.exe" } | Remove-Item
    Write-Success "Anciens installeurs supprimés"
}

# ============================================
# CONFIGURATION CMAKE
# ============================================

if (-not $PackageOnly) {
    Write-Step "Configuration CMake" (++$CurrentStep) $TotalSteps
    
    $CMakeArgs = @(
        "-S", ".",
        "-B", "build",
        "-DCMAKE_BUILD_TYPE=$BuildType",
        "-DCMAKE_PREFIX_PATH=$QtPath",
        "-G", $Generator
    )
    
    & cmake $CMakeArgs
    
    if ($LASTEXITCODE -ne 0) {
        Write-Error-Custom "Erreur lors de la configuration CMake"
        exit 1
    }
    Write-Success "Configuration CMake terminée"
}

# ============================================
# COMPILATION
# ============================================

if (-not $PackageOnly) {
    Write-Step "Compilation" (++$CurrentStep) $TotalSteps
    
    & cmake --build build --config $BuildType --parallel
    
    if ($LASTEXITCODE -ne 0) {
        Write-Error-Custom "Erreur lors de la compilation"
        exit 1
    }
    Write-Success "Compilation terminée"
}

# ============================================
# DÉPLOIEMENT Qt
# ============================================

if (-not $PackageOnly) {
    Write-Step "Déploiement Qt" (++$CurrentStep) $TotalSteps
    
    # Trouver l'exécutable
    $ExeFiles = Get-ChildItem -Path "build\$BuildType" -Filter "$AppName*.exe" -File
    if ($ExeFiles.Count -eq 0) {
        Write-Error-Custom "Aucun exécutable trouvé dans build\$BuildType\"
        exit 1
    }
    
    $ExeName = $ExeFiles[0].Name
    $ExePath = Join-Path "build\$BuildType" $ExeName
    Write-Host "  Exécutable: $ExeName" -ForegroundColor Gray
    
    & $WinDeployQt --release --no-translations $ExePath
    
    if ($LASTEXITCODE -ne 0) {
        Write-Error-Custom "Erreur lors du déploiement Qt"
        exit 1
    }
    Write-Success "Déploiement Qt terminé"
    
    # Sauvegarder le nom de l'exe pour le packaging
    $ExeName | Out-File -FilePath "build\.exe_name" -NoNewline
}

# ============================================
# CRÉATION DE L'INSTALLEUR NSIS
# ============================================

if (-not $BuildOnly) {
    Write-Step "Création de l'installeur NSIS" (++$CurrentStep) $TotalSteps
    
    # Récupérer le nom de l'exe
    if (Test-Path "build\.exe_name") {
        $ExeName = Get-Content "build\.exe_name"
    } else {
        $ExeFiles = Get-ChildItem -Path "build\$BuildType" -Filter "$AppName*.exe" -File
        if ($ExeFiles.Count -eq 0) {
            Write-Error-Custom "Aucun exécutable trouvé. Lancez d'abord le build."
            exit 1
        }
        $ExeName = $ExeFiles[0].Name
    }
    
    # Vérifier que le script NSIS existe
    $NSIScript = Join-Path $PSScriptRoot "packaging\windows\installer.nsi"
    if (-not (Test-Path $NSIScript)) {
        Write-Error-Custom "Script NSIS introuvable: $NSIScript"
        exit 1
    }
    
    # Compiler l'installeur
    Write-Host "  Script NSIS: packaging\windows\installer.nsi" -ForegroundColor Gray
    & $NSISPath $NSIScript
    
    if ($LASTEXITCODE -eq 0) {
        $InstallerPattern = "$AppName-$AppVersion-Setup.exe"
        $Installer = Get-ChildItem -Filter $InstallerPattern -File | Select-Object -First 1
        
        if ($Installer) {
            Write-Success "Installeur créé avec succès!"
            Write-Host "`n╔════════════════════════════════════════╗" -ForegroundColor Green
            Write-Host "║        BUILD TERMINÉ AVEC SUCCÈS      ║" -ForegroundColor Green
            Write-Host "╚════════════════════════════════════════╝" -ForegroundColor Green
            Write-Host "`n📦 Installeur: $($Installer.Name)" -ForegroundColor Cyan
            Write-Host "📏 Taille: $([math]::Round($Installer.Length / 1MB, 2)) MB" -ForegroundColor Cyan
            Write-Host "📂 Emplacement: $($Installer.FullName)" -ForegroundColor Cyan
        } else {
            Write-Error-Custom "Installeur non trouvé après compilation"
        }
    } else {
        Write-Error-Custom "Erreur lors de la création de l'installeur"
        exit 1
    }
}

Write-Host "`nProcessus complet !" -ForegroundColor Green