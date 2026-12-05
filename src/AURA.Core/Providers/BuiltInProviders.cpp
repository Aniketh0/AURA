#include "BuiltInProviders.h"

#include <algorithm>
#include <cmath>

namespace aura::core {

// ============================================================================
// MediaActivityProvider
// ============================================================================

MediaActivityProvider::MediaActivityProvider(
    std::shared_ptr<IMediaSessionService> service,
    ActivitySettings settings)
    : service_(std::move(service)), settings_(settings) {}

ProviderHealthSnapshot MediaActivityProvider::Health() const {
    std::scoped_lock lock(mutex_);
    if (!settings_.enableMedia) {
        return {ProviderId(), ProviderHealthStatus::DisabledByUser, "Media integration disabled in Settings", publishedCount_, 0};
    }
    if (!service_) {
        return {ProviderId(), ProviderHealthStatus::Stopped, "No media service bound", publishedCount_, 0};
    }
    auto h = service_->Health();
    h.providerId = ProviderId();
    h.eventsPublished = publishedCount_;
    return h;
}

void MediaActivityProvider::Start(IActivitySink& sink) {
    bool enabled = false;
    {
        std::scoped_lock lock(mutex_);
        sink_ = &sink;
        enabled = settings_.enableMedia;
    }
    if (enabled && service_) {
        service_->Start([this](const std::optional<MediaPayload>& session) {
            OnSessionChanged(session);
        });
    }
}

void MediaActivityProvider::Stop() noexcept {
    if (service_) {
        service_->Stop();
    }
    IActivitySink* oldSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        oldSink = sink_;
        sink_ = nullptr;
    }
    if (oldSink != nullptr) {
        oldSink->WithdrawAllForProvider(ProviderId());
    }
}

void MediaActivityProvider::UpdateSettings(const ActivitySettings& settings) {
    bool wasEnabled = false;
    bool nowEnabled = settings.enableMedia;
    IActivitySink* currentSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        wasEnabled = settings_.enableMedia;
        settings_ = settings;
        currentSink = sink_;
    }
    if (wasEnabled && !nowEnabled) {
        if (service_) service_->Stop();
        if (currentSink) currentSink->WithdrawAllForProvider(ProviderId());
    } else if (!wasEnabled && nowEnabled && currentSink != nullptr && service_) {
        service_->Start([this](const std::optional<MediaPayload>& session) {
            OnSessionChanged(session);
        });
    }
}

void MediaActivityProvider::OnSessionChanged(const std::optional<MediaPayload>& session) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        if (!settings_.enableMedia || sink_ == nullptr) return;
        activeSink = sink_;
        activeSessionId_ = session.has_value() ? session->sessionId : "";
        if (session.has_value()) {
            ++publishedCount_;
        }
    }

    if (!session.has_value() || session->status == PlaybackStatus::Closed) {
        activeSink->WithdrawByKey(ProviderId(), "media.active");
        return;
    }

    MediaPayload clean = *session;
    if (clean.title.empty()) {
        clean.title = clean.sourceDisplayName.empty() ? "Media Playback" : clean.sourceDisplayName;
    }

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = "media.active";
    req.category = ActivityCategory::Persistent;
    req.priority = ActivityPriority::PersistentActivity;
    req.payload = std::move(clean);
    activeSink->PublishActivity(req);
}

bool MediaActivityProvider::HandleAction(const ActivityActionRequest& action) {
    if (!service_) return false;
    std::string sid = action.stringArgument;
    if (sid.empty()) {
        std::scoped_lock lock(mutex_);
        sid = activeSessionId_;
    }

    switch (action.kind) {
        case ActivityActionKind::MediaTogglePlayPause:
            return service_->TogglePlayPause(sid);
        case ActivityActionKind::MediaPlay:
            return service_->Play(sid);
        case ActivityActionKind::MediaPause:
            return service_->Pause(sid);
        case ActivityActionKind::MediaNext:
            return service_->NextTrack(sid);
        case ActivityActionKind::MediaPrevious:
            return service_->PreviousTrack(sid);
        case ActivityActionKind::MediaSeekToMs:
            return service_->SeekTo(sid, std::chrono::milliseconds{static_cast<std::int64_t>(action.numericArgument)});
        case ActivityActionKind::MediaSelectSession:
            return service_->SelectActiveSession(action.stringArgument);
        default:
            return false;
    }
}

// ============================================================================
// AudioActivityProvider
// ============================================================================

AudioActivityProvider::AudioActivityProvider(
    std::shared_ptr<IAudioService> service,
    ActivitySettings settings)
    : service_(std::move(service)), settings_(settings) {}

ProviderHealthSnapshot AudioActivityProvider::Health() const {
    std::scoped_lock lock(mutex_);
    if (!settings_.enableVolume) {
        return {ProviderId(), ProviderHealthStatus::DisabledByUser, "Volume HUD disabled in Settings", publishedCount_, 0};
    }
    if (!service_) {
        return {ProviderId(), ProviderHealthStatus::Stopped, "No audio service bound", publishedCount_, 0};
    }
    auto h = service_->Health();
    h.providerId = ProviderId();
    h.eventsPublished = publishedCount_;
    return h;
}

void AudioActivityProvider::Start(IActivitySink& sink) {
    bool enabled = false;
    {
        std::scoped_lock lock(mutex_);
        sink_ = &sink;
        enabled = settings_.enableVolume;
    }
    if (enabled && service_) {
        service_->Start([this](const VolumePayload& p, bool selfInitiated) {
            OnVolumeChanged(p, selfInitiated);
        });
    }
}

void AudioActivityProvider::Stop() noexcept {
    if (service_) {
        service_->Stop();
    }
    IActivitySink* oldSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        oldSink = sink_;
        sink_ = nullptr;
    }
    if (oldSink != nullptr) {
        oldSink->WithdrawAllForProvider(ProviderId());
    }
}

void AudioActivityProvider::UpdateSettings(const ActivitySettings& settings) {
    std::scoped_lock lock(mutex_);
    settings_ = settings;
}

void AudioActivityProvider::OnVolumeChanged(const VolumePayload& payload, bool /*initiatedByAura*/) {
    IActivitySink* activeSink = nullptr;
    std::uint32_t durationMs = 1800;
    {
        std::scoped_lock lock(mutex_);
        if (!settings_.enableVolume || sink_ == nullptr) return;

        // Suppress duplicate sub-0.4% callback jitter from Core Audio drivers
        if (lastLevel_ >= 0.0f &&
            std::abs(payload.levelNormalized - lastLevel_) < 0.004f &&
            payload.isMuted == lastMuted_) {
            return;
        }
        lastLevel_ = std::clamp(payload.levelNormalized, 0.0f, 1.0f);
        lastMuted_ = payload.isMuted;
        durationMs = settings_.volumeHudDurationMs;
        activeSink = sink_;
        ++publishedCount_;
    }

    VolumePayload normalized = payload;
    normalized.levelNormalized = std::clamp(normalized.levelNormalized, 0.0f, 1.0f);

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = "system.audio.master";
    req.category = ActivityCategory::Transient;
    req.priority = ActivityPriority::CriticalSystem;
    req.ttl = std::chrono::milliseconds{durationMs};
    req.slidingExpiration = true;
    req.payload = std::move(normalized);

    activeSink->PublishActivity(req);
}

bool AudioActivityProvider::HandleAction(const ActivityActionRequest& action) {
    if (!service_) return false;
    switch (action.kind) {
        case ActivityActionKind::AudioSetVolumeNormalized:
            return service_->SetMasterVolume(std::clamp(static_cast<float>(action.numericArgument), 0.0f, 1.0f));
        case ActivityActionKind::AudioToggleMute:
            return service_->ToggleMute();
        default:
            return false;
    }
}

// ============================================================================
// NotificationActivityProvider
// ============================================================================

NotificationActivityProvider::NotificationActivityProvider(
    std::shared_ptr<INotificationService> service,
    ActivitySettings activitySettings,
    NotificationSettings notificationSettings)
    : service_(std::move(service)),
      activitySettings_(activitySettings),
      notificationSettings_(std::move(notificationSettings)) {}

ProviderHealthSnapshot NotificationActivityProvider::Health() const {
    std::scoped_lock lock(mutex_);
    if (!activitySettings_.enableNotifications || !notificationSettings_.listenerEnabled) {
        return {ProviderId(), ProviderHealthStatus::DisabledByUser, "Notification listener is opt-in and currently off", publishedCount_, 0};
    }
    if (!service_) {
        return {ProviderId(), ProviderHealthStatus::Stopped, "No notification service bound", publishedCount_, 0};
    }
    auto h = service_->Health();
    h.providerId = ProviderId();
    h.eventsPublished = publishedCount_;
    return h;
}

void NotificationActivityProvider::Start(IActivitySink& sink) {
    bool shouldStart = false;
    {
        std::scoped_lock lock(mutex_);
        sink_ = &sink;
        shouldStart = activitySettings_.enableNotifications && notificationSettings_.listenerEnabled;
    }
    if (shouldStart && service_) {
        const bool ok = service_->Start(
            [this](const NotificationPayload& n) { OnNotificationArrived(n); },
            [this](std::uint32_t id) { OnNotificationRemoved(id); });
        std::scoped_lock lock(mutex_);
        started_ = ok;
    }
}

void NotificationActivityProvider::Stop() noexcept {
    if (service_) {
        service_->Stop();
    }
    IActivitySink* oldSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        started_ = false;
        oldSink = sink_;
        sink_ = nullptr;
    }
    if (oldSink != nullptr) {
        oldSink->WithdrawAllForProvider(ProviderId());
    }
}

void NotificationActivityProvider::UpdateSettings(
    const ActivitySettings& activitySettings,
    const NotificationSettings& notificationSettings) {
    bool needStart = false;
    bool needStop = false;
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        const bool wantActive = activitySettings.enableNotifications && notificationSettings.listenerEnabled;
        needStart = wantActive && !started_ && sink_ != nullptr;
        needStop = !wantActive && started_;
        activitySettings_ = activitySettings;
        notificationSettings_ = notificationSettings;
        activeSink = sink_;
    }
    if (needStop) {
        if (service_) service_->Stop();
        if (activeSink) activeSink->WithdrawAllForProvider(ProviderId());
        std::scoped_lock lock(mutex_);
        started_ = false;
    } else if (needStart && service_) {
        const bool ok = service_->Start(
            [this](const NotificationPayload& n) { OnNotificationArrived(n); },
            [this](std::uint32_t id) { OnNotificationRemoved(id); });
        std::scoped_lock lock(mutex_);
        started_ = ok;
    }
}

void NotificationActivityProvider::OnNotificationArrived(const NotificationPayload& notification) {
    IActivitySink* activeSink = nullptr;
    bool showBody = true;
    std::uint32_t ttlMs = 4500;
    {
        std::scoped_lock lock(mutex_);
        if (!activitySettings_.enableNotifications || !notificationSettings_.listenerEnabled || sink_ == nullptr) {
            return;
        }
        // Check per-app mute filter
        for (const auto& muted : notificationSettings_.mutedAppIds) {
            if (!muted.empty() && muted == notification.appUserModelId) {
                return;
            }
        }
        showBody = notificationSettings_.showBodyPreview;
        ttlMs = activitySettings_.notificationDurationMs;
        activeSink = sink_;
        ++publishedCount_;
    }

    NotificationPayload sanitized = notification;
    if (!showBody) {
        sanitized.bodyPreview = "Notification content hidden";
    }

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = "notif." + std::to_string(notification.windowsNotificationId);
    req.category = ActivityCategory::Transient;
    req.priority = ActivityPriority::StandardNotification;
    req.ttl = std::chrono::milliseconds{ttlMs};
    req.payload = std::move(sanitized);

    activeSink->PublishActivity(req);
}

void NotificationActivityProvider::OnNotificationRemoved(std::uint32_t windowsNotificationId) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
    }
    if (activeSink != nullptr) {
        activeSink->WithdrawByKey(ProviderId(), "notif." + std::to_string(windowsNotificationId));
    }
}

bool NotificationActivityProvider::HandleAction(const ActivityActionRequest& action) {
    if (!service_) return false;
    if (action.kind == ActivityActionKind::NotificationDismiss) {
        const auto id = static_cast<std::uint32_t>(action.numericArgument);
        OnNotificationRemoved(id);
        return service_->DismissNotification(id);
    }
    return false;
}

// ============================================================================
// ProgressActivityProvider
// ============================================================================

ProviderHealthSnapshot ProgressActivityProvider::Health() const {
    std::scoped_lock lock(mutex_);
    return {
        ProviderId(),
        (sink_ != nullptr) ? ProviderHealthStatus::Healthy : ProviderHealthStatus::Stopped,
        "Generic progress activity interface ready",
        publishedCount_,
        0};
}

void ProgressActivityProvider::Start(IActivitySink& sink) {
    std::scoped_lock lock(mutex_);
    sink_ = &sink;
}

void ProgressActivityProvider::Stop() noexcept {
    IActivitySink* oldSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        oldSink = sink_;
        sink_ = nullptr;
    }
    if (oldSink != nullptr) {
        oldSink->WithdrawAllForProvider(ProviderId());
    }
}

ActivityId ProgressActivityProvider::ReportProgress(const ProgressPayload& progress) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
        if (activeSink != nullptr) ++publishedCount_;
    }
    if (activeSink == nullptr || progress.taskId.empty()) return 0;

    ProgressPayload clean = progress;
    clean.progressNormalized = std::clamp(clean.progressNormalized, 0.0f, 1.0f);

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = "progress." + clean.taskId;
    req.category = ActivityCategory::Persistent;
    req.priority = ActivityPriority::PersistentActivity;
    req.payload = std::move(clean);
    return activeSink->PublishActivity(req);
}

void ProgressActivityProvider::CompleteTask(const std::string& taskId, const std::string& completionText) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
        if (activeSink != nullptr) ++publishedCount_;
    }
    if (activeSink == nullptr || taskId.empty()) return;

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = "progress." + taskId;
    req.category = ActivityCategory::Transient;
    req.priority = ActivityPriority::StandardNotification;
    req.ttl = std::chrono::milliseconds{2500};
    req.payload = ProgressPayload{
        .taskId = taskId,
        .title = completionText,
        .statusText = "100%",
        .progressNormalized = 1.0f,
        .indeterminate = false,
        .cancellable = false};
    activeSink->PublishActivity(req);
}

void ProgressActivityProvider::RemoveTask(const std::string& taskId) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
    }
    if (activeSink != nullptr && !taskId.empty()) {
        activeSink->WithdrawByKey(ProviderId(), "progress." + taskId);
    }
}

bool ProgressActivityProvider::HandleAction(const ActivityActionRequest& action) {
    if (action.kind == ActivityActionKind::ProgressCancel && !action.stringArgument.empty()) {
        std::function<void(const std::string&)> cb;
        {
            std::scoped_lock lock(mutex_);
            cb = cancelHandler_;
        }
        RemoveTask(action.stringArgument);
        if (cb) cb(action.stringArgument);
        return true;
    }
    return false;
}

void ProgressActivityProvider::SetCancelHandler(std::function<void(const std::string& taskId)> onCancel) {
    std::scoped_lock lock(mutex_);
    cancelHandler_ = std::move(onCancel);
}

} // namespace aura::core
