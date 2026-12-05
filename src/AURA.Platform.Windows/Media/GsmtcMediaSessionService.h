#pragma once

#include "../../AURA.Core/Providers/ProviderContracts.h"

#include <mutex>
#include <string>
#include <vector>

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#endif

namespace aura::platform::windows {

class GsmtcMediaSessionService final : public aura::core::IMediaSessionService {
public:
    GsmtcMediaSessionService() = default;
    ~GsmtcMediaSessionService() override;

    bool Start(SessionCallback onSessionUpdated) override;
    void Stop() noexcept override;
    [[nodiscard]] aura::core::ProviderHealthSnapshot Health() const override;

    bool Play(const std::string& sessionId) override;
    bool Pause(const std::string& sessionId) override;
    bool TogglePlayPause(const std::string& sessionId) override;
    bool NextTrack(const std::string& sessionId) override;
    bool PreviousTrack(const std::string& sessionId) override;
    bool SeekTo(const std::string& sessionId, std::chrono::milliseconds position) override;
    bool SelectActiveSession(const std::string& sessionId) override;

private:
#ifdef _WIN32
    using SessionManager = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager;
    using Session = winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSession;

    winrt::fire_and_forget InitializeAsync();
    winrt::fire_and_forget RefreshActiveSessionAsync();
    void AttachActiveSessionEventsLocked(const Session& session);
    void DetachActiveSessionEventsLocked() noexcept;
    [[nodiscard]] Session ResolveTargetSession(const std::string& requestedSessionId) const;

    SessionManager manager_{nullptr};
    Session subscribedSession_{nullptr};
    winrt::event_token currentSessionChangedToken_{};
    winrt::event_token sessionsChangedToken_{};
    winrt::event_token mediaPropsToken_{};
    winrt::event_token playbackInfoToken_{};
    winrt::event_token timelineToken_{};
#endif

    mutable std::mutex mutex_;
    SessionCallback callback_{};
    std::string userPinnedSessionId_{};
    aura::core::ProviderHealthStatus status_{aura::core::ProviderHealthStatus::Stopped};
    std::string statusDetail_{"Not started"};
    std::uint64_t errorCount_{0};
};

} // namespace aura::platform::windows
