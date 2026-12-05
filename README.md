<p align="center">
  <img src="assets/icons/aura-logo.svg" width="112" height="112" alt="AURA Logo" />
</p>

<h1 align="center">AURA</h1>
<p align="center"><strong>A New Way to Experience Windows</strong></p>
<p align="center">
  Native C++20 · WinUI 3 · Windows App SDK · DirectComposition<br/>
   Windows 10 (22H2+) &amp; Windows 11 · MIT Licensed · 100% Local &amp; Privacy-First
</p>

---

**AURA** is a lightweight, customizable, physically animated contextual interaction layer for **Windows 10** and **Windows 11**. Sitting non-invasively above the standard Windows desktop—without modifying system files, injecting into foreign processes, or replacing `explorer.exe`—AURA brings live media sessions, master volume feedback, steady-clock countdown timers, toast notifications, and progress activities into one cohesive, focus-preserving desktop surface.

## Two First-Class Display Modes

From Release 1.0, AURA treats both presentation paradigms as equal first-class citizens powered by one shared orchestration, theme, and native integration engine. Switch between them **instantaneously at runtime** without restarting AURA and without overwriting per-mode settings:

| **Dynamic Island Mode** | **Notch Mode** |
|---|---|
| Floating pill-shaped capsule suspended below the top edge (`topOffsetDip` configurable). Morphs organically across **Idle**, **Compact**, **Expanded**, and **Interactive** states with configurable spring response & damping. | Top-bezel anchored desktop silhouette (`y = 0`) with continuous reverse-fillet top shoulders and smooth downward expansion across any monitor and per-monitor DPI scale. |

---

## Core V1 Capabilities

- **Focus-Safe Native Overlay (`AURA.Platform.Windows`):**
  - Per-pixel transparent DirectComposition + WinUI 3 topmost window (`WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE`).
  - Clicking transport controls, volume sliders, or timers **never steals foreground focus** (`WM_MOUSEACTIVATE` -> `MA_NOACTIVATE`) from your active IDE, browser, terminal, or game.
  - Silhouette-accurate `WM_NCHITTEST` (`HTTRANSPARENT`) passes clicks outside the active Notch/Capsule directly through to underlying desktop windows.
  - Genuine **Fullscreen Awareness** (`SHQueryUserNotificationState` + `FullscreenClassifier`) hides AURA during fullscreen games, presentations, and borderless F11 video while **never** falsely hiding when standard desktop windows are maximized.
  - **Per-Monitor DPI v2** awareness across primary and secondary monitors (`100%`, `125%`, `150%`, `200%+`) with automatic disconnect fallback.
  - **Emergency Exit Shortcut:** Press **`Ctrl + Alt + Shift + F12`** at any time for immediate, clean termination.
- **Live Activities & Deterministic Orchestration (`AURA.Core`):**
  - **Media Playback (GSMTC):** Real-time track title, artist, album artwork decoding, Play/Pause/Previous/Next, timeline seek bar, and multi-session source switching across compatible Windows media apps.
  - **System Volume Feedback (Core Audio):** Event-driven `IAudioEndpointVolumeCallback` + `IMMNotificationClient` (zero polling, automatic headphone/DAC hot-plug rebinding, duplicate-jitter suppression, interactive slider).
  - **Internal Countdown Timer:** Monotonic `steady_clock` engine immune to UI frame stalls, supporting Start, Pause, Resume, `+1m`, Cancel, completion alerts, and persistence across app restarts.
  - **Toast Notifications:** Opt-in `UserNotificationListener` integration under signed MSIX identity with explicit Windows permission consent, per-app mute filters, and private body-preview masking.
  - **Activity Orchestrator:** Coordinates simultaneous events (e.g., Volume HUD temporarily preempting a Notification, which yields back to active Music playback upon expiration) with bounded queuing and stale-item garbage collection.
- **Four Distinct Built-In Themes & Live Settings UI (`AURA.UI`):**
  - **Obsidian** (deep matte black), **Glass** (frosted translucent blur with automatic high-contrast fallback), **Neon** (luminescent cyan/violet gradient border & halo), and **Minimal** (flat low-noise neutral).
  - 12-section WinUI 3 **Settings Window** with a **Live Mode & Theme Preview** banner and instant zero-restart configuration application.
  - Atomic JSON persistence (`%LOCALAPPDATA%\AURA\settings.json`) with schema migration and automatic `.corrupt` backup recovery.
- **Strict Privacy & Scope Discipline:**
  - **Zero AI bloat** (`Microsoft.WindowsAppSDK.AI` / `ML` / ONNX packages are intentionally excluded).
  - **Zero cloud accounts, zero telemetry, zero network requests.**

---

## Repository Structure

```text
AURA/
├── AURA.sln                        # Visual Studio 2022/2026 C++20 Solution
├── Directory.Build.props           # Shared C++20, Unicode, /W4, Win10 19045+ properties
├── Makefile                        # Cross-platform GCC/Clang C++20 & ASan/UBSan test runner
├── src/
│   ├── AURA.App/                   # WinUI 3 Entry Point, Single-Instance Guard, MSIX Manifest
│   ├── AURA.Core/                  # Pure C++20 Orchestrator, DisplayModeManager, Spring Physics, Themes
│   ├── AURA.UI/                    # NotchRenderer, DynamicIslandRenderer, Shared Presenter, 12-Page Settings
│   ├── AURA.Platform.Windows/      # OverlayWindowHost, GSMTC Media, Core Audio, Notifications, Displays
│   └── AURA.Persistence/           # Zero-Dependency RFC 8259 JSON, Atomic SettingsStore, Theme Loader
├── tests/
│   ├── Core.Tests/                 # Orchestrator, Timer, Persistence, Corrupt Recovery, Contrast Tests
│   ├── Integration.Tests/          # Provider Pipeline, Multi-Monitor DPI, Hit-Test, Fullscreen Tests
│   └── UI.Tests/                   # Mode Switching, Hover/Click Lifecycle, Spring Interrupt & Theme Tests
├── assets/
│   ├── icons/                      # SVG Logo & MSIX Visual Tile PNGs
│   └── themes/                     # Versioned Built-In Theme JSONs (obsidian, glass, neon, minimal)
├── scripts/
│   ├── build-windows.ps1           # Reproducible MSBuild + Test Automation Script
│   └── package-msix.ps1            # Signed Single-Project MSIX Sideload Packaging Script
└── docs/                           # PRD, Architecture, Build, API, Testing, Roadmap & Release Readiness
```

---

## Building & Installing on Windows

### Prerequisites
- **OS:** Windows 10 version 22H2 (Build 19045, x64) or Windows 11 (x64)
- **Toolchain:** Visual Studio 2022 (17.10+) or Visual Studio 2026 with **Desktop development with C++** and **WinUI application development** workloads + Windows 11 SDK (`10.0.26100.0`)

### 1. Build & Run Native Tests
```powershell
.\scripts\build-windows.ps1 -Configuration Release -Platform x64 -RunTests
```

### 2. Build & Sideload Signed MSIX Package (Recommended)
Windows requires a signed MSIX package identity for `UserNotificationListener` and `StartupTask`:
```powershell
# Produces signed MSIX + AURA_DevCert.cer under .\out\AppPackages\
.\scripts\package-msix.ps1 -Configuration Release -Platform x64

# One-time local certificate trust (Administrator PowerShell):
Import-Certificate -FilePath .\out\AppPackages\AURA_DevCert.cer -CertStoreLocation Cert:\LocalMachine\TrustedPeople

# Install AURA (Standard User PowerShell):
Add-AppxPackage -Path (Get-ChildItem .\out\AppPackages\*.msix | Select-Object -First 1).FullName
```

### 3. Uninstallation
Uninstall cleanly via **Start Menu → AURA → Uninstall** or:
```powershell
Get-AppxPackage -Name "AuraDesktop.AURA" | Remove-AppxPackage
```
AURA never alters Windows system files, registry `Run` keys, or `explorer.exe`.

---

## Documentation

- [Product Requirements Document (`docs/PRD.md`)](docs/PRD.md)
- [Technical Architecture & ADRs (`docs/ARCHITECTURE.md`)](docs/ARCHITECTURE.md)
- [Build & Packaging Guide (`docs/BUILD.md`)](docs/BUILD.md)
- [Provider & Extension API (`docs/API.md`)](docs/API.md)
- [Testing Strategy & Matrix (`docs/TESTING.md`)](docs/TESTING.md)
- [Product Roadmap (`docs/ROADMAP.md`)](docs/ROADMAP.md)
- [Release Readiness & Verification Status (`docs/RELEASE_READINESS.md`)](docs/RELEASE_READINESS.md)
- [Contributing Guidelines (`docs/CONTRIBUTING.md`)](docs/CONTRIBUTING.md)

---

## Third-Party & Platform Attribution

- **Microsoft Windows App SDK (`2.6.5` Modular WinUI / Foundation / Runtime)** & **Microsoft.Windows.CppWinRT (`3.0.260818.1`)** — Licensed by Microsoft Corporation under the MIT / Windows App SDK License terms.
- All `AURA.Core`, `AURA.Persistence` (including the RFC 8259 JSON parser/serializer), `AURA.Platform.Windows`, `AURA.UI`, and `AURA.App` source code and theme/icon assets are original implementations released under the [MIT License](LICENSE).
