#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace aura::core {

using ActivityId = std::uint64_t;
using SteadyClock = std::chrono::steady_clock;
using SteadyTimePoint = SteadyClock::time_point;

enum class ActivityCategory : std::uint8_t {
    Transient = 0,   // Auto-expires after ttl (e.g., Volume HUD, Notification preview)
    Persistent = 1,  // Remains active while underlying session/timer lives
    Pinned = 2       // Explicitly retained on primary surface by user pin
};

enum class ActivityPriority : std::uint16_t {
    AmbientInfo = 100,
    PersistentActivity = 200,
    StandardNotification = 300,
    DirectUserInteraction = 400,
    CriticalSystem = 500
};

enum class PlaybackStatus : std::uint8_t {
    Closed = 0,
    Stopped = 1,
    Paused = 2,
    Playing = 3,
    Changing = 4
};

struct MediaSessionSummary {
    std::string sessionId{};
    std::string sourceAppId{};
    std::string displayName{};
    bool isCurrent{false};
};

struct MediaPayload {
    std::string sessionId{};
    std::string sourceAppId{};
    std::string sourceDisplayName{};
    std::string title{};
    std::string artist{};
    std::string albumTitle{};
    std::vector<std::uint8_t> artworkPngOrJpeg{};
    PlaybackStatus status{PlaybackStatus::Stopped};
    std::chrono::milliseconds position{0};
    std::chrono::milliseconds duration{0};
    bool canPlay{true};
    bool canPause{true};
    bool canNext{true};
    bool canPrevious{true};
    bool canSeek{false};
    std::vector<MediaSessionSummary> availableSessions{};
};

struct VolumePayload {
    float levelNormalized{0.5f}; // [0.0 .. 1.0]
    bool isMuted{false};
    std::string endpointName{"System Audio"};
};

enum class TimerRunState : std::uint8_t {
    Running = 0,
    Paused = 1,
    Completed = 2
};

struct TimerPayload {
    std::string timerId{};
    std::string label{"Timer"};
    std::chrono::milliseconds remaining{0};
    std::chrono::milliseconds totalDuration{0};
    TimerRunState state{TimerRunState::Running};

    [[nodiscard]] float ProgressNormalized() const noexcept {
        if (totalDuration.count() <= 0) return 0.0f;
        const double elapsed = static_cast<double>((totalDuration - remaining).count());
        const double total = static_cast<double>(totalDuration.count());
        if (elapsed <= 0.0) return 0.0f;
        if (elapsed >= total) return 1.0f;
        return static_cast<float>(elapsed / total);
    }
};

struct NotificationActionButton {
    std::string actionId{};
    std::string label{};
};

struct NotificationPayload {
    std::uint32_t windowsNotificationId{0};
    std::string appUserModelId{};
    std::string appDisplayName{};
    std::string title{};
    std::string bodyPreview{};
    std::string timestampText{};
    std::vector<std::uint8_t> appIconBytes{};
    std::vector<NotificationActionButton> actions{};
};

struct ProgressPayload {
    std::string taskId{};
    std::string title{};
    std::string statusText{};
    float progressNormalized{0.0f}; // [0.0 .. 1.0]
    bool indeterminate{false};
    bool cancellable{false};
};

using ActivityPayload = std::variant<
    MediaPayload,
    VolumePayload,
    TimerPayload,
    NotificationPayload,
    ProgressPayload>;

struct ActivityRequest {
    std::string providerId{};
    std::string deduplicationKey{}; // e.g., "system.audio.master" or "media.session.primary"
    ActivityCategory category{ActivityCategory::Transient};
    ActivityPriority priority{ActivityPriority::StandardNotification};
    std::chrono::milliseconds ttl{4000}; // Ignored for Persistent/Pinned unless > 0 and category == Transient
    bool slidingExpiration{true};
    ActivityPayload payload{VolumePayload{}};
};

struct ActivityRecord {
    ActivityId id{0};
    std::string providerId{};
    std::string deduplicationKey{};
    ActivityCategory category{ActivityCategory::Transient};
    ActivityPriority priority{ActivityPriority::StandardNotification};
    SteadyTimePoint createdAt{};
    SteadyTimePoint updatedAt{};
    std::optional<SteadyTimePoint> expiresAt{};
    ActivityPayload payload{VolumePayload{}};
};

enum class ActivityActionKind : std::uint8_t {
    MediaTogglePlayPause = 0,
    MediaPlay = 1,
    MediaPause = 2,
    MediaNext = 3,
    MediaPrevious = 4,
    MediaSeekToMs = 5,
    MediaSelectSession = 6,
    AudioSetVolumeNormalized = 7,
    AudioToggleMute = 8,
    TimerPause = 9,
    TimerResume = 10,
    TimerCancel = 11,
    TimerAddOneMinute = 12,
    NotificationDismiss = 13,
    NotificationInvokeAction = 14,
    ProgressCancel = 15
};

struct ActivityActionRequest {
    ActivityId activityId{0};
    std::string providerId{};
    ActivityActionKind kind{ActivityActionKind::MediaTogglePlayPause};
    double numericArgument{0.0};
    std::string stringArgument{};
};

} // namespace aura::core
