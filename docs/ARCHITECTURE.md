# Technical Architecture — Project AURA

## 1. System Overview & Layering

AURA enforces strict unidirectional dependencies between platform-independent business logic, persistence, native Windows integrations, and the WinUI 3 / Composition presentation layer:

```
┌───────────────────────────────────────────────────────────────────────────┐
│                                 AURA.App                                  │
│  Entry Point · Single-Instance Guard · DI Wiring · Emergency Hotkey       │
└───────────────┬─────────────────────────────┬─────────────────────────────┘
                │                             │
                ▼                             ▼
┌───────────────────────────────┐ ┌─────────────────────────────────────────┐
│            AURA.UI            │ │         AURA.Platform.Windows           │
│ • DisplayModeManager (Host)   │ │ • OverlayWindowHost (HWND/DWM/HitTest)  │
│ • NotchRenderer               │ │ • GsmtcMediaSessionService              │
│ • DynamicIslandRenderer       │ │ • CoreAudioEndpointService              │
│ • SpringAnimator / Compositor │ │ • WindowsNotificationService            │
│ • SettingsWindow (12 Pages)   │ │ • Win32DisplayAndFullscreenService      │
└───────────────┬───────────────┘ │ • PackagedStartupService                │
                │                 └───────────────────┬─────────────────────┘
                │                                     │
                ▼                                     ▼
┌───────────────────────────────────────────────────────────────────────────┐
│                        AURA.Core (Pure C++20)                             │
│ • ActivityModels & IActivityOrchestrator (Priority, Preemption, Queue)    │
│ • DisplayModeStateMachine & ViewportGeometryCalculator (DPI, Notch/Pill)  │
│ • HitTestGeometry & FullscreenClassifier                                  │
│ • SpringPhysicsSolver (Analytical & Semi-Implicit Damper, Reduced Motion) │
│ • ThemeEngine & DesignTokens (Obsidian, Glass, Neon, Minimal)             │
│ • SteadyTimerService · DiagnosticsSnapshot · Provider Interfaces          │
└─────────────────────────────────────┬─────────────────────────────────────┘
                                      ▲
                                      │
┌─────────────────────────────────────┴─────────────────────────────────────┐
│                     AURA.Persistence (Pure C++20)                         │
│ • Zero-Dependency RFC 8259 JSON DOM & Serializer                          │
│ • SettingsStore (Atomic Write-Replace, Backup & Corrupt Recovery)         │
│ • SchemaMigrator (v1+ Versioned Configs) & ThemeJsonLoader                │
└───────────────────────────────────────────────────────────────────────────┘
```

### Strict Architectural Rules
1. **`AURA.Core` and `AURA.Persistence` have zero dependencies on `<windows.h>`, WinRT, or WinUI 3.** Every state machine, priority rule, timer calculation, spring curve, theme token override, DPI coordinate transform, hit-test polygon/capsule check, and fullscreen heuristic is pure standard C++20—deterministic and unit-testable on any C++20 toolchain.
2. **Providers never touch UI controls.** Platform services emit normalized structs/events (`MediaSessionSnapshot`, `AudioVolumeEvent`, `NotificationEntry`, `DisplayTopologySnapshot`) into `IActivityProvider` adapters, which publish `ActivityRecord` mutations to `IActivityOrchestrator`.
3. **Renderers consume immutable `PresentationFrame` snapshots.** `DisplayModeManager` subscribes to `IActivityOrchestrator` + `IThemeEngine` + `ISettingsStore` and drives either `NotchRenderer` or `DynamicIslandRenderer` without duplicating activity logic.

---

## 2. Architecture Decision Records (ADRs)

### ADR-001: Modular Windows App SDK 2.6.5 Without AI Subpackages
- **Context:** As of late 2026, the umbrella `Microsoft.WindowsAppSDK` 2.6.x / 2.7.0 NuGet meta-package transitively pulls `Microsoft.WindowsAppSDK.AI` and `Microsoft.WindowsAppSDK.ML` (including ONNX Runtime), inflating package size and introducing AI components explicitly excluded from AURA V1. Meanwhile, `2.6.5` (released Nov 2, 2026) contains critical multi-GPU/multi-monitor DirectComposition and window transparency fixes.
- **Decision:** Reference modular Windows App SDK `2.6.5` packages via MSBuild `PackageReference` (`Microsoft.WindowsAppSDK.Base`, `Microsoft.WindowsAppSDK.Foundation`, `Microsoft.WindowsAppSDK.WinUI`, `Microsoft.WindowsAppSDK.InteractiveExperiences`, `Microsoft.WindowsAppSDK.Runtime`, `Microsoft.WindowsAppSDK.DWrite`) alongside `Microsoft.Windows.CppWinRT` `3.0.260818.1`.
- **Compatibility:** Supports Windows 10 version 1809+ (verified target: Windows 10 22H2 Build 19045 x64 and Windows 11 x64) with zero AI dependencies.

### ADR-002: Per-Pixel Transparent Topmost Overlay & Non-Activating Input
- **Context:** WinUI 3 windows render via DirectComposition (`Microsoft.UI.Composition`), which by default paints an opaque backdrop, rounds window frame corners on Windows 11 with a 1px DWM border, and activates `HWND` on mouse click. Conversely, setting `WS_EX_TRANSPARENT` globally makes all XAML buttons unclickable.
- **Decision:** `OverlayWindowHost` configures a fixed-canvas `AppWindow` (sized to the maximum expansion bounding box + shadow margin for the active display) using:
  1. `OverlappedPresenter`: `SetBorderAndTitleBar(false, false)`, `IsAlwaysOnTop(true)`, `IsResizable(false)`, `AppWindow::IsShownInSwitchers(false)`.
  2. Win32 styles: `WS_POPUP | WS_VISIBLE` and `WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE` + `SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA)`.
  3. Windows 11 DWM suppression (guarded by runtime build >= 22000): `DWMWA_WINDOW_CORNER_PREFERENCE = DWMWCP_DONOTROUND` and `DWMWA_BORDER_COLOR = DWMWA_COLOR_NONE`.
  4. Per-pixel alpha composition: `DwmEnableBlurBehindWindow` (`DWM_BB_ENABLE | DWM_BB_BLURREGION` with `CreateRectRgn(-2, -2, -1, -1)`) paired with `TransparentSystemBackdrop` (`Microsoft::UI::Xaml::Media::SystemBackdrop` subclass binding a `Color{0,0,0,0}` brush to `ICompositionSupportsSystemBackdrop`).
  5. Subclass `WndProc` (`SetWindowSubclass`):
     - `WM_ERASEBKGND` -> `return 1` (prevents white flash under Windows Light mode).
     - `WM_MOUSEACTIVATE` -> `return MA_NOACTIVATE` (buttons/sliders work without stealing foreground focus).
     - `WM_NCHITTEST` -> queries `Core::HitTestGeometry::ContainsPhysicalPoint(...)` against the live animated Notch/Island bounds. Points outside the silhouette return `HTTRANSPARENT`, passing clicks natively to underlying desktop apps with zero global mouse hooks!

### ADR-003: MSIX Package Identity with Graceful Unpackaged Fallback
- **Context:** Official Microsoft documentation and runtime behavior confirm that `Windows.UI.Notifications.Management.UserNotificationListener` and `Windows.ApplicationModel.StartupTask` require a signed MSIX package identity (`uap3:Capability Name="userNotificationListener"` and `uap5:StartupTask`). Calling `UserNotificationListener::GetNotificationsAsync` from an unpackaged process silently returns empty lists.
- **Decision:** Primary distribution is **Single-Project MSIX** (`WindowsPackageType=MSIX`). At startup, `PackageIdentityProbe` calls `GetCurrentPackageFullName`. When packaged, `WindowsNotificationService` and `PackagedStartupService` operate using official WinRT APIs and explicit user permission prompts (`RequestAccessAsync()`). When run unpackaged during developer inner-loop debugging, both services transition cleanly to `ProviderHealth::UnavailableUnpackaged` and explain the status in Settings -> Permissions & Diagnostics rather than using fragile registry or database hacks.

### ADR-004: Deterministic Activity Orchestration Policy
- **Context:** Desktop users routinely trigger overlapping events (e.g., Spotify playing [`Persistent`] -> Discord toast arrives [`Transient`, `StandardNotification`] -> User rolls volume wheel [`Transient`, `CriticalSystem`]).
- **Decision:** `ActivityOrchestrator` maintains an active slot, a background persistent pool, and a bounded priority queue (`maxQueueSize = 32` to prevent unbounded memory growth):
  - Priority tiers:
    1. `CriticalSystem` (500) — Volume/Mute HUD, low battery alert
    2. `DirectUserInteraction` (400) — User-expanded panel, pinned timer interaction
    3. `StandardNotification` (300) — Incoming toast preview (transient window, e.g., 4.5s)
    4. `PersistentActivity` (200) — Active Timer countdown, Media playback session, Progress task
    5. `AmbientInfo` (100) — Idle status / background indicator
  - When a `Transient` activity (`Volume` = 1800ms, `Notification` = 4500ms) preempts a `Persistent` activity (`Media`), the `Persistent` activity stays alive in the active pool and seamlessly reclaims the primary surface as soon as the transient activity expires or is dismissed.
  - Rapid updates to the same logical channel (e.g., 20 volume wheel ticks in 300ms) coalesce in-place via deterministic `deduplicationKey` (`"system.audio.master"`) and extend expiration (`slidingWindow`), eliminating animation thrashing.

### ADR-005: Fullscreen Differentiation Without False Positives
- **Context:** Naive `RECT` equality checks sometimes confuse maximized borderless apps (`WS_MAXIMIZE`) or multi-monitor setups with fullscreen games, or miss DirectX exclusive fullscreen.
- **Decision:** `Win32DisplayAndFullscreenService` combines `SHQueryUserNotificationState` (`QUNS_BUSY`, `QUNS_RUNNING_D3D_FULL_SCREEN`, `QUNS_PRESENTATION_MODE`) with foreground `HWND` inspection (`GetForegroundWindow` excluding desktop shell `Progman`/`WorkerW`/`Shell_TrayWnd` and AURA's own `HWND`s, comparing client/window rect against `MONITORINFO::rcMonitor` vs `rcWork` and checking `WS_CAPTION`/`WS_THICKFRAME` styles) through `Core::FullscreenClassifier`. Maximized apps occupying `rcWork` (leaving taskbar visible) are classified as `WindowedMaximized` and **never** falsely hide AURA.

---

## 3. Data Flow: Platform Event to Pixel

```
IAudioEndpointVolumeCallback::OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA)
  │  (COM background thread — marshaled lock-free / debounced 16ms)
  ▼
CoreAudioEndpointService ──► AudioActivityProvider
  │  (Builds ActivityMutation { key="system.audio.master", category=Transient,
  │    priority=CriticalSystem, ttl=1800ms, payload=VolumePayload{0.64f, muted=false} })
  ▼
ActivityOrchestrator::UpsertActivity(...)
  │  (Preempts active Media card in primary slot; retains Media in persistent set)
  ▼
DisplayModeManager::OnOrchestratorStateChanged(...)
  │  (Computes target PresentationFrame using active mode [Notch vs Island] + ThemeTokens)
  ▼
Active Renderer (NotchRenderer | DynamicIslandRenderer)
  │  (Updates Composition SpringVector3/Scalar animations + HitTestGeometry bounds)
  ▼
OverlayWindowHost (Visible fluid expansion; after 1800ms, Timer tick expires Volume
                   and smoothly morphs back to Compact Media capsule)
```

---

## 4. Threading, Ownership, and Resource Safety

- **UI Thread:** Owns all WinUI 3 XAML elements, `AppWindow`, `Compositor`, and `IDisplayModeRenderer` instances. All state snapshots arriving from background providers are marshaled onto `Microsoft::UI::Dispatching::DispatcherQueue` before touching visual trees.
- **Core Synchronization:** `ActivityOrchestrator`, `SettingsStore`, and `SteadyTimerService` protect internal state with `std::mutex` and emit copies of lightweight value-type snapshots (`OrchestratorSnapshot`, `ThemeResolvedTokens`) outside locks to prevent lock-order inversions (deadlocks).
- **COM / WinRT Cleanup:** Every WinRT event registration stores its `winrt::event_token` in RAII revokers (`event_revoker`) or explicitly revokes during `Stop()`. `CoreAudioEndpointService` holds `winrt::com_ptr<IAudioEndpointVolume>` and calls `UnregisterControlChangeNotify` deterministically in `Shutdown()`.

---

## 5. Windows 10 (22H2) vs Windows 11 Compatibility Matrix

| Feature / API | Windows 10 22H2 (19045) | Windows 11 (22000–26100+) | Runtime Fallback Strategy |
|---|---|---|---|
| WinUI 3 + Windows App SDK 2.6.5 | Supported | Supported | Native on both (`MinVersion=10.0.19045.0`). |
| Per-pixel Transparent Overlay (`WS_EX_LAYERED` + `DwmEnableBlurBehindWindow` + `TransparentSystemBackdrop`) | Supported | Supported | Identical DWM redirection path. |
| `DWMWA_WINDOW_CORNER_PREFERENCE` / `DWMWA_BORDER_COLOR` | Unsupported (`E_INVALIDARG`) | Supported | Guarded by OS build >= 22000; Win10 natively has square borderless popup corners. |
| Glass Theme Blur (`DesktopAcrylicController` / Composition BackdropBrush) | Composition HostBackdrop / Tinted Translucent fallback | Full Acrylic / Composition Gaussian Blur | `ThemeEngine` degrades gracefully to high-contrast tinted translucent brush if backdrop blur controller reports unsupported or Reduced Transparency is enabled in Windows Settings. |
| GSMTC (`GlobalSystemMediaTransportControlsSessionManager`) | Supported (1809+) | Supported | Graceful empty-state if service disabled (Windows Server / N editions without Media Feature Pack). |
| Core Audio (`IMMDeviceEnumerator` + `IAudioEndpointVolume`) | Supported | Supported | Handles zero-endpoint state (unplugged headphones/DAC) without crashing via `IMMNotificationClient`. |
| `UserNotificationListener` | Supported (Packaged) | Supported (Packaged) | Requires MSIX identity + user grant; cleanly disabled with status banner if unpackaged or denied. |
