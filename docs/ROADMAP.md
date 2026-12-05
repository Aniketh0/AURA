# Product Roadmap — Project AURA

AURA is architected so V1 delivers a rock-solid, low-overhead contextual island and notch layer first, while clean provider and surface interfaces (`IActivityProvider`, `IDisplayModeRenderer`, `IThemeEngine`) enable future expansion without rewriting the core engine.

---

## V1.0 — Foundation & Core Island Experience (Current Scope)
- **Dual First-Class Display Modes:** Notch Mode & Dynamic Island Mode with zero-restart runtime switching and independent per-mode configurations.
- **Four Interaction States:** `Idle`, `Compact`, `Expanded`, and `Interactive`.
- **Non-Invasive Native Overlay:** Per-pixel transparent DirectComposition/WinUI 3 window, `WS_EX_NOACTIVATE` focus preservation, silhouette-accurate `WM_NCHITTEST` click-through, per-monitor DPI v2 awareness, and genuine fullscreen suppression.
- **Core Live Activities:**
  - Global System Media Transport Controls (GSMTC) session monitoring, artwork, timeline, seek, and multi-session switching.
  - Core Audio endpoint master volume & mute callbacks (`IAudioEndpointVolumeCallback`) with interactive slider.
  - Steady-clock accurate internal countdown Timer with state persistence.
  - Packaged `UserNotificationListener` integration with explicit permission flow and per-app filtering.
  - Generic `IActivityProvider` progress interface.
- **Customization & Reliability:** Built-in **Obsidian**, **Glass**, **Neon**, and **Minimal** themes; 12-page Settings UI with live preview; single-instance guard; `StartupTask`; Diagnostics panel; `Ctrl+Alt+Shift+F12` emergency exit.

---

## V1.x — Polish, Hardware Indicators & Theme Sharing
- Theme JSON file import/export UI with schema preview and community preset validation.
- Battery charge/discharge threshold indicator, Bluetooth peripheral connection/battery toast cards, and microphone/camera privacy-in-use pills (using official Windows `CapabilityAccessManager` / Device Enumeration APIs).
- Per-display simultaneous secondary islands (read-only status notch on secondary monitor while primary remains interactive).
- Customizable global keyboard shortcuts UI for media transport, timer toggle, and island summon.
- ARM64 native MSIX build target alongside x64.

---

## V2.0 — AURA Workspace (Modular Productivity Surfaces)
- **Drop Shelf:** Temporary drag-and-drop staging tray inside the expanded island for moving files/snippets across desktops.
- **Opt-In Local Clipboard Ring:** Ephemeral local-only clipboard history drawer (explicitly disabled by default for privacy).
- **Quick Control Center:** Wi-Fi, Bluetooth, Focus Assist / Do Not Disturb, display brightness (DDC/CI & WMI), and audio output device switcher.
- **Calendar & Agenda Glance:** Upcoming meeting countdown via `Windows.ApplicationModel.Appointments` (local read-only opt-in).
- **Quick Command Bar:** Lightweight local application & window switcher.

---

## V3.0 — Open Ecosystem
- Documented Named-Pipe / AppService IPC Activity Bridge (`AURA.Bridge`) allowing external developer tools (build runners, downloaders, Pomodoro apps) to publish structured progress & status activities using user-approved capability tokens.
- Signed Community Theme & Widget SDK with sandboxed declarative layout templates.

> **Scope Policy:** AI assistants, cloud accounts, and invasive Windows Explorer/Taskbar hooks remain excluded unless explicitly revisited as optional, isolated extensions in a future major cycle.
