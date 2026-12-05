#pragma once

#include "../Configuration/SettingsModels.h"
#include "ProviderContracts.h"

#include <memory>
#include <mutex>
#include <string>

namespace aura::core {

// 1. MediaActivityProvider — normalizes IMediaSessionService events into Persistent activities
class MediaActivityProvider final : public IActivityProvider {
public:
    MediaActivityProvider(
        std::shared_ptr<IMediaSessionService> service,
        ActivitySettings settings = {});

    [[nodiscard]] std::string ProviderId() const noexcept override { return "windows.media.gsmtc"; }
    [[nodiscard]] ProviderHealthSnapshot Health() const override;
    void Start(IActivitySink& sink) override;
    void Stop() noexcept override;
    bool HandleAction(const ActivityActionRequest& action) override;

    void UpdateSettings(const ActivitySettings& settings);

private:
    void OnSessionChanged(const std::optional<MediaPayload>& session);

    std::shared_ptr<IMediaSessionService> service_;
    mutable std::mutex mutex_;
    IActivitySink* sink_{nullptr};
    ActivitySettings settings_{};
    std::string activeSessionId_{};
    std::uint64_t publishedCount_{0};
};

// 2. AudioActivityProvider — normalizes IAudioService callbacks with duplicate suppression
class AudioActivityProvider final : public IActivityProvider {
public:
    AudioActivityProvider(
        std::shared_ptr<IAudioService> service,
        ActivitySettings settings = {});

    [[nodiscard]] std::string ProviderId() const noexcept override { return "windows.audio.endpoint"; }
    [[nodiscard]] ProviderHealthSnapshot Health() const override;
    void Start(IActivitySink& sink) override;
    void Stop() noexcept override;
    bool HandleAction(const ActivityActionRequest& action) override;

    void UpdateSettings(const ActivitySettings& settings);

private:
    void OnVolumeChanged(const VolumePayload& payload, bool initiatedByAura);

    std::shared_ptr<IAudioService> service_;
    mutable std::mutex mutex_;
    IActivitySink* sink_{nullptr};
    ActivitySettings settings_{};
    float lastLevel_{-1.0f};
    bool lastMuted_{false};
    std::uint64_t publishedCount_{0};
};

// 3. NotificationActivityProvider — respects opt-in permission, per-app mute list, & body privacy
class NotificationActivityProvider final : public IActivityProvider {
public:
    NotificationActivityProvider(
        std::shared_ptr<INotificationService> service,
        ActivitySettings activitySettings = {},
        NotificationSettings notificationSettings = {});

    [[nodiscard]] std::string ProviderId() const noexcept override { return "windows.notifications.listener"; }
    [[nodiscard]] ProviderHealthSnapshot Health() const override;
    void Start(IActivitySink& sink) override;
    void Stop() noexcept override;
    bool HandleAction(const ActivityActionRequest& action) override;

    void UpdateSettings(
        const ActivitySettings& activitySettings,
        const NotificationSettings& notificationSettings);

private:
    void OnNotificationArrived(const NotificationPayload& notification);
    void OnNotificationRemoved(std::uint32_t windowsNotificationId);

    std::shared_ptr<INotificationService> service_;
    mutable std::mutex mutex_;
    IActivitySink* sink_{nullptr};
    ActivitySettings activitySettings_{};
    NotificationSettings notificationSettings_{};
    bool started_{false};
    std::uint64_t publishedCount_{0};
};

// 4. ProgressActivityProvider — generic progress contract for AURA internal & demo activities
class ProgressActivityProvider final : public IActivityProvider {
public:
    ProgressActivityProvider() = default;

    [[nodiscard]] std::string ProviderId() const noexcept override { return "aura.progress"; }
    [[nodiscard]] ProviderHealthSnapshot Health() const override;
    void Start(IActivitySink& sink) override;
    void Stop() noexcept override;
    bool HandleAction(const ActivityActionRequest& action) override;

    ActivityId ReportProgress(const ProgressPayload& progress);
    void CompleteTask(const std::string& taskId, const std::string& completionText = "Completed");
    void RemoveTask(const std::string& taskId);

    void SetCancelHandler(std::function<void(const std::string& taskId)> onCancel);

private:
    mutable std::mutex mutex_;
    IActivitySink* sink_{nullptr};
    std::uint64_t publishedCount_{0};
    std::function<void(const std::string&)> cancelHandler_{};
};

} // namespace aura::core
