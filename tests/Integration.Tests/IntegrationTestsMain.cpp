#include "../TestHarness.h"

#include "../../src/AURA.Core/Display/DisplayModeManager.h"
#include "../../src/AURA.Core/Orchestrator/ActivityOrchestrator.h"
#include "../../src/AURA.Core/Providers/BuiltInProviders.h"

using namespace aura::core;
using namespace std::chrono_literals;

namespace {

class MockMediaService final : public IMediaSessionService {
public:
    bool Start(SessionCallback cb) override {
        cb_ = std::move(cb);
        running_ = true;
        return true;
    }
    void Stop() noexcept override { running_ = false; }
    ProviderHealthSnapshot Health() const override {
        return {"mock.media", running_ ? ProviderHealthStatus::Healthy : ProviderHealthStatus::Stopped, "OK", 0, 0};
    }
    bool Play(const std::string&) override { ++playCalls; return true; }
    bool Pause(const std::string&) override { ++pauseCalls; return true; }
    bool TogglePlayPause(const std::string&) override { ++toggleCalls; return true; }
    bool NextTrack(const std::string&) override { ++nextCalls; return true; }
    bool PreviousTrack(const std::string&) override { ++prevCalls; return true; }
    bool SeekTo(const std::string&, std::chrono::milliseconds pos) override { lastSeek = pos; return true; }
    bool SelectActiveSession(const std::string& sid) override { selectedSession = sid; return true; }

    void Emit(const std::optional<MediaPayload>& p) { if (cb_) cb_(p); }

    int playCalls{0}, pauseCalls{0}, toggleCalls{0}, nextCalls{0}, prevCalls{0};
    std::chrono::milliseconds lastSeek{0};
    std::string selectedSession;
private:
    SessionCallback cb_;
    bool running_{false};
};

class MockAudioService final : public IAudioService {
public:
    bool Start(VolumeCallback cb) override { cb_ = std::move(cb); running_ = true; return true; }
    void Stop() noexcept override { running_ = false; }
    ProviderHealthSnapshot Health() const override {
        return {"mock.audio", running_ ? ProviderHealthStatus::Healthy : ProviderHealthStatus::Stopped, "OK", 0, 0};
    }
    VolumePayload CurrentVolume() const override { return current_; }
    bool SetMasterVolume(float lvl) override {
        current_.levelNormalized = lvl;
        if (cb_) cb_(current_, true);
        return true;
    }
    bool SetMute(bool m) override { current_.isMuted = m; if (cb_) cb_(current_, true); return true; }
    bool ToggleMute() override { return SetMute(!current_.isMuted); }

    void SimulateExternalHardwareVolume(float lvl, bool muted = false) {
        current_ = {lvl, muted, "Speakers (Realtek)"};
        if (cb_) cb_(current_, false);
    }

private:
    VolumeCallback cb_;
    VolumePayload current_{0.5f, false, "Speakers"};
    bool running_{false};
};

class MockNotificationService final : public INotificationService {
public:
    NotificationAccessState accessState{NotificationAccessState::Allowed};
    std::uint32_t lastDismissedId{0};

    NotificationAccessState QueryAccessState() const override { return accessState; }
    NotificationAccessState RequestAccess() override { return accessState; }
    bool Start(NotificationArrivedCallback onArr, NotificationRemovedCallback onRem) override {
        if (accessState != NotificationAccessState::Allowed) return false;
        onArrived_ = std::move(onArr);
        onRemoved_ = std::move(onRem);
        return true;
    }
    void Stop() noexcept override {}
    ProviderHealthSnapshot Health() const override {
        const auto st = (accessState == NotificationAccessState::Allowed)
            ? ProviderHealthStatus::Healthy
            : ProviderHealthStatus::UnavailableUnpackaged;
        return {"mock.notif", st, "Mock listener", 0, 0};
    }
    bool DismissNotification(std::uint32_t id) override { lastDismissedId = id; return true; }

    void EmitToast(const NotificationPayload& p) { if (onArrived_) onArrived_(p); }

private:
    NotificationArrivedCallback onArrived_;
    NotificationRemovedCallback onRemoved_;
};

} // namespace

AURA_TEST(EndToEndProviderPipeline_MediaAudioNotificationAndActionDispatch) {
    auto orchestrator = std::make_shared<ActivityOrchestrator>();
    auto themeEngine = std::make_shared<ThemeEngine>();

    AuraConfig cfg{};
    cfg.notifications.listenerEnabled = true;
    cfg.notifications.mutedAppIds = {"Muted.SpamApp"};
    cfg.notifications.showBodyPreview = false; // Verify privacy body masking

    auto mockMedia = std::make_shared<MockMediaService>();
    auto mockAudio = std::make_shared<MockAudioService>();
    auto mockNotif = std::make_shared<MockNotificationService>();
    auto progressProv = std::make_shared<ProgressActivityProvider>();

    orchestrator->RegisterProvider(std::make_shared<MediaActivityProvider>(mockMedia, cfg.activities));
    orchestrator->RegisterProvider(std::make_shared<AudioActivityProvider>(mockAudio, cfg.activities));
    orchestrator->RegisterProvider(std::make_shared<NotificationActivityProvider>(mockNotif, cfg.activities, cfg.notifications));
    orchestrator->RegisterProvider(progressProv);

    DisplayModeManager modeMgr(orchestrator, themeEngine, cfg);

    // 1. Media session starts -> island transitions Idle -> Compact
    mockMedia->Emit(MediaPayload{
        .sessionId = "edge.exe",
        .sourceDisplayName = "Microsoft Edge",
        .title = "Synthwave Radio",
        .artist = "Lofi Girl",
        .status = PlaybackStatus::Playing});
    AURA_REQUIRE(modeMgr.CurrentFrame().visualState == IslandVisualState::Compact);

    // 2. Dispatch transport controls back through orchestrator -> reaches MockMediaService
    AURA_REQUIRE(orchestrator->DispatchAction({
        .providerId = "windows.media.gsmtc",
        .kind = ActivityActionKind::MediaNext}));
    AURA_REQUIRE(mockMedia->nextCalls == 1);
    AURA_REQUIRE(orchestrator->DispatchAction({
        .providerId = "windows.media.gsmtc",
        .kind = ActivityActionKind::MediaSeekToMs,
        .numericArgument = 42000.0}));
    AURA_REQUIRE(mockMedia->lastSeek.count() == 42000);

    // 3. Muted app toast is ignored; allowed app toast masks body preview per privacy setting
    mockNotif->EmitToast({
        .windowsNotificationId = 50,
        .appUserModelId = "Muted.SpamApp",
        .title = "Buy now",
        .bodyPreview = "Secret"});
    AURA_REQUIRE(std::holds_alternative<MediaPayload>(modeMgr.CurrentFrame().activities.primaryActivity->payload));

    mockNotif->EmitToast({
        .windowsNotificationId = 51,
        .appUserModelId = "Signal.Desktop",
        .appDisplayName = "Signal",
        .title = "Alice",
        .bodyPreview = "Private message text"});
    {
        const auto frame = modeMgr.CurrentFrame();
        AURA_REQUIRE(frame.visualState == IslandVisualState::Expanded);
        const auto& np = std::get<NotificationPayload>(frame.activities.primaryActivity->payload);
        AURA_REQUIRE(np.bodyPreview == "Notification content hidden");
    }

    // 4. Duplicate sub-0.4% audio jitter suppressed; real volume change shows HUD
    mockAudio->SimulateExternalHardwareVolume(0.600f);
    const auto revAfterFirstVol = orchestrator->Snapshot().revision;
    mockAudio->SimulateExternalHardwareVolume(0.602f); // < 0.004 jitter -> suppressed!
    AURA_REQUIRE(orchestrator->Snapshot().revision == revAfterFirstVol);

    orchestrator->UnregisterAllProviders();
}

AURA_TEST(MultiMonitorAndPerMonitorDpi_PositioningHitTestAndDisconnectFallback) {
    MonitorDescriptor primary150{
        .monitorId = "\\\\.\\DISPLAY1",
        .friendlyName = "4K Primary 150%",
        .isPrimary = true,
        .bounds = {0, 0, 3840, 2160},
        .workArea = {0, 0, 3840, 2088},
        .dpiX = 144, // 150% scale = 1.5x
        .dpiY = 144};

    MonitorDescriptor secondaryLeft125{
        .monitorId = "\\\\.\\DISPLAY2",
        .friendlyName = "Left Ultrawide 125%",
        .isPrimary = false,
        .bounds = {-2560, 0, 2560, 1440},
        .workArea = {-2560, 0, 2560, 1390},
        .dpiX = 120, // 125% scale = 1.25x
        .dpiY = 120};

    AuraConfig cfg{};
    cfg.display.preferredMonitorId = "\\\\.\\DISPLAY2";
    cfg.displayMode.activeMode = DisplayMode::Notch;

    // Target secondary monitor on negative virtual coordinates (-2560..0)
    const auto selected = ViewportGeometryCalculator::SelectTargetMonitor(
        {primary150, secondaryLeft125}, cfg.display.preferredMonitorId);
    AURA_REQUIRE(selected.monitorId == "\\\\.\\DISPLAY2");

    const auto notchGeo = ViewportGeometryCalculator::ComputeTarget(
        selected, cfg, IslandVisualState::Idle);
    // Notch MUST anchor strictly at top y = 0 of secondary monitor, horizontally centered around x = -1280
    AURA_REQUIRE(notchGeo.surfaceScreenPhysical.y == 0);
    const std::int32_t expectedWidthPx = ViewportGeometryCalculator::DipToPhysical(208.0f, 1.25f); // 260 px
    AURA_REQUIRE(notchGeo.surfaceScreenPhysical.width == expectedWidthPx);
    AURA_REQUIRE(notchGeo.surfaceScreenPhysical.x == -2560 + (2560 - expectedWidthPx) / 2);

    // Hit-test inside Notch center -> InteractiveSurface; in outer canvas shadow margin -> TransparentPassThrough!
    AURA_REQUIRE(HitTestGeometry::EvaluatePhysicalPoint(-1280, 12, notchGeo, 1.25f) ==
                 HitZone::InteractiveSurface);
    AURA_REQUIRE(HitTestGeometry::EvaluatePhysicalPoint(
                     notchGeo.canvasPhysicalBounds.x + 2,
                     notchGeo.canvasPhysicalBounds.Bottom() - 2,
                     notchGeo,
                     1.25f) == HitZone::TransparentPassThrough);

    // Simulate unplugging DISPLAY2 -> falls back cleanly to DISPLAY1 without mutating saved preference
    const auto fallback = ViewportGeometryCalculator::SelectTargetMonitor(
        {primary150}, cfg.display.preferredMonitorId);
    AURA_REQUIRE(fallback.monitorId == "\\\\.\\DISPLAY1");
    AURA_REQUIRE(cfg.display.preferredMonitorId == "\\\\.\\DISPLAY2");
}

AURA_TEST(FullscreenClassifier_MaximizedNeverHidesWhileGamesAndFullscreenVideoDo) {
    MonitorDescriptor mon{
        .monitorId = "\\\\.\\DISPLAY1",
        .isPrimary = true,
        .bounds = {0, 0, 2560, 1440},
        .workArea = {0, 0, 2560, 1392}, // 48px taskbar visible
        .dpiX = 96,
        .dpiY = 96};

    // Case 1: Maximized browser/IDE occupying workArea with WS_MAXIMIZE -> MUST NOT suppress AURA!
    ForegroundWindowObservation maximizedBrowser{
        .hasForegroundWindow = true,
        .isMaximizedStyle = true,
        .hasCaptionOrThickFrame = true,
        .windowBounds = {-8, -8, 2576, 1408}, // Standard Win32 maximized frame overhang over rcWork
        .osState = OsNotificationState::AcceptsNotifications};
    const auto cMax = FullscreenClassifier::Classify(maximizedBrowser, mon);
    AURA_REQUIRE(cMax == ForegroundClassification::MaximizedWindow);
    AURA_REQUIRE(!FullscreenClassifier::ShouldSuppressOverlay(
        cMax, FullscreenBehaviorPolicy::HideInFullscreenApps, false));

    // Case 2: Borderless F11 fullscreen video covering full rcMonitor without frame -> suppresses!
    ForegroundWindowObservation fullscreenVideo{
        .hasForegroundWindow = true,
        .isMaximizedStyle = false,
        .hasCaptionOrThickFrame = false,
        .windowBounds = {0, 0, 2560, 1440},
        .osState = OsNotificationState::BusyFullscreenApp};
    const auto cVid = FullscreenClassifier::Classify(fullscreenVideo, mon);
    AURA_REQUIRE(cVid == ForegroundClassification::FullscreenApplication);
    AURA_REQUIRE(FullscreenClassifier::ShouldSuppressOverlay(
        cVid, FullscreenBehaviorPolicy::HideInFullscreenApps, false));
    // Under HideInGamesAndPresentations only, F11 browser stays visible unless D3D/Presentation:
    AURA_REQUIRE(!FullscreenClassifier::ShouldSuppressOverlay(
        cVid, FullscreenBehaviorPolicy::HideInGamesAndPresentations, false));

    // Case 3: Exclusive D3D game -> suppresses in both policies!
    ForegroundWindowObservation d3dGame{
        .hasForegroundWindow = true,
        .hasCaptionOrThickFrame = false,
        .windowBounds = {0, 0, 2560, 1440},
        .osState = OsNotificationState::RunningD3dFullscreen};
    const auto cGame = FullscreenClassifier::Classify(d3dGame, mon);
    AURA_REQUIRE(cGame == ForegroundClassification::FullscreenGameOrPresentation);
    AURA_REQUIRE(FullscreenClassifier::ShouldSuppressOverlay(
        cGame, FullscreenBehaviorPolicy::HideInGamesAndPresentations, false));
}

int main() {
    return aura::testing::RunAllTests("AURA Integration & Window/Display Contract Tests");
}
