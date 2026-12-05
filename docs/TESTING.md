# Testing & Quality Assurance Strategy — Project AURA

## 1. Verification Honesty Policy

Every feature and target configuration in AURA is tracked across seven explicit verification states:
- **Implemented:** Production source code written with complete error handling and no fake stubs.
- **Compiled:** Built cleanly with zero warnings (`-Wall -Wextra -Werror` on GCC / `/W4 /WX` on MSVC).
- **Unit Tested:** Automated deterministic tests verify core logic, edge cases, and failure recovery.
- **Integration Tested:** Provider-to-Orchestrator-to-Presentation pipelines verified end-to-end.
- **Manually Verified:** Exercised interactively on physical/VM Windows desktop environments.
- **Not Yet Verified:** Built or implemented, awaiting execution on specific hardware/OS combinations.
- **Blocked (Environment):** Cannot be executed in the current build sandbox (e.g., Win32/WinUI GUI execution inside a Linux container).

---

## 2. Automated Test Suites

### 2.1 `tests/Core.Tests` (Pure C++20 — Runs Everywhere)
1. **Activity Registration & Lifecycle:** Unique ID assignment, provider tagging, creation/update timestamps, explicit dismissal, `ClearByProvider`.
2. **Deterministic Priority & Preemption:** Verifies `CriticalSystem` (Volume) preempts `PersistentActivity` (Media), and once `Volume` expires after its TTL, `Media` automatically resumes primary visibility without flicker or data loss.
3. **Coalescing & Sliding Expiration:** Rapid bursts of 50 volume callbacks coalesce into 1 `ActivityRecord` via `deduplicationKey`, updating value and extending TTL without growing the queue.
4. **Bounded Queue & Stale GC:** Verifies queue capacity (`32` max) evicts lowest-priority oldest items under flood conditions and sweeps expired transient items deterministically.
5. **Steady Timer Engine:** Validates Start, Pause, Resume, Cancel, Progress `[0.0..1.0]`, completion callback firing, and immunity to UI frame stalls using injected/steady clocks.
6. **Persistence & Corruption Recovery:** Validates RFC 8259 JSON round-trip, independent `NotchSettings` vs `DynamicIslandSettings` preservation across mode switches, schema version migration (`v0 -> v1`), and automatic `.corrupt` backup + default restoration when fed truncated or malformed JSON.

### 2.2 `tests/Integration.Tests` (Provider Pipeline & Coordinate/Window Contracts)
1. **Provider-to-UI Pipeline:** Simulated GSMTC media sessions + Core Audio callbacks + Toast notifications + Timer events flowing simultaneously through `ActivityOrchestrator` -> `DisplayModeManager` -> `PresentationFrame`.
2. **Multi-Monitor & Per-Monitor DPI Geometry:** Tests `ViewportGeometryCalculator` across `100%` (96 DPI), `125%` (120 DPI), `150%` (144 DPI), and `200%` (192 DPI) on primary (`0,0`) and negative-coordinate secondary (`-2560, 0`) monitors, plus monitor disconnect fallback to primary display.
3. **Hit-Test Silhouette Accuracy:** Verifies `HitTestGeometry` returns `Interactive` inside Notch/Pill capsules and `PassThrough` (`HTTRANSPARENT`) in outer shadow margins and corners.
4. **Fullscreen Classification:** Verifies `FullscreenClassifier` distinguishes maximized windows (`rcWork`, caption present -> **Visible**) from borderless fullscreen video/games (`rcMonitor`, `QUNS_RUNNING_D3D_FULL_SCREEN` -> **Suppressed**), while ignoring desktop `Progman`/`WorkerW`.

### 2.3 `tests/UI.Tests` (Display Modes, Spring Physics & Themes)
1. **State Machine Transitions:** `Idle -> Compact -> Expanded -> Interactive -> Collapsed/Idle`, hover-expand delay, click-outside dismissal, and `Pinned` state retention.
2. **Runtime Mode Switching:** Switching `DynamicIsland <-> Notch` preserves active media/timer session, swaps top-anchor vs floating offset immediately, and retains each mode's custom width/height/radius.
3. **Spring Physics & Reduced Motion:** Verifies analytical/semi-implicit spring convergence without NaN/overshoot explosion, mid-flight retargeting (interrupted expansion -> collapse) preserving velocity continuity, and instant settle when `reducedMotion = true`.
4. **Theme Engine:** Loads **Obsidian**, **Glass**, **Neon**, and **Minimal**, validates WCAG-readable contrast ratios on text tokens, applies user overrides, and clamps out-of-range opacity/blur/dimension values safely.

---

## 3. Manual Windows Hardware Test Matrix

Must be executed on real Windows 10 22H2 and Windows 11 systems prior to tagging a public GitHub Release binary:

| Test Case | Win10 22H2 (19045 x64) | Win11 23H2/24H2+ (x64) | Scaling / Topology | Status in Current Linux Session |
|---|---|---|---|---|
| Transparent borderless overlay (Dark & Light OS theme) | Required | Required | 100%, 125%, 150% | Not Yet Verified (Requires Windows Host) |
| Non-activating clicks (`GetForegroundWindow` preserved) | Required | Required | Single & Dual Monitor | Not Yet Verified (Requires Windows Host) |
| Click-through (`HTTRANSPARENT`) outside pill/notch | Required | Required | 1920x1080 & 2560x1440+ | Unit-Tested Geometry; GUI Pending Windows Host |
| GSMTC Media (Spotify, Edge/Chrome/Firefox, VLC/Media Player) | Required | Required | Artwork + Seek + Switch | Contract-Tested; Live WinRT Pending Windows Host |
| Core Audio Master Volume & Mute + Device Unplug | Required | Required | Speakers + BT Headset | Contract-Tested; Live COM Pending Windows Host |
| Packaged `UserNotificationListener` Grant / Revoke | Required | Required | Signed MSIX Sideload | Implemented; Pending Windows MSIX Host |
| Maximized Browser vs Fullscreen Video (YouTube F11) & D3D Game | Required | Required | Primary & Secondary | Classifier Unit-Tested; Live HWND Pending Windows Host |
| Monitor Hot-Unplug / Resolution / Orientation Change | Required | Required | Laptop + External HDMI/DP | Fallback Unit-Tested; Live WM_DISPLAYCHANGE Pending |
| `Ctrl + Alt + Shift + F12` Emergency Exit & Clean Shutdown | Required | Required | Idle & Expanded | Implemented; Pending Windows Host |
