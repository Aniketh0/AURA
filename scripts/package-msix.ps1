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
$pfxPath = Join-Path ([System.IO.Path]::GetTempPath()) "aura-msix-temp.pfx"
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

    $pfxPlainPwd = [Guid]::NewGuid().ToString("N")
    $pfxSecurePwd = ConvertTo-SecureString -String $pfxPlainPwd -Force -AsPlainText
    Export-PfxCertificate -Cert $cert -FilePath $pfxPath -Password $pfxSecurePwd -Force | Out-Null

    Write-Host "==> Building Single-Project MSIX package..." -ForegroundColor Cyan
    & $msbuildPath "src\AURA.App\AURA.App.vcxproj" `
        /restore `
        /t:Build `
        /p:Configuration=$Configuration `
        /p:Platform=$Platform `
        /p:WindowsPackageType=MSIX `
        /p:WindowsAppContainer=false `
        /p:GenerateAppxPackageOnBuild=true `
        /p:UapAppxPackageBuildMode=SideloadOnly `
        /p:AppxBundle=Never `
        /p:AppxPackageSigningEnabled=false `
        /p:AppxSymbolPackageEnabled=false `
        /p:AppxPackageDir="$MsbuildAppxDir" `
        /m `
        /v:minimal

    if ($LASTEXITCODE -ne 0) {
        throw "MSIX build failed with exit code $LASTEXITCODE"
    }

    $msixFile = Get-ChildItem -Path $OutDir -Filter "*.msix" -Recurse | Select-Object -First 1
    if (-not $msixFile) {
        $msixFile = Get-ChildItem -Path (Join-Path $RepoRoot "src\AURA.App") -Filter "*.msix" -Recurse | Select-Object -First 1
        if ($msixFile) {
            Copy-Item -Path $msixFile.FullName -Destination $OutDir -Force
            $msixFile = Get-Item (Join-Path $OutDir $msixFile.Name)
        }
    }
    if (-not $msixFile) {
        throw "No .msix file was produced in $OutDir"
    }

    # Locate Windows SDK signtool.exe and sign with SHA-256
    $sdkBinRoot = "${env:ProgramFiles(x86)}\Windows Kits\10\bin"
    $signtool = Get-ChildItem -Path $sdkBinRoot -Filter "signtool.exe" -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match "\\x64\\signtool\.exe$" } |
        Sort-Object FullName -Descending |
        Select-Object -First 1

    if (-not $signtool) {
        throw "signtool.exe not found under $sdkBinRoot"
    }

    Write-Host "==> Signing $($msixFile.Name) with $($signtool.FullName)..." -ForegroundColor Cyan
    & $signtool.FullName sign /fd SHA256 /f $pfxPath /p $pfxPlainPwd $msixFile.FullName
    if ($LASTEXITCODE -ne 0) {
        throw "signtool.exe failed with exit code $LASTEXITCODE"
    }

    # Copy signed MSIX to top level of out\AppPackages\AURA_v1.0.0_x64.msix for clean download
    $cleanMsixPath = Join-Path $OutDir "AURA_v1.0.0_x64.msix"
    if ($msixFile.FullName -ne $cleanMsixPath) {
        Copy-Item -Path $msixFile.FullName -Destination $cleanMsixPath -Force
    }

    Write-Host "==> Signed MSIX ($cleanMsixPath) and public certificate ($cerPath) ready!" -ForegroundColor Green
}
finally {
    if (Test-Path $pfxPath) {
        Remove-Item $pfxPath -Force -ErrorAction SilentlyContinue
    }
    Pop-Location
}
