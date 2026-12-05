# Product Requirements Document (PRD) — Project AURA

**Product:** AURA — Next-Generation Windows Interaction Layer  
**Tagline:** A New Way to Experience Windows  
**Version:** 1.0.0 (MVP / V1 Specification)  
**Target Platforms:** Windows 10 version 22H2 (Build 19045, x64) and Windows 11 (22H2 / 23H2 / 24H2 / 25H2+, x64)  
**License:** MIT (Free and Open Source)  
**Primary Stack:** C++20, C++/WinRT, WinUI 3, Windows App SDK 2.6.5 (Modular, AI-free), Microsoft Composition / DirectComposition, Win32 & Core Audio APIs

---

## 1. Executive Vision

AURA is a native, lightweight, privacy-respecting contextual interaction layer for Windows 10 and Windows 11. Sitting non-invasively above the standard Windows desktop without modifying system binaries, injecting into foreign processes, or replacing `explorer.exe`, AURA unifies live activities—media playback, master audio feedback, countdown timers, toast notifications, and generic progress events—into a fluid, physically animated surface at the top of the user's selected display.

From Release 1.0, AURA treats **two distinct presentation experiences** as equal first-class citizens powered by one unified core engine:

1. **Notch Mode:** A top-edge-anchored desktop notch silhouette that seamlessly extends downward from the top bezel of the selected monitor with continuous reverse-fillet/shoulder geometry and top-anchored expansion physics.
2. **Dynamic Island Mode:** A floating, pill-shaped capsule suspended below the top screen edge that organically morphs across four states (`Idle`, `Compact`, `Expanded`, `Interactive`) using critically/under-damped spring dynamics.

Users can switch between **Notch Mode** and **Dynamic Island Mode** instantaneously at runtime without restarting AURA and without losing per-mode geometry, alignment, or animation preferences.

---

## 2. Core Product Principles

1. **Beautiful by Default, Functional Above All:** Every pixel, shadow, and spring transition serves glanceability and quick desktop control rather than novelty decoration.
2. **Mouse, Touchpad, and Shortcut First:** Engineered for desktop ergonomics—hover previews, non-activating clicks, scroll-wheel volume adjustment, click-outside dismissal, drag-to-reposition mode, and instant global shortcuts.
3. **Zero Focus Theft:** Clicking Play/Pause, scrubbing media, or checking a timer must never steal `HWND` foreground activation from the user's active IDE, browser, terminal, or game unless keyboard text entry is explicitly invoked.
4. **Strict Non-Invasiveness & Safety:** Never modifies OS files, never hides the Windows taskbar, never requires Administrator privileges for normal operation, and always provides a hardware-immediate emergency exit (`Ctrl + Alt + Shift + F12`).
5. **100% Local & Privacy-First:** No AI features, no cloud accounts, no telemetry, no silent notification scraping, and no outbound network requests in V1.
6. **Continuous-Runtime Efficiency:** Event-driven callbacks (`IAudioEndpointVolumeCallback`, `GlobalSystemMediaTransportControlsSessionManager`, `UserNotificationListener::NotificationChanged`, `WinEventHook` / display messages) instead of wasteful background polling loops. Targets `< 0.2%` average CPU when idle and `<= 150 MB` working set after warm-up.

---

## 3. First-Class Display Modes

### 3.1 Notch Mode
- **Visual Anchor:** Flush (`y = monitorWorkOrBoundsTop`, `topOffset = 0`) against the top physical pixel edge of the target display, horizontally centered by default (configurable left/center/right or custom offset).
- **Geometry:** Top corners are sharp (`0 px` top radius, Optional top-shoulder outward fillet curve rendered in Composition/Canvas path) while bottom-left and bottom-right corners carry configurable `bottomCornerRadius` (default `16 dip`).
- **Idle Behaviour:** Remains visible as a sleek compact notch (`200 x 30 dip` default, optional subtle clock/status dot) or auto-retracts upward (`height -> 2 dip` hover strip) per user setting.
- **Expansion Behaviour:** Grows smoothly downward from `y = 0` without detaching from the top edge.

### 3.2 Dynamic Island Mode
- **Visual Anchor:** Floating capsule offset below the top edge of the target display (`topOffset = 12 dip` default, configurable `4..64 dip`).
- **States:**
  - `Idle`: Minimal unobtrusive pill (`124 x 34 dip` default) or hidden until activity arrives.
  - `Compact`: Glanceable dual-slot capsule (`236 x 38 dip` default) displaying source icon/album art on the left and waveform/countdown/value on the right.
  - `Expanded`: Rich informational card (`360 x 112 dip` default) triggered by hover-hold or transient arrival.
  - `Interactive`: Full control surface (`410 x 168 dip` default) with transport buttons, seek bar, session switcher, volume slider, timer controls, or notification actions.
- **Independent State Persistence:** `NotchSettings` and `DynamicIslandSettings` are stored in separate schema branches so toggling modes never clobbers custom dimensions, offsets, or spring parameters.

---

## 4. V1 Functional Scope (MVP)

### 4.1 Included in V1
| Domain | Capabilities |
|---|---|
| **Overlay Windowing** | Per-pixel transparent WinUI 3 + DirectComposition topmost window, `WS_EX_LAYERED \| WS_EX_TOOLWINDOW \| WS_EX_NOACTIVATE`, precise `WM_NCHITTEST` pass-through outside active geometry, click-outside dismissal, per-monitor DPI v2 scaling, fullscreen game/video suppression. |
| **Display Modes** | Notch Mode & Dynamic Island Mode, runtime hot-swap, 4 states (`Idle`, `Compact`, `Expanded`, `Interactive`), configurable dimensions & offsets, drag-reposition mode. |
| **Live Activities** | 1. **Media Player** (GSMTC session discovery, title/artist/artwork, play/pause/next/prev/seek, multi-session switcher)<br>2. **Volume Feedback** (Core Audio `IAudioEndpointVolumeCallback`, mute state, interactive slider & wheel)<br>3. **Timer** (Steady-clock accurate internal timer: start/pause/resume/cancel, persistence across restarts, completion alert)<br>4. **Notifications** (`UserNotificationListener` under packaged MSIX identity with explicit user consent + graceful unpackaged fallback)<br>5. **Progress Activity API** (Generic `IActivityProvider` progress contract powering Timer & verified demo tasks). |
| **Activity Orchestrator** | Deterministic priority engine (`CriticalSystem` > `DirectUserInteraction` > `PersistentActivityUpdate` > `StandardNotification` > `TemporaryInfo`), `Transient` / `Persistent` / `Pinned` / `Queued` lifecycles, automatic preemption & return-to-music yield, expiration GC, bounded queue. |
| **Themes & Settings** | 4 distinct built-in themes (**Obsidian**, **Glass**, **Neon**, **Minimal**), JSON token architecture, live preview Settings window across 12 organized sections, atomic versioned JSON persistence with corruption recovery. |
| **Lifecycle & Safety** | Single-instance enforcement (`AppInstance` + named Win32 mutex), MSIX `StartupTask` integration, internal Diagnostics telemetry view (CPU, RAM, queue, provider health—zero PII), `Ctrl+Alt+Shift+F12` emergency exit. |

### 4.2 Explicitly Excluded from V1
- Any AI assistant, LLM integration, chat interface, or agent runtime (`Microsoft.WindowsAppSDK.AI` / `ML` packages are intentionally excluded from build dependencies).
- Taskbar replacement, dock replacement, or `explorer.exe` shell replacement.
- Clipboard history manager, file drop shelf, app launcher, system monitor widgets, calendar, third-party unsigned plugins, widget marketplace, or cloud sync accounts.

---

## 5. Acceptance Criteria & Quality Gates

1. Both Notch Mode and Dynamic Island Mode render accurately and switch instantaneously at runtime without restart.
2. Overlay interactions never steal foreground focus (`GetForegroundWindow()` remains unchanged during media/volume/timer clicks).
3. Exterior regions of the overlay window pass mouse clicks straight to underlying windows via `HTTRANSPARENT`.
4. Maximized windows do **not** falsely trigger fullscreen hiding; genuine borderless/exclusive fullscreen apps, presentations, and games trigger configured fullscreen rules.
5. Per-monitor DPI scaling (`100%`, `125%`, `150%`, `175%`, `200%`) positions the island/notch accurately in physical pixels on primary and secondary monitors.
6. Configuration survives restarts, schema upgrades, and corrupted-file recovery (auto-backing up `.corrupt` and restoring defaults).
7. Clean shutdown releases all WinRT event tokens, COM interfaces, `HWND` subclasses, and hotkeys with zero leaks.
