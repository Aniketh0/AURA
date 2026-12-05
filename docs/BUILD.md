# Build, Packaging, and Environment Guide — Project AURA

## 1. Prerequisites (Windows Development Host)

To compile the complete native WinUI 3 desktop application and MSIX package on Windows:

- **Operating System:** Windows 10 version 22H2 (Build 19045, x64) or Windows 11 (x64)
- **IDE / Toolchain:** Visual Studio 2022 (17.10+) or Visual Studio 2026 (18.x) with workloads:
  - *Desktop development with C++* (MSVC v143 / v145, C++20 support)
  - *WinUI application development* / *Windows App SDK C++ Templates*
- **Windows SDK:** `10.0.26100.0` (targeting `WindowsTargetPlatformMinVersion = 10.0.19045.0`)
- **NuGet Dependencies (restored automatically via `PackageReference`):**
  - `Microsoft.Windows.CppWinRT` `3.0.260818.1`
  - `Microsoft.Windows.SDK.BuildTools` `10.0.26100.1742`
  - Modular Windows App SDK `2.6.5` (explicitly excluding `.AI` and `.ML`):
    - `Microsoft.WindowsAppSDK.Base` `2.6.5`
    - `Microsoft.WindowsAppSDK.Foundation` `2.6.5`
    - `Microsoft.WindowsAppSDK.InteractiveExperiences` `2.6.5`
    - `Microsoft.WindowsAppSDK.WinUI` `2.6.5`
    - `Microsoft.WindowsAppSDK.DWrite` `2.6.5`
    - `Microsoft.WindowsAppSDK.Runtime` `2.6.5`

---

## 2. Building on Windows (Command Line / PowerShell)

### 2.1 Restore & Compile Debug / Release (x64)
From a **Developer PowerShell for Visual Studio**:

```powershell
# Restore NuGet packages and build Solution (Release x64)
msbuild AURA.sln /t:Restore,Build /p:Configuration=Release /p:Platform=x64 /m

# Or use the provided reproducible build helper script:
.\scripts\build-windows.ps1 -Configuration Release -Platform x64
```

### 2.2 Run Native Unit & Integration Tests on Windows
```powershell
.\scripts\build-windows.ps1 -Configuration Debug -Platform x64 -RunTests
```

### 2.3 Produce Signed Single-Project MSIX Package (For Sideloading & Notification Listener)
`UserNotificationListener` and `StartupTask` require a signed MSIX package identity. For local development/testing:

```powershell
# Generates a local dev certificate (if needed) and builds AURA_1.0.0.0_x64.msix
.\scripts\package-msix.ps1 -Configuration Release -Platform x64
```

### 2.4 Local MSIX Installation & Uninstallation
**Install (Sideload):**
1. Trust the development certificate once (Administrator PowerShell):
   ```powershell
   Import-Certificate -FilePath .\out\AppPackages\AURA_1.0.0.0_x64.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople
   ```
2. Install the MSIX package (Standard User PowerShell):
   ```powershell
   Add-AppxPackage -Path .\out\AppPackages\AURA_1.0.0.0_x64.msix
   ```

**Uninstall:**
- Right-click **AURA** in the Windows Start Menu → **Uninstall**, or run:
  ```powershell
  Get-AppxPackage -Name "AuraDesktop.AURA" | Remove-AppxPackage
  ```
- Because AURA uses MSIX `StartupTask` and `%LOCALAPPDATA%` containerized/app storage without modifying Windows system files or Explorer, uninstalling leaves zero orphaned registry startup keys or altered system settings.

---

## 3. Cross-Platform Core & Persistence Verification (Linux / CI Host)

Because `AURA.Core`, `AURA.Persistence`, and all pure C++20 geometry, spring physics, theme token, display coordinate, fullscreen classification, and mocked integration pipelines are strictly decoupled from Windows headers, they can be compiled and tested directly with GCC 14+ or Clang 17+ using the included `Makefile`:

```bash
# Standard optimized build + test execution
make test

# AddressSanitizer + UndefinedBehaviorSanitizer leak & memory-safety verification
make sanitize
```

---

## 4. Environment Assessment Note (Current Container Session)

During automated repository engineering in a Linux x86_64 container (`Debian 6.1.189+`, `g++ 14.2.0`), MSVC, Windows SDK headers (`windows.h`, `mmdeviceapi.h`, `dwmapi.h`), and the Windows App SDK runtime are not present locally:
- **Compiled & Verified Locally:** `AURA.Core`, `AURA.Persistence`, `DisplayModeManager` state/layout engine, `SpringPhysicsSolver`, `ThemeEngine`, `SteadyTimerService`, `HitTestGeometry`, `FullscreenClassifier`, and the full `Core.Tests`, `Integration.Tests` (contract/provider pipeline), and `UI.Tests` (state/mode/theme transition) suites under `g++ -std=c++20 -Wall -Wextra -Werror -pedantic` and `-fsanitize=address,undefined`.
- **Engineered for Windows Host & CI Compilation:** `AURA.Platform.Windows`, `AURA.UI` (WinUI 3 XAML + Composition), `AURA.App`, `AURA.sln`, `.vcxproj` files, `Package.appxmanifest`, and `.github/workflows/ci-windows.yml` (automated `windows-latest` MSBuild + test + MSIX artifact pipeline).
