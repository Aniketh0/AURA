#pragma once

#include "../Activities/ActivityModels.h"
#include "../Display/DisplayModels.h"

#include <functional>
#include <string>
#include <vector>

namespace aura::core {

enum class ProviderHealthStatus : std::uint8_t {
    Healthy = 0,
    Degraded = 1,
    PermissionRequired = 2,
    PermissionDenied = 3,
    UnavailableUnpackaged = 4,
    UnsupportedByOs = 5,
    DisabledByUser = 6,
    Stopped = 7
};

[[nodiscard]] const char* ToString(ProviderHealthStatus status) noexcept;

struct ProviderHealthSnapshot {
    std::string providerId{};
    ProviderHealthStatus status{ProviderHealthStatus::Stopped};
    std::string statusDetail{}; // Privacy-safe operational note (never contains PII)
    std::uint64_t eventsPublished{0};
    std::uint64_t errorCount{0};
};

class IActivitySink {
public:
    virtual ~IActivitySink() = default;
    virtual ActivityId PublishActivity(const ActivityRequest& request) = 0;
    virtual void WithdrawByKey(const std::string& providerId, const std::string& deduplicationKey) = 0;
    virtual void WithdrawAllForProvider(const std::string& providerId) = 0;
};

class IActivityProvider {
public:
    virtual ~IActivityProvider() = default;

    [[nodiscard]] virtual std::string ProviderId() const noexcept = 0;
    [[nodiscard]] virtual ProviderHealthSnapshot Health() const = 0;

    virtual void Start(IActivitySink& sink) = 0;
    virtual void Stop() noexcept = 0;
    virtual bool HandleAction(const ActivityActionRequest& action) = 0;
};

// Native Windows service contracts implemented in AURA.Platform.Windows (and mockable in tests)

class IMediaSessionService {
public:
    using SessionCallback = std::function<void(const std::optional<MediaPayload>& activeSession)>;
    virtual ~IMediaSessionService() = default;

    virtual bool Start(SessionCallback onSessionUpdated) = 0;
    virtual void Stop() noexcept = 0;
    [[nodiscard]] virtual ProviderHealthSnapshot Health() const = 0;

    virtual bool Play(const std::string& sessionId) = 0;
    virtual bool Pause(const std::string& sessionId) = 0;
    virtual bool TogglePlayPause(const std::string& sessionId) = 0;
    virtual bool NextTrack(const std::string& sessionId) = 0;
    virtual bool PreviousTrack(const std::string& sessionId) = 0;
    virtual bool SeekTo(const std::string& sessionId, std::chrono::milliseconds position) = 0;
    virtual bool SelectActiveSession(const std::string& sessionId) = 0;
};

class IAudioService {
public:
    using VolumeCallback = std::function<void(const VolumePayload& payload, bool initiatedByAura)>;
    virtual ~IAudioService() = default;

    virtual bool Start(VolumeCallback onVolumeChanged) = 0;
    virtual void Stop() noexcept = 0;
    [[nodiscard]] virtual ProviderHealthSnapshot Health() const = 0;
    [[nodiscard]] virtual VolumePayload CurrentVolume() const = 0;

    virtual bool SetMasterVolume(float levelNormalized) = 0;
    virtual bool SetMute(bool muted) = 0;
    virtual bool ToggleMute() = 0;
};

enum class NotificationAccessState : std::uint8_t {
    Unspecified = 0,
    Allowed = 1,
    Denied = 2,
    UnpackagedUnavailable = 3,
    UnsupportedOs = 4
};

class INotificationService {
public:
    using NotificationArrivedCallback = std::function<void(const NotificationPayload& notification)>;
    using NotificationRemovedCallback = std::function<void(std::uint32_t windowsNotificationId)>;
    virtual ~INotificationService() = default;

    [[nodiscard]] virtual NotificationAccessState QueryAccessState() const = 0;
    virtual NotificationAccessState RequestAccess() = 0;

    virtual bool Start(
        NotificationArrivedCallback onArrived,
        NotificationRemovedCallback onRemoved) = 0;
    virtual void Stop() noexcept = 0;
    [[nodiscard]] virtual ProviderHealthSnapshot Health() const = 0;

    virtual bool DismissNotification(std::uint32_t windowsNotificationId) = 0;
};

class IDisplayService {
public:
    using TopologyChangedCallback = std::function<void(const std::vector<MonitorDescriptor>& monitors)>;
    using ForegroundChangedCallback = std::function<void(const ForegroundWindowObservation& observation)>;
    virtual ~IDisplayService() = default;

    [[nodiscard]] virtual std::vector<MonitorDescriptor> EnumerateMonitors() const = 0;
    [[nodiscard]] virtual ForegroundWindowObservation QueryForegroundObservation() const = 0;

    virtual void StartMonitoring(
        TopologyChangedCallback onTopologyChanged,
        ForegroundChangedCallback onForegroundChanged) = 0;
    virtual void StopMonitoring() noexcept = 0;
};

enum class StartupRegistrationState : std::uint8_t {
    Disabled = 0,
    Enabled = 1,
    DisabledByUserInTaskManager = 2,
    DisabledByPolicy = 3,
    EnabledByPolicy = 4,
    UnavailableUnpackaged = 5
};

class IStartupService {
public:
    virtual ~IStartupService() = default;
    [[nodiscard]] virtual StartupRegistrationState QueryState() const = 0;
    virtual StartupRegistrationState SetEnabled(bool enabled) = 0;
};

} // namespace aura::core
