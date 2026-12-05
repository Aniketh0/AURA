# Changelog

All notable changes to **Project AURA** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-05

### Added
- **Dual First-Class Display Modes:** Implemented **Notch Mode** (top-edge anchored silhouette with reverse shoulder fillets and downward expansion) and **Dynamic Island Mode** (floating rounded capsule with 4 states: `Idle`, `Compact`, `Expanded`, `Interactive`) with zero-restart runtime switching and independent configuration persistence.
- **Native Overlay Windowing (`AURA.Platform.Windows`):** Per-pixel transparent DirectComposition + WinUI 3 topmost overlay (`WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE`), silhouette-accurate `WM_NCHITTEST` click-through (`HTTRANSPARENT`), `WM_MOUSEACTIVATE` (`MA_NOACTIVATE`) focus preservation, Windows 11 DWM border/corner suppression (`DWMWCP_DONOTROUND`, `DWMWA_COLOR_NONE`), per-monitor DPI v2 coordinate math, and genuine fullscreen game/presentation detection (`SHQueryUserNotificationState` + `FullscreenClassifier`).
- **Activity Orchestration Engine (`AURA.Core`):** Deterministic priority scheduling (`CriticalSystem` > `DirectUserInteraction` > `StandardNotification` > `PersistentActivity` > `AmbientInfo`), `Transient` / `Persistent` / `Pinned` lifecycles, deduplication coalescing with sliding expiration, preemption with automatic return-to-persistent-activity, and bounded queue (`max = 32`).
- **Live Activities:**
  - Windows Global System Media Transport Controls (`GsmtcMediaSessionService`) with title, artist, album artwork stream decoding, transport controls, timeline seek, and multi-session switching.
  - Windows Core Audio master volume & mute notifications (`CoreAudioEndpointService` via `IAudioEndpointVolumeCallback` & `IMMNotificationClient`).
  - Steady-clock accurate internal `SteadyTimerService` with Start, Pause, Resume, Cancel, completion alert, and state persistence.
  - Packaged `WindowsNotificationService` (`UserNotificationListener`) with explicit permission request flow, per-app filters, and graceful unpackaged fallback.
  - Generic `ProgressActivityProvider` contract.
- **Theme & Customization Engine:** Built-in **Obsidian**, **Glass**, **Neon**, and **Minimal** themes backed by versioned JSON design tokens (`assets/themes/*.json`), runtime customization overrides, and a 12-section WinUI 3 `SettingsWindow` with live mode preview.
- **Persistence & Safety:** Zero-dependency RFC 8259 JSON parser/writer (`AURA.Persistence`), atomic write-replace, automatic `.corrupt` backup recovery, single-instance guard (`AppInstance` + Win32 mutex), MSIX `StartupTask`, internal Diagnostics view, and `Ctrl + Alt + Shift + F12` emergency exit hotkey.
