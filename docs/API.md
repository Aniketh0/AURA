# Internal Provider & Extension API Reference — Project AURA

This document defines the clean C++20 architectural contracts inside `AURA.Core` that decouple platform integrations (`AURA.Platform.Windows`) and future AURA 2.0/3.0 extensions from visual renderers (`AURA.UI`).

---

## 1. Core Contracts (`aura::core`)

### 1.1 `IActivityProvider`
Implemented by all live activity sources (`MediaActivityProvider`, `AudioActivityProvider`, `TimerActivityProvider`, `NotificationActivityProvider`, `ProgressActivityProvider`).

```cpp
class IActivityProvider {
public:
    virtual ~IActivityProvider() = default;

    [[nodiscard]] virtual std::string ProviderId() const noexcept = 0;
    [[nodiscard]] virtual ProviderHealthSnapshot Health() const noexcept = 0;

    virtual void Start(IActivitySink& sink) = 0;
    virtual void Stop() noexcept = 0;

    // Dispatches user interaction commands (Play, Pause, Seek, SetVolume, Dismiss, InvokeAction)
    virtual bool HandleAction(const ActivityActionRequest& request) = 0;
};
```

### 1.2 `ActivityRequest` & `ActivityCategory`
Submitted via `IActivitySink::Publish(ActivityRequest)` or `IActivityOrchestrator::UpsertActivity(ActivityRequest)`:

- **Categories:**
  - `ActivityCategory::Transient` — Auto-expires at `createdAt + ttl` (e.g., Volume HUD = `1800ms`, Notification Toast = `4500ms`).
  - `ActivityCategory::Persistent` — Lives until explicitly ended or source session closes (e.g., Playing Media, Running Timer, Active Progress Task).
  - `ActivityCategory::Pinned` — Explicitly retained in expanded/compact view by user pin toggle.
- **Payloads (`std::variant`):**
  - `MediaPayload` (`sessionId`, `sourceAppId`, `sourceDisplayName`, `title`, `artist`, `albumTitle`, `artworkBytes`, `playbackStatus`, `position`, `duration`, `canPlay`, `canPause`, `canNext`, `canPrevious`, `canSeek`, `availableSessions`)
  - `VolumePayload` (`levelNormalized` `[0.0..1.0]`, `isMuted`, `endpointName`)
  - `TimerPayload` (`timerId`, `label`, `remaining`, `totalDuration`, `state` `[Running, Paused, Completed]`)
  - `NotificationPayload` (`notificationId`, `appDisplayName`, `appUserModelId`, `title`, `body`, `timestampText`, `actions`)
  - `ProgressPayload` (`taskId`, `title`, `statusText`, `progressNormalized` `[0.0..1.0]`, `indeterminate`, `cancellable`)

### 1.3 `IActivityOrchestrator`
Coordinates simultaneous activities deterministically without opening competing windows:
- `ActivityId UpsertActivity(const ActivityRequest& request, SteadyTimePoint now)`
- `bool DismissActivity(ActivityId id, SteadyTimePoint now)`
- `bool SetPinned(ActivityId id, bool pinned, SteadyTimePoint now)`
- `void Tick(SteadyTimePoint now)` — Sweeps expired transient entries and promotes queued/background activities.
- `OrchestratorSnapshot Snapshot() const` — Thread-safe immutable snapshot containing `primaryActivity`, `secondaryCompactActivity`, `queuedCount`, and `activePersistentActivities`.

### 1.4 `IDisplayModeManager` & `IDisplayModeRenderer`
- `DisplayMode` enum: `DisplayMode::Notch`, `DisplayMode::DynamicIsland`
- `IslandVisualState` enum: `Idle`, `Compact`, `Expanded`, `Interactive`, `HiddenFullscreen`
- `IDisplayModeManager::SetMode(DisplayMode mode)` switches active presentation at runtime without touching `NotchSettings` or `DynamicIslandSettings` of the inactive mode and immediately emits a recomputed `PresentationFrame` to the active `IDisplayModeRenderer`.

---

## 2. Generic Progress Activity Contract (V1 Public Internal API)

Internal modules and verified tasks publish progress via `ProgressActivityProvider`:

```cpp
aura::core::ProgressUpdate update{
    .taskId = "aura.demo.export",
    .title = "Exporting Theme Bundle",
    .statusText = "Validating tokens...",
    .progressNormalized = 0.65f,
    .indeterminate = false,
    .cancellable = true
};
progressProvider->ReportProgress(update);
// Complete or remove:
progressProvider->CompleteTask("aura.demo.export", "Export complete");
```

*(Note: AURA V1 intentionally does not claim universal third-party browser/Explorer download interception; external IPC progress ingestion is scheduled for AURA 3.0 `AURA.Bridge`.)*
