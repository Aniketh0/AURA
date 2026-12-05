param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [ValidateSet("x64")]
    [string]$Platform = "x64",

    [string]$CertificateSubject = "CN=AURA Open Source Project"
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
$OutDir = Join-Path $RepoRoot "out\AppPackages"
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

# Forward slashes avoid Win32 CommandLineToArgvW quote-escaping on trailing backslashes
$MsbuildAppxDir = ($OutDir -replace '\\', '/') + '/'

Push-Location $RepoRoot
try {
    $msbuildCmd = Get-Command msbuild.exe -ErrorAction SilentlyContinue
    if ($msbuildCmd) {
        $msbuildPath = $msbuildCmd.Source
    } else {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        $msbuildPath = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
        if (-not $msbuildPath) {
            throw "MSBuild.exe not found."
        }
    }

    # Ensure a local self-signed code-signing certificate exists for MSIX sideloading
    # (Required by Windows UserNotificationListener & StartupTask capabilities)
    $cert = Get-ChildItem Cert:\CurrentUser\My | Where-Object { $_.Subject -eq $CertificateSubject } | Select-Object -First 1
    if (-not $cert) {
        Write-Host "==> Creating local development code-signing certificate ($CertificateSubject)..." -ForegroundColor Yellow
        $cert = New-SelfSignedCertificate `
            -Type Custom `
            -Subject $CertificateSubject `
            -KeyUsage DigitalSignature `
            -FriendlyName "AURA Local MSIX Sideload Certificate" `
            -CertStoreLocation "Cert:\CurrentUser\My" `
            -TextExtension @("2.5.29.37={text}1.3.6.1.5.5.7.3.3", "2.5.29.19={text}")
    }

    $cerPath = Join-Path $OutDir "AURA_DevCert.cer"
    Export-Certificate -Cert $cert -FilePath $cerPath -Force | Out-Null

    Write-Host "==> Building signed Single-Project MSIX package..." -ForegroundColor Cyan
    & $msbuildPath "src\AURA.App\AURA.App.vcxproj" `
        /restore `
        /t:Build `
        /p:Configuration=$Configuration `
        /p:Platform=$Platform `
        /p:WindowsPackageType=MSIX `
        /p:GenerateAppxPackageOnBuild=true `
        /p:AppxPackageDir="$MsbuildAppxDir" `
        /p:AppxPackageSigningEnabled=true `
        /p:PackageCertificateThumbprint=$($cert.Thumbprint) `
        /m `
        /v:minimal

    if ($LASTEXITCODE -ne 0) {
        throw "MSIX packaging failed with exit code $LASTEXITCODE"
    }

    Write-Host "==> MSIX package and public .cer emitted to: $OutDir" -ForegroundColor Green
    Write-Host "    To sideload locally:"
    Write-Host "    1. (Admin once) Import-Certificate -FilePath '$cerPath' -CertStoreLocation Cert:\LocalMachine\TrustedPeople"
    Write-Host "    2. Add-AppxPackage -Path (Get-ChildItem '$OutDir\*.msix' -Recurse | Select-Object -First 1).FullName"
}
finally {
    Pop-Location
}
