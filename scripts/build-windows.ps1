param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [ValidateSet("x64")]
    [string]$Platform = "x64",

    [switch]$RunTests
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
Push-Location $RepoRoot

try {
    $msbuildCmd = Get-Command msbuild.exe -ErrorAction SilentlyContinue
    if ($msbuildCmd) {
        $msbuildPath = $msbuildCmd.Source
    } else {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (-not (Test-Path $vswhere)) {
            throw "vswhere.exe not found. Please install Visual Studio 2022/2026 with 'Desktop development with C++' and 'WinUI application development'."
        }
        $msbuildPath = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
        if (-not $msbuildPath) {
            throw "MSBuild.exe not found in Visual Studio installation."
        }
    }

    Write-Host "==> Using MSBuild: $msbuildPath" -ForegroundColor DarkGray
    Write-Host "==> Restoring NuGet packages & compiling AURA.sln ($Configuration|$Platform, Self-Contained Portable)..." -ForegroundColor Cyan

    # Note: /restore (rather than /t:Restore,Build) forces MSBuild to reload project XML after
    # NuGet restore so C++/WinRT and WinUI 3 .props/.targets are active during Build.
    & $msbuildPath "AURA.sln" `
        /restore `
        /t:Build `
        /p:Configuration=$Configuration `
        /p:Platform=$Platform `
        /p:WindowsPackageType=None `
        /m `
        /v:minimal

    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed with exit code $LASTEXITCODE"
    }

    if ($RunTests) {
        $testExe = Join-Path $RepoRoot "out\$Configuration-$Platform\AURA.Tests\AURA.Tests.exe"
        if (-not (Test-Path $testExe)) {
            throw "Compiled test executable not found at $testExe"
        }
        Write-Host "==> Running AURA native test suite..." -ForegroundColor Cyan
        & $testExe
        if ($LASTEXITCODE -ne 0) {
            throw "Unit tests failed with exit code $LASTEXITCODE"
        }
    }

    Write-Host "==> Build completed successfully." -ForegroundColor Green
}
finally {
    Pop-Location
}
