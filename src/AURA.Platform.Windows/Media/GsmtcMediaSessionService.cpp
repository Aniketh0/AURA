#include "GsmtcMediaSessionService.h"

#ifdef _WIN32
#include <winrt/Windows.Storage.Streams.h>

namespace aura::platform::windows {

namespace {

constexpr std::uint32_t kMaxArtworkBytes = 2u * 1024u * 1024u; // 2 MB cap

std::string CleanAppDisplayName(const std::string& aumid) {
    if (aumid.empty()) return "Media Player";
    auto slashPos = aumid.find_last_of("\\/");
    std::string base = (slashPos == std::string::npos) ? aumid : aumid.substr(slashPos + 1);
    if (base.size() > 4 && base.substr(base.size() - 4) == ".exe") {
        base.resize(base.size() - 4);
    }
    if (!base.empty() && base[0] >= 'a' && base[0] <= 'z') {
        base[0] = static_cast<char>(base[0] - ('a' - 'A'));
    }
    return base;
}

aura::core::PlaybackStatus MapPlaybackStatus(
    winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus st) noexcept {
    using S = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionPlaybackStatus;
    switch (st) {
        case S::Playing: return aura::core::PlaybackStatus::Playing;
        case S::Paused: return aura::core::PlaybackStatus::Paused;
        case S::Stopped: return aura::core::PlaybackStatus::Stopped;
        case S::Changing:
        case S::Opened: return aura::core::PlaybackStatus::Changing;
        case S::Closed:
        default: return aura::core::PlaybackStatus::Closed;
    }
}

} // namespace

GsmtcMediaSessionService::~GsmtcMediaSessionService() {
    Stop();
}

bool GsmtcMediaSessionService::Start(SessionCallback onSessionUpdated) {
    {
        std::scoped_lock lock(mutex_);
        callback_ = std::move(onSessionUpdated);
        status_ = aura::core::ProviderHealthStatus::Healthy;
        statusDetail_ = "Requesting GSMTC session manager";
    }
    InitializeAsync();
    return true;
}

winrt::fire_and_forget GsmtcMediaSessionService::InitializeAsync() {
    try {
        auto mgr = co_await SessionManager::RequestAsync();
        if (!mgr) {
            std::scoped_lock lock(mutex_);
            status_ = aura::core::ProviderHealthStatus::UnsupportedByOs;
            statusDetail_ = "GSMTC SessionManager returned null (Media Feature Pack may be absent)";
            co_return;
        }

        {
            std::scoped_lock lock(mutex_);
            if (!callback_) co_return; // Stopped while awaiting
            manager_ = mgr;
            currentSessionChangedToken_ = manager_.CurrentSessionChanged(
                [this](const SessionManager&, const auto&) { RefreshActiveSessionAsync(); });
            sessionsChangedToken_ = manager_.SessionsChanged(
                [this](const SessionManager&, const auto&) { RefreshActiveSessionAsync(); });
            status_ = aura::core::ProviderHealthStatus::Healthy;
            statusDetail_ = "Connected to Windows GSMTC";
        }
        RefreshActiveSessionAsync();
    } catch (...) {
        std::scoped_lock lock(mutex_);
        status_ = aura::core::ProviderHealthStatus::Degraded;
        statusDetail_ = "Exception initializing GSMTC SessionManager";
        ++errorCount_;
    }
}

void GsmtcMediaSessionService::DetachActiveSessionEventsLocked() noexcept {
    if (subscribedSession_) {
        try {
            if (mediaPropsToken_.value != 0) subscribedSession_.MediaPropertiesChanged(mediaPropsToken_);
            if (playbackInfoToken_.value != 0) subscribedSession_.PlaybackInfoChanged(playbackInfoToken_);
            if (timelineToken_.value != 0) subscribedSession_.TimelinePropertiesChanged(timelineToken_);
        } catch (...) {
        }
        mediaPropsToken_ = {};
        playbackInfoToken_ = {};
        timelineToken_ = {};
        subscribedSession_ = nullptr;
    }
}

void GsmtcMediaSessionService::AttachActiveSessionEventsLocked(const Session& session) {
    if (subscribedSession_ == session) return;
    DetachActiveSessionEventsLocked();
    if (!session) return;

    subscribedSession_ = session;
    mediaPropsToken_ = subscribedSession_.MediaPropertiesChanged(
        [this](const Session&, const auto&) { RefreshActiveSessionAsync(); });
    playbackInfoToken_ = subscribedSession_.PlaybackInfoChanged(
        [this](const Session&, const auto&) { RefreshActiveSessionAsync(); });
    timelineToken_ = subscribedSession_.TimelinePropertiesChanged(
        [this](const Session&, const auto&) { RefreshActiveSessionAsync(); });
}

GsmtcMediaSessionService::Session GsmtcMediaSessionService::ResolveTargetSession(
    const std::string& requestedSessionId) const {
    if (!manager_) return nullptr;
    const auto sessions = manager_.GetSessions();
    if (!requestedSessionId.empty()) {
        for (const auto& s : sessions) {
            if (winrt::to_string(s.SourceAppUserModelId()) == requestedSessionId) {
                return s;
            }
        }
    }
    return manager_.GetCurrentSession();
}

winrt::fire_and_forget GsmtcMediaSessionService::RefreshActiveSessionAsync() {
    Session active{nullptr};
    std::vector<aura::core::MediaSessionSummary> summaries;
    SessionCallback cbCopy;

    try {
        {
            std::scoped_lock lock(mutex_);
            if (!manager_ || !callback_) co_return;
            cbCopy = callback_;
            active = ResolveTargetSession(userPinnedSessionId_);
            AttachActiveSessionEventsLocked(active);

            const auto all = manager_.GetSessions();
            const std::string activeId = active ? winrt::to_string(active.SourceAppUserModelId()) : "";
            for (const auto& s : all) {
                const std::string sid = winrt::to_string(s.SourceAppUserModelId());
                summaries.push_back(aura::core::MediaSessionSummary{
                    .sessionId = sid,
                    .sourceAppId = sid,
                    .displayName = CleanAppDisplayName(sid),
                    .isCurrent = (sid == activeId)});
            }
        }

        if (!active) {
            cbCopy(std::nullopt);
            co_return;
        }

        aura::core::MediaPayload payload{};
        payload.sessionId = winrt::to_string(active.SourceAppUserModelId());
        payload.sourceAppId = payload.sessionId;
        payload.sourceDisplayName = CleanAppDisplayName(payload.sessionId);
        payload.availableSessions = std::move(summaries);

        if (const auto playback = active.GetPlaybackInfo()) {
            payload.status = MapPlaybackStatus(playback.PlaybackStatus());
            if (const auto ctrls = playback.Controls()) {
                payload.canPlay = ctrls.IsPlayEnabled();
                payload.canPause = ctrls.IsPauseEnabled();
                payload.canNext = ctrls.IsNextEnabled();
                payload.canPrevious = ctrls.IsPreviousEnabled();
                payload.canSeek = ctrls.IsPlaybackPositionEnabled();
            }
        }

        if (const auto timeline = active.GetTimelineProperties()) {
            const auto posMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                timeline.Position() - timeline.StartTime());
            const auto durMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                timeline.EndTime() - timeline.StartTime());
            payload.position = std::max(std::chrono::milliseconds{0}, posMs);
            payload.duration = std::max(std::chrono::milliseconds{0}, durMs);
        }

        if (const auto props = co_await active.TryGetMediaPropertiesAsync()) {
            payload.title = winrt::to_string(props.Title());
            payload.artist = winrt::to_string(props.Artist());
            payload.albumTitle = winrt::to_string(props.AlbumTitle());

            if (const auto thumbRef = props.Thumbnail()) {
                const auto stream = co_await thumbRef.OpenReadAsync();
                if (stream && stream.Size() > 0 && stream.Size() <= kMaxArtworkBytes) {
                    const auto byteLen = static_cast<std::uint32_t>(stream.Size());
                    winrt::Windows::Storage::Streams::DataReader reader(stream);
                    co_await reader.LoadAsync(byteLen);
                    payload.artworkPngOrJpeg.resize(byteLen);
                    reader.ReadBytes(payload.artworkPngOrJpeg);
                    reader.Close();
                }
            }
        }

        cbCopy(payload);
    } catch (...) {
        std::scoped_lock lock(mutex_);
        ++errorCount_;
    }
}

void GsmtcMediaSessionService::Stop() noexcept {
    std::scoped_lock lock(mutex_);
    callback_ = nullptr;
    DetachActiveSessionEventsLocked();
    if (manager_) {
        try {
            if (currentSessionChangedToken_.value != 0) manager_.CurrentSessionChanged(currentSessionChangedToken_);
            if (sessionsChangedToken_.value != 0) manager_.SessionsChanged(sessionsChangedToken_);
        } catch (...) {
        }
        currentSessionChangedToken_ = {};
        sessionsChangedToken_ = {};
        manager_ = nullptr;
    }
    status_ = aura::core::ProviderHealthStatus::Stopped;
    statusDetail_ = "Stopped";
}

aura::core::ProviderHealthSnapshot GsmtcMediaSessionService::Health() const {
    std::scoped_lock lock(mutex_);
    return {"windows.media.gsmtc", status_, statusDetail_, 0, errorCount_};
}

bool GsmtcMediaSessionService::Play(const std::string& sessionId) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try { return s.TryPlayAsync().get(); } catch (...) { return false; }
}

bool GsmtcMediaSessionService::Pause(const std::string& sessionId) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try { return s.TryPauseAsync().get(); } catch (...) { return false; }
}

bool GsmtcMediaSessionService::TogglePlayPause(const std::string& sessionId) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try { return s.TryTogglePlayPauseAsync().get(); } catch (...) { return false; }
}

bool GsmtcMediaSessionService::NextTrack(const std::string& sessionId) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try { return s.TrySkipNextAsync().get(); } catch (...) { return false; }
}

bool GsmtcMediaSessionService::PreviousTrack(const std::string& sessionId) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try { return s.TrySkipPreviousAsync().get(); } catch (...) { return false; }
}

bool GsmtcMediaSessionService::SeekTo(const std::string& sessionId, std::chrono::milliseconds position) {
    Session s{nullptr};
    {
        std::scoped_lock lock(mutex_);
        s = ResolveTargetSession(sessionId);
    }
    if (!s) return false;
    try {
        // GSMTC TryChangePlaybackPositionAsync expects 100-nanosecond ticks
        const std::int64_t ticks100ns = std::max<std::int64_t>(0, position.count()) * 10'000LL;
        return s.TryChangePlaybackPositionAsync(ticks100ns).get();
    } catch (...) {
        return false;
    }
}

bool GsmtcMediaSessionService::SelectActiveSession(const std::string& sessionId) {
    {
        std::scoped_lock lock(mutex_);
        userPinnedSessionId_ = sessionId;
    }
    RefreshActiveSessionAsync();
    return true;
}

} // namespace aura::platform::windows
#endif
