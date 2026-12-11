<#
.SYNOPSIS
    Builds, tests, and packages TowelOffice on Windows.
.DESCRIPTION
    One-command build for a clean checkout. Writes only to build/ and dist/ inside the repo.
    Network access is limited to build tools (Cargo/CMake FetchContent/package tooling) which pin versions.
.PARAMETER Configuration
    Release or Debug. Default: Release.
.PARAMETER QtDir
    Path to Qt 6 MSVC install (e.g. C:\Qt\6.7.2\msvc2019_64). Defaults to $env:QT_DIR.
.PARAMETER Clean
    Remove build/ and dist/ before starting.
.PARAMETER SkipTests
    Skip test steps.
.PARAMETER SkipPackage
    Stop after binaries are built/staged.
.PARAMETER Sign
    Authenticode-sign binaries and installer. Reads certificate info from env vars:
      TOWELOFFICE_SIGN_CERT (path to .pfx or cert thumbprint store ref)
      TOWELOFFICE_SIGN_CERT_PASSWORD (password; optional for cert-store signing)
      TOWELOFFICE_SIGN_TIMESTAMP_URL (default: http://timestamp.digicert.com)
    Never pass secrets as command-line arguments.
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string]$Configuration = 'Release',

    [string]$QtDir = $env:QT_DIR,

    [switch]$Clean,
    [switch]$SkipTests,
    [switch]$SkipPackage,
    [switch]$Sign
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

function Write-Step([string]$Message) {
    Write-Host ""
    Write-Host "=== $Message ===" -ForegroundColor Cyan
}

function Invoke-Native([string]$File, [string[]]$Arguments, [string]$WorkDir = $script:RepoRoot) {
    Write-Host "> $File $($Arguments -join ' ')" -ForegroundColor DarkGray
    $prev = Get-Location
    try {
        Set-Location $WorkDir
        & $File @Arguments
        if ($LASTEXITCODE -ne 0) {
            throw "Command failed with exit code ${LASTEXITCODE}: $File $($Arguments -join ' ')"
        }
    } finally {
        Set-Location $prev
    }
}

function Require-Command([string]$Name, [string]$Hint) {
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if (-not $cmd) {
        $script:Missing += [pscustomobject]@{ Name = $Name; Hint = $Hint }
        return $null
    }
    return $cmd.Source
}

function Get-ToolVersion([string]$File, [string[]]$Arguments = @('--version')) {
    try {
        $out = & $File @Arguments 2>&1
        if ($LASTEXITCODE -ne 0) { return "(version command failed)" }
        return (($out | Select-Object -First 1) -as [string]).Trim()
    } catch {
        return "(unknown)"
    }
}

function Get-FileSha256([string]$Path) {
    return (Get-FileHash -Algorithm SHA256 -Path $Path).Hash.ToLowerInvariant()
}

$script:RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$BuildDir = Join-Path $RepoRoot 'build\windows-msvc'
$DistDir = Join-Path $RepoRoot 'dist'
$StageDir = Join-Path $DistDir 'stage'
$PackageDir = Join-Path $DistDir 'packages'
$CargoTargetDir = Join-Path $RepoRoot 'build\cargo-target'
$script:Missing = @()

Write-Step "TowelOffice Windows build"
Write-Host "Repo: $RepoRoot"
Write-Host "Configuration: $Configuration"
Write-Host "QtDir: $QtDir"
Write-Host "Clean: $Clean  SkipTests: $SkipTests  SkipPackage: $SkipPackage  Sign: $Sign"

Write-Step "Step 1: Check prerequisites"
$null = Require-Command 'cargo'   'Install Rust from https://rustup.rs'
$null = Require-Command 'rustc'   'Install Rust from https://rustup.rs'
$null = Require-Command 'cmake'   'Install CMake from https://cmake.org/download/'
$null = Require-Command 'cbindgen' 'Install with: cargo install cbindgen'
$null = Require-Command 'git'     'Install Git from https://git-scm.com/download/win'

# Ninja is preferred (preset uses Ninja).
$null = Require-Command 'ninja' 'Install Ninja (https://ninja-build.org/) or via Visual Studio/Qt tools and add to PATH.'

# Visual Studio / MSVC discovery via vswhere
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
    $script:Missing += [pscustomobject]@{ Name = 'vswhere'; Hint = 'Install Visual Studio Build Tools 2022 (C++ workload): https://visualstudio.microsoft.com/downloads/' }
} else {
    $vsInstall = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -ne 0 -or -not $vsInstall) {
        $script:Missing += [pscustomobject]@{ Name = 'MSVC C++ tools'; Hint = 'Install Visual Studio Build Tools 2022 with the C++ workload.' }
    } else {
        $vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvars64.bat'
        if (-not (Test-Path $vcvars)) {
            $script:Missing += [pscustomobject]@{ Name = 'vcvars64.bat'; Hint = "Found VS at $vsInstall but vcvars64.bat is missing." }
        }
    }
}

if (-not $QtDir) {
    $script:Missing += [pscustomobject]@{ Name = 'QtDir'; Hint = 'Pass -QtDir C:\Qt\<version>\msvc2019_64 or set QT_DIR.' }
} elseif (-not (Test-Path $QtDir)) {
    $script:Missing += [pscustomobject]@{ Name = 'QtDir'; Hint = "Qt directory not found: $QtDir" }
} else {
    $qmake = Join-Path $QtDir 'bin\qmake.exe'
    $windeploy = Join-Path $QtDir 'bin\windeployqt.exe'
    if (-not (Test-Path $windeploy)) {
        $script:Missing += [pscustomobject]@{ Name = 'windeployqt.exe'; Hint = "Not found under $QtDir\bin. Ensure Qt MSVC build is installed." }
    }
}

$iscc = $null
if (-not $SkipPackage) {
    $isccCmd = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($isccCmd) { $iscc = $isccCmd.Source }
    else {
        $defaultIscc = Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'
        if (Test-Path $defaultIscc) { $iscc = $defaultIscc }
        else { $script:Missing += [pscustomobject]@{ Name = 'ISCC.exe'; Hint = 'Install Inno Setup 6 from https://jrsoftware.org/isinfo.php (needed for packaging; use -SkipPackage to skip).' } }
    }
}

if ($Sign) {
    $signtoolCmd = Get-Command 'signtool.exe' -ErrorAction SilentlyContinue
    if (-not $signtoolCmd) {
        # Try common Windows SDK locations
        $sdkRoot = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
        $found = $null
        if (Test-Path $sdkRoot) {
            $found = Get-ChildItem $sdkRoot -Recurse -Filter 'signtool.exe' -ErrorAction SilentlyContinue |
                Where-Object { $_.FullName -match '\\x64\\' } | Sort-Object FullName -Descending | Select-Object -First 1
        }
        if ($found) { $script:SignTool = $found.FullName }
        else { $script:Missing += [pscustomobject]@{ Name = 'signtool.exe'; Hint = 'Install Windows SDK (for Authenticode signing) or omit -Sign.' } }
    } else {
        $script:SignTool = $signtoolCmd.Source
    }
    if (-not $env:TOWELOFFICE_SIGN_CERT) {
        $script:Missing += [pscustomobject]@{ Name = 'TOWELOFFICE_SIGN_CERT'; Hint = 'Set env var to certificate path (.pfx) or cert store identifier. Do not pass secrets as arguments.' }
    }
}

if ($script:Missing.Count -gt 0) {
    Write-Host "" 
    Write-Host "Missing prerequisites:" -ForegroundColor Red
    foreach ($m in $script:Missing) {
        Write-Host (" - {0}: {1}" -f $m.Name, $m.Hint) -ForegroundColor Red
    }
    exit 1
}

# Load MSVC environment for this process
$vsInstall = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vsInstall 'VC\Auxiliary\Build\vcvars64.bat'
Write-Host "Using Visual Studio: $vsInstall"

Write-Step "Step 2: Tool versions"
Write-Host "cargo:    $(Get-ToolVersion 'cargo' @('--version'))"
Write-Host "rustc:    $(Get-ToolVersion 'rustc' @('--version'))"
Write-Host "rustfmt:  $(Get-ToolVersion 'cargo' @('fmt','--version'))"
Write-Host "clippy:   $(Get-ToolVersion 'cargo' @('clippy','--version'))"
Write-Host "cmake:    $(Get-ToolVersion 'cmake' @('--version'))"
Write-Host "ninja:    $(Get-ToolVersion 'ninja' @('--version'))"
Write-Host "cbindgen: $(Get-ToolVersion 'cbindgen' @('--version'))"
if ($iscc) { Write-Host "iscc:     $iscc" }
Write-Host "git:      $(Get-ToolVersion 'git' @('--version'))"

if ($Clean) {
    Write-Step "Clean"
    foreach ($p in @($BuildDir, $DistDir, (Join-Path $RepoRoot 'build\cargo-target'))) {
        if (Test-Path $p) {
            Write-Host "Removing $p"
            Remove-Item -Recurse -Force $p
        }
    }
}

New-Item -ItemType Directory -Force -Path $BuildDir, $DistDir, $StageDir, $PackageDir | Out-Null

# Import MSVC env into current PowerShell session
Write-Step "Load MSVC environment"
$envDump = cmd.exe /c "`"$vcvars`" >nul && set"
if ($LASTEXITCODE -ne 0) { throw "Failed to load vcvars64.bat" }
foreach ($line in $envDump) {
    if ($line -match '^([^=]+)=(.*)$') {
        [System.Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
    }
}
Write-Host "MSVC environment loaded."

$env:CARGO_TARGET_DIR = $CargoTargetDir
$env:QT_DIR = $QtDir
$env:CMAKE_PREFIX_PATH = $QtDir

Write-Step "Step 3: Rust checks (fmt, clippy, build, test)"
Invoke-Native 'cargo' @('fmt', '--all', '--check')
Invoke-Native 'cargo' @('clippy', '--workspace', '--all-targets', '--', '-D', 'warnings')

$cargoBuildArgs = @('build', '--workspace')
if ($Configuration -eq 'Release') { $cargoBuildArgs += '--release' }
Invoke-Native 'cargo' $cargoBuildArgs

if (-not $SkipTests) {
    Invoke-Native 'cargo' @('test', '--workspace')
} else {
    Write-Host "Skipping Rust tests (-SkipTests)."
}

Write-Step "Step 4: Regenerate C header with cbindgen and verify it is committed"
$headerPath = Join-Path $RepoRoot 'crates\ffi\include\toweloffice.h'
$generatedPath = Join-Path $BuildDir 'toweloffice.generated.h'
New-Item -ItemType Directory -Force -Path (Split-Path $generatedPath) | Out-Null
Invoke-Native 'cbindgen' @('--config', 'crates/ffi/cbindgen.toml', '--crate', 'toweloffice-ffi', '--output', $generatedPath)
$committed = (Get-Content -Raw $headerPath).Replace("`r`n", "`n")
$generated = (Get-Content -Raw $generatedPath).Replace("`r`n", "`n")
if ($committed -ne $generated) {
    Write-Host "ERROR: Generated C header differs from committed crates/ffi/include/toweloffice.h" -ForegroundColor Red
    Write-Host "Run: cbindgen --config crates/ffi/cbindgen.toml --crate toweloffice-ffi --output crates/ffi/include/toweloffice.h" -ForegroundColor Yellow
    exit 2
}
Write-Host "C header matches committed version."

Write-Step "Step 5: Configure and build C++ (CMake preset windows-msvc)"
$cmakeConfigure = @('--preset', 'windows-msvc', "-DCMAKE_PREFIX_PATH=$QtDir", "-DCMAKE_BUILD_TYPE=$Configuration")
Invoke-Native 'cmake' $cmakeConfigure

$cmakeBuild = @('--build', '--preset', 'windows-msvc', '--config', $Configuration)
Invoke-Native 'cmake' $cmakeBuild

if (-not $SkipTests) {
    Invoke-Native 'ctest' @('--preset', 'windows-msvc', '-C', $Configuration)
} else {
    Write-Host "Skipping C++ tests (-SkipTests)."
}

Write-Step "Step 6: Stage output"
if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null

# Executables
$exeNames = @('towel-launcher.exe','towel-database.exe','towel-writer.exe','towel-spreadsheet.exe','towel-slideshow.exe','towel-desktop-publishing.exe','towel-vector.exe','towel-installer.exe')
$cmakeBin = Join-Path $BuildDir 'bin'
foreach ($name in $exeNames) {
    $found = Get-ChildItem -Path $BuildDir -Recurse -Filter $name -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $found) {
        # Some generators put binaries under Release/
        $found = Get-ChildItem -Path (Join-Path $RepoRoot 'build') -Recurse -Filter $name -ErrorAction SilentlyContinue | Select-Object -First 1
    }
    if ($found) {
        Copy-Item $found.FullName -Destination (Join-Path $StageDir $name)
        Write-Host "Staged $name"
    } else {
        Write-Host "WARN: $name not found in build output (may not have been built)." -ForegroundColor Yellow
    }
}

# Rust FFI DLL (cdylib)
$ffiDll = Get-ChildItem -Path $CargoTargetDir -Recurse -Filter 'toweloffice_ffi.dll' -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match "\\$($Configuration.ToLower())\\" -or $_.FullName -match "\\release\\" -or $_.FullName -match "\\debug\\" } |
    Select-Object -First 1
if (-not $ffiDll) {
    $ffiDll = Get-ChildItem -Path $CargoTargetDir -Recurse -Filter 'toweloffice_ffi.dll' -ErrorAction SilentlyContinue | Select-Object -First 1
}
if ($ffiDll) {
    Copy-Item $ffiDll.FullName -Destination (Join-Path $StageDir 'toweloffice_ffi.dll')
    Write-Host "Staged toweloffice_ffi.dll"
} else {
    throw "toweloffice_ffi.dll not found under $CargoTargetDir"
}

# Qt runtime deployment for each exe
$windeploy = Join-Path $QtDir 'bin\windeployqt.exe'
foreach ($name in $exeNames) {
    $exePath = Join-Path $StageDir $name
    if (Test-Path $exePath) {
        Write-Host "Deploying Qt runtime for $name"
        Invoke-Native $windeploy @('--release', '--no-translations', '--compiler-runtime', $exePath)
    }
}

# Resources, licenses, format spec, notices
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir 'resources') | Out-Null
Copy-Item -Recurse -Force (Join-Path $RepoRoot 'installer\resources\*') (Join-Path $StageDir 'resources\')
Copy-Item -Force (Join-Path $RepoRoot 'LICENSE') (Join-Path $StageDir 'LICENSE.txt')
Copy-Item -Force (Join-Path $RepoRoot 'third_party\NOTICES.md') (Join-Path $StageDir 'NOTICES.md')
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir 'format-spec') | Out-Null
Copy-Item -Recurse -Force (Join-Path $RepoRoot 'format\spec\*') (Join-Path $StageDir 'format-spec\')

Write-Host "Staging complete: $StageDir"

if (-not $SkipPackage) {
    Write-Step "Step 7: Package"
    $version = "0.1.0"
    $portableZip = Join-Path $PackageDir "TowelOffice-$version-windows-x64-portable.zip"
    if (Test-Path $portableZip) { Remove-Item -Force $portableZip }
    Compress-Archive -Path (Join-Path $StageDir '*') -DestinationPath $portableZip -Force
    Write-Host "Created $portableZip"

    $iss = Join-Path $RepoRoot 'packaging\windows\toweloffice.iss'
    if (Test-Path $iss) {
        if (-not $iscc) { throw "ISCC.exe not found but packaging is requested." }
        Invoke-Native $iscc @("/DAppVersion=$version", "/DStageDir=$StageDir", "/DOutputDir=$PackageDir", $iss)
    } else {
        Write-Host "WARN: Inno Setup script not found at $iss; skipping installer exe." -ForegroundColor Yellow
    }
} else {
    Write-Host "Skipping packaging (-SkipPackage)."
}

Write-Step "Step 8: SHA256SUMS"
$artifacts = @()
if (Test-Path $PackageDir) {
    $artifacts += Get-ChildItem -Path $PackageDir -File | Where-Object { $_.Name -ne 'SHA256SUMS.txt' }
}
$sumFile = Join-Path $DistDir 'SHA256SUMS.txt'
$lines = @()
foreach ($a in $artifacts) {
    $hash = Get-FileSha256 $a.FullName
    $lines += "$hash  $($a.Name)"
    $sizeMb = [math]::Round($a.Length / 1MB, 2)
    Write-Host ("{0}  {1} MB  {2}" -f $hash, $sizeMb, $a.Name)
}
$lines | Set-Content -Path $sumFile -Encoding ASCII
Write-Host "Wrote $sumFile"

if ($Sign) {
    Write-Step "Step 9: Authenticode signing"
    $timestamp = if ($env:TOWELOFFICE_SIGN_TIMESTAMP_URL) { $env:TOWELOFFICE_SIGN_TIMESTAMP_URL } else { 'http://timestamp.digicert.com' }
    $cert = $env:TOWELOFFICE_SIGN_CERT
    $signtool = $script:SignTool

    $targets = @()
    $targets += Get-ChildItem -Path $StageDir -File -Include *.exe,*.dll -ErrorAction SilentlyContinue
    foreach ($t in $targets) {
        $signArgs = @('sign', '/fd', 'SHA256', '/tr', $timestamp, '/td', 'SHA256')
        if ($cert -match '\.pfx$') {
            $signArgs += @('/f', $cert)
            if ($env:TOWELOFFICE_SIGN_CERT_PASSWORD) {
                $signArgs += @('/p', $env:TOWELOFFICE_SIGN_CERT_PASSWORD)
            }
        } else {
            $signArgs += @('/sha1', $cert)
        }
        $signArgs += $t.FullName
        Invoke-Native $signtool $signArgs
        Invoke-Native $signtool @('verify', '/pa', $t.FullName)
    }

    $pkgTargets = @()
    if (Test-Path $PackageDir) { $pkgTargets += Get-ChildItem -Path $PackageDir -File -Include *.exe,*.msi -ErrorAction SilentlyContinue }
    foreach ($t in $pkgTargets) {
        $signArgs = @('sign', '/fd', 'SHA256', '/tr', $timestamp, '/td', 'SHA256')
        if ($cert -match '\.pfx$') {
            $signArgs += @('/f', $cert)
            if ($env:TOWELOFFICE_SIGN_CERT_PASSWORD) { $signArgs += @('/p', $env:TOWELOFFICE_SIGN_CERT_PASSWORD) }
        } else {
            $signArgs += @('/sha1', $cert)
        }
        $signArgs += $t.FullName
        Invoke-Native $signtool $signArgs
        Invoke-Native $signtool @('verify', '/pa', $t.FullName)
    }
    Write-Host "Signing complete."
}

Write-Step "Build complete"
Write-Host "Artifacts:"
if (Test-Path $PackageDir) {
    Get-ChildItem -Path $PackageDir -File | ForEach-Object {
        $hash = Get-FileSha256 $_.FullName
        $sizeMb = [math]::Round($_.Length / 1MB, 2)
        Write-Host (" - {0} ({1} MB) sha256={2}" -f $_.Name, $sizeMb, $hash)
    }
} else {
    Write-Host " - (no packages; staging at $StageDir)"
}
exit 0
