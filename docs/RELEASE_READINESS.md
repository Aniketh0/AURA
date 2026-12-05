# Release Readiness & Engineering Verification Report — AURA v1.0.0

**Date:** 2026-12-05  
**Target Release:** AURA v1.0.0 (MVP)  
**Primary Stack:** C++20 · C++/WinRT `3.0.260818.1` · Modular Windows App SDK `2.6.5` (WinUI 3, AI-excluded) · Win32 / DWM / Core Audio / GSMTC

---

## 1. Honest Verification Matrix (Rule 11 Compliance)

This report strictly separates what was **implemented, compiled, unit-tested, and sanitizer-verified** in the current Linux engineering container (`Debian 6.1.189+ x86_64`, `g++ 14.2.0`) from native Win32/WinUI 3 runtime steps that are **blocked on a physical/VM Windows 10 22H2 & Windows 11 host**.

| Subsystem / Requirement | Implemented | Compiled (`g++ 14` C++20) | Compiled (`MSVC` WinUI 3) | Unit / Contract Tested | Manually Verified on Windows | Status Notes |
|---|---|---|---|---|---|---|
| `AURA.Core`: Activity Models & Deterministic `ActivityOrchestrator` | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Core.Tests` + ASan/UBSan) | Pending | Priority preemption, coalescing, bounded queue (`32`), yield-to-music verified. |
| `AURA.Core`: `DisplayModeManager` (Notch <-> Dynamic Island runtime switch) | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`UI.Tests` + ASan/UBSan) | Pending | Zero-restart mode hot-swap & independent per-mode settings verified. |
| `AURA.Core`: `SpringPhysicsSolver` & `MorphSurfaceAnimator` | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`UI.Tests` + ASan/UBSan) | Pending | Mid-flight retarget continuity, critical damping & reduced motion verified. |
| `AURA.Core`: `ViewportGeometryCalculator` & `HitTestGeometry` (Per-Monitor DPI) | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Integration.Tests`) | Pending | 100%/125%/150% DPI, negative secondary coords, disconnect fallback verified. |
| `AURA.Core`: `FullscreenClassifier` (Maximized vs F11 Video vs D3D Game) | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Integration.Tests`) | Pending | Verified maximized apps never trigger false fullscreen hiding. |
| `AURA.Core`: `SteadyTimerService` & `ProgressActivityProvider` | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Core.Tests` + ASan/UBSan) | Pending | Monotonic steady clock, pause/resume/+1m, restart persistence verified. |
| `AURA.Core` & `Assets`: `ThemeEngine` (**Obsidian**, **Glass**, **Neon**, **Minimal**) | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Core` & `UI.Tests`) | Pending | WCAG >= 4.5:1 contrast guard & Glass non-blur fallback verified. |
| `AURA.Persistence`: RFC 8259 JSON, Atomic Save & `.corrupt` Recovery | Yes | Yes (`-Werror`) | Pending Windows CI/Host | Yes (`Core.Tests` + ASan/UBSan) | Pending | Truncated JSON recovery & v0->v1 schema migration verified. |
| `AURA.Platform.Windows`: `OverlayWindowHost` (`WS_EX_LAYERED \| WS_EX_NOACTIVATE`, `WM_NCHITTEST`, DWM, Tray, `Ctrl+Alt+Shift+F12`) | Yes | Non-Win32 shell verified | Blocked in Linux container | Hit-test math tested | Not Yet Verified | Requires Windows 10 22H2 & Windows 11 desktop session. |
| `AURA.Platform.Windows`: `GsmtcMediaSessionService` (GSMTC C++/WinRT) | Yes | Non-Win32 shell verified | Blocked in Linux container | Provider pipeline tested | Not Yet Verified | Requires Windows host with Spotify / Edge / VLC sessions. |
| `AURA.Platform.Windows`: `CoreAudioEndpointService` (`IAudioEndpointVolumeCallback` + `IMMNotificationClient`) | Yes | Non-Win32 shell verified | Blocked in Linux container | Provider + jitter suppression tested | Not Yet Verified | Zero-polling COM endpoint + hot-plug callback implemented. |
| `AURA.Platform.Windows`: `WindowsNotificationService` (`UserNotificationListener`) | Yes | Non-Win32 shell verified | Blocked in Linux container | Opt-in & privacy masking tested | Not Yet Verified | Requires signed MSIX sideload on Windows 10/11. |
| `AURA.UI` & `AURA.App`: `NotchRenderer`, `DynamicIslandRenderer`, 12-Section `SettingsWindowController`, MSIX Manifest | Yes | Non-Win32 shell verified | Blocked in Linux container | Mode & renderer lifecycle tested | Not Yet Verified | Full MSBuild `.sln`/`.vcxproj` + `ci.yml` ready for Windows build. |

---

## 2. Documented Technical Limitations & Engineered Fallbacks

1. **`UserNotificationListener` Requires Signed MSIX Package Identity:**
   - *Limitation:* Official Windows runtime behavior silently returns empty notification lists if an unpackaged Win32 `.exe` or unsigned loose manifest calls `UserNotificationListener::GetNotificationsAsync`.
   - *Engineered Solution:* AURA packages as a **Single-Project MSIX** declaring `<uap3:Capability Name="userNotificationListener" />` with `scripts/package-msix.ps1` generating a local signing certificate for sideloading. Additionally, `OsCompatibilityProbe::HasPackageIdentity()` detects unpackaged debug runs and surfaces a clear `UnavailableUnpackaged` status in Settings -> Permissions & Diagnostics rather than silently failing.
2. **Windows 10 22H2 (Build 19045) DWM Attributes & Glass Backdrop:**
   - *Limitation:* `DWMWA_WINDOW_CORNER_PREFERENCE` (33) and `DWMWA_BORDER_COLOR` (34) were introduced in Windows 11 Build 22000; some older GPU/OS configurations or Windows Accessibility settings disable backdrop blur.
   - *Engineered Solution:* `OverlayWindowHost` guards Win11 DWM attributes behind `OsCompatibilityProbe::QueryOsVersion().IsWindows11OrGreater()`. `ThemeEngine::Resolve(..., backdropBlurSupported)` automatically boosts surface tint opacity (`>= 0.94`) when backdrop blur is unavailable so text remains crisp and WCAG AA readable.
3. **Idle CPU Efficiency:**
   - *Design:* `AuraApplicationCoordinator` automatically stops the 16ms `DispatcherQueueTimer` the moment `MorphSurfaceAnimator::IsSettled()` returns `true`, and `OverlayWindowHost` installs its `WH_MOUSE_LL` outside-click watcher **only** while an Interactive panel is open—ensuring near-zero CPU wakeups during normal idle desktop work.

---

## 3. Pre-Tagging Checklist for Windows Maintainer / CI Runner

Before publishing binary `.msix` / `.cer` release assets on GitHub Releases:
1. Run `.\scripts\build-windows.ps1 -Configuration Release -Platform x64 -RunTests` on Windows 11 x64 (or inspect the `.github/workflows/ci.yml` `windows-x64-build` job).
2. Run `.\scripts\package-msix.ps1 -Configuration Release -Platform x64`, trust `AURA_DevCert.cer` in `LocalMachine\TrustedPeople`, and install the `.msix`.
3. Execute the manual test matrix in `docs/TESTING.md` across Windows 10 22H2 (Build 19045) and Windows 11 at `100%`, `125%`, and `150%` DPI scaling, recording measured Task Manager idle CPU% and Working Set MB.
