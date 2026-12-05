#include "AuraApplicationCoordinator.h"
#include "../../AURA.Persistence/Themes/ThemeJsonSerializer.h"
#include "../../AURA.Platform.Windows/SystemEvents/OsCompatibilityProbe.h"

#include <chrono>

namespace aura::app {

AuraApplicationCoordinator::AuraApplicationCoordinator() = default;

AuraApplicationCoordinator::~AuraApplicationCoordinator() {
    Shutdown();
}

#ifdef _WIN32
void AuraApplicationCoordinator::LoadBuiltInThemeFilesIntoEngine() {
    wchar_t exePathBuf[MAX_PATH]{};
    ::GetModuleFileNameW(nullptr, exePathBuf, MAX_PATH);
    const std::filesystem::path exeDir = std::filesystem::path(exePathBuf).parent_path();
    const std::filesystem::path themesDir = exeDir / L"assets" / L"themes";

    for (const char* name : {"obsidian.json", "glass.json", "neon.json", "minimal.json"}) {
        const auto candidate = themesDir / name;
        if (std::filesystem::exists(candidate)) {
            if (auto loaded = aura::persistence::ThemeJsonSerializer::LoadFromFile(candidate)) {
                themeEngine_->RegisterCustomTheme(std::move(*loaded));
            }
        }
    }
}

bool AuraApplicationCoordinator::InitializeAndShowOverlay(
    const winrt::Microsoft::UI::Xaml::Window& overlayWindow) {
    if (!overlayWindow) return false;
    overlayWindow_ = overlayWindow;
    dispatcherQueue_ = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();

    diagnostics_ = std::make_shared<aura::core::DiagnosticsCollector>();
    const auto osVer = aura::platform::windows::OsCompatibilityProbe::QueryOsVersion();
    diagnostics_->Log(
        aura::core::LogSeverity::Info,
        "Bootstrap",
        "Starting AURA on Windows build " + std::to_string(osVer.build) +
            (aura::platform::windows::OsCompatibilityProbe::HasPackageIdentity()
                 ? " (Packaged MSIX)"
                 : " (Unpackaged)"));

    const auto cfgDir = aura::platform::windows::OsCompatibilityProbe::ResolveConfigDirectory();
    settingsStore_ = std::make_shared<aura::persistence::JsonSettingsStore>(cfgDir / L"settings.json");
    const auto loadRes = settingsStore_->Load();
    diagnostics_->Log(aura::core::LogSeverity::Info, "SettingsStore", loadRes.diagnosticNote);

    themeEngine_ = std::make_shared<aura::core::ThemeEngine>();
    LoadBuiltInThemeFilesIntoEngine();

    orchestrator_ = std::make_shared<aura::core::ActivityOrchestrator>();
    timerService_ = std::make_shared<aura::core::SteadyTimerService>();
    progressProvider_ = std::make_shared<aura::core::ProgressActivityProvider>();

    // Restore any running/paused timers persisted from previous session
    const auto wallEpochMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    if (!loadRes.config.persistedTimers.empty()) {
        timerService_->RestoreState(loadRes.config.persistedTimers, wallEpochMs);
    }

    mediaService_ = std::make_shared<aura::platform::windows::GsmtcMediaSessionService>();
    audioService_ = std::make_shared<aura::platform::windows::CoreAudioEndpointService>();
    notificationService_ = std::make_shared<aura::platform::windows::WindowsNotificationService>();
    displayService_ = std::make_shared<aura::platform::windows::Win32DisplayAndFullscreenService>();
    startupService_ = std::make_shared<aura::platform::windows::PackagedStartupService>();

    mediaProvider_ = std::make_shared<aura::core::MediaActivityProvider>(
        mediaService_, loadRes.config.activities);
    audioProvider_ = std::make_shared<aura::core::AudioActivityProvider>(
        audioService_, loadRes.config.activities);
    notificationProvider_ = std::make_shared<aura::core::NotificationActivityProvider>(
        notificationService_, loadRes.config.activities, loadRes.config.notifications);

    modeManager_ = std::make_shared<aura::core::DisplayModeManager>(
        orchestrator_, themeEngine_, loadRes.config);
    modeManager_->UpdateMonitors(displayService_->EnumerateMonitors());

    settingsController_ = std::make_unique<aura::ui::SettingsWindowController>(
        aura::ui::SettingsDependencies{
            .modeManager = modeManager_,
            .themeEngine = themeEngine_,
            .orchestrator = orchestrator_,
            .settingsStore = settingsStore_,
            .displayService = displayService_,
            .notificationService = notificationService_,
            .startupService = startupService_,
            .diagnostics = diagnostics_,
            .onConfigApplied = [this](const aura::core::AuraConfig& updated) {
                HandleRuntimeConfigApplied(updated);
            }});

    contentPresenter_ = std::make_shared<aura::ui::ActivityContentPresenter>(
        orchestrator_,
        timerService_,
        [this]() {
            if (settingsController_) settingsController_->ShowOrActivate();
        });

    notchRenderer_ = std::make_shared<aura::ui::NotchRenderer>(contentPresenter_, modeManager_);
    islandRenderer_ = std::make_shared<aura::ui::DynamicIslandRenderer>(contentPresenter_, modeManager_);

    rootOverlayCanvas_ = winrt::Microsoft::UI::Xaml::Controls::Grid();
    rootOverlayCanvas_.Background(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(
        winrt::Windows::UI::Color{0, 0, 0, 0}));
    rootOverlayCanvas_.Children().Append(notchRenderer_->VisualRoot());
    rootOverlayCanvas_.Children().Append(islandRenderer_->VisualRoot());
    overlayWindow_.Content(rootOverlayCanvas_);

    modeManager_->RegisterRenderer(notchRenderer_);
    modeManager_->RegisterRenderer(islandRenderer_);

    // Attach native Win32/DWM per-pixel transparent topmost non-activating overlay host
    const bool attached = overlayHost_.AttachToWinUiWindow(
        overlayWindow_,
        loadRes.config,
        aura::platform::windows::OverlayHostCallbacks{
            .onEmergencyExitRequested = [this]() {
                diagnostics_->Log(aura::core::LogSeverity::Warning, "Lifecycle", "Emergency exit triggered");
                Shutdown();
                winrt::Microsoft::UI::Xaml::Application::Current().Exit();
            },
            .onDisplayOrDpiChanged = [this]() {
                if (displayService_) displayService_->NotifyDisplayTopologyChanged();
            },
            .onHoverStripTriggered = [this]() {
                if (dispatcherQueue_) {
                    dispatcherQueue_.TryEnqueue([this]() {
                        modeManager_->OnPointerEntered(aura::core::SteadyClock::now());
                        EnsureFrameTimerRunning();
                    });
                }
            },
            .onOutsideClickDetected = [this]() {
                if (dispatcherQueue_) {
                    dispatcherQueue_.TryEnqueue([this]() {
                        modeManager_->OnOutsideClick(aura::core::SteadyClock::now());
                        EnsureFrameTimerRunning();
                    });
                }
            },
            .onTrayModeSwitchRequested = [this](aura::core::DisplayMode newMode) {
                if (dispatcherQueue_) {
                    dispatcherQueue_.TryEnqueue([this, newMode]() {
                        modeManager_->SetMode(newMode);
                        settingsStore_->Save(modeManager_->CurrentConfiguration());
                        EnsureFrameTimerRunning();
                    });
                }
            },
            .onTrayOpenSettingsRequested = [this]() {
                if (dispatcherQueue_) {
                    dispatcherQueue_.TryEnqueue([this]() {
                        if (settingsController_) settingsController_->ShowOrActivate();
                    });
                }
            }});

    if (!attached) {
        diagnostics_->Log(aura::core::LogSeverity::Error, "OverlayHost", "Failed to attach native overlay HWND");
        return false;
    }

    displayService_->RegisterAuraWindowHandle(overlayHost_.NativeHandle());

    // Wake animation timer automatically whenever orchestrator publishes a new activity
    orchestrator_->Subscribe([this](const aura::core::OrchestratorSnapshot&) {
        if (dispatcherQueue_) {
            dispatcherQueue_.TryEnqueue([this]() { EnsureFrameTimerRunning(); });
        }
    });

    // Register all providers
    orchestrator_->RegisterProvider(timerService_);
    orchestrator_->RegisterProvider(progressProvider_);
    orchestrator_->RegisterProvider(mediaProvider_);
    orchestrator_->RegisterProvider(audioProvider_);
    orchestrator_->RegisterProvider(notificationProvider_);

    // Subscribe to display topology & foreground fullscreen events
    displayService_->StartMonitoring(
        [this](const std::vector<aura::core::MonitorDescriptor>& mons) {
            if (dispatcherQueue_) {
                dispatcherQueue_.TryEnqueue([this, mons]() {
                    modeManager_->UpdateMonitors(mons);
                    EnsureFrameTimerRunning();
                });
            }
        },
        [this](const aura::core::ForegroundWindowObservation& fg) {
            if (dispatcherQueue_) {
                dispatcherQueue_.TryEnqueue([this, fg]() {
                    modeManager_->UpdateForegroundObservation(fg);
                    EnsureFrameTimerRunning();
                });
            }
        });

    // High-rate spring animation timer (16ms) — automatically stops itself when settled (0% idle CPU!)
    frameTimer_ = dispatcherQueue_.CreateTimer();
    frameTimer_.Interval(std::chrono::milliseconds{16});
    frameTimer_.Tick([this](const auto&, const auto&) { OnAnimationTick(); });

    // Low-overhead housekeeping timer (250ms) for steady timer countdown display & transient TTL sweep
    housekeepingTimer_ = dispatcherQueue_.CreateTimer();
    housekeepingTimer_.Interval(std::chrono::milliseconds{250});
    housekeepingTimer_.Tick([this](const auto&, const auto&) { OnHousekeepingTick(); });
    housekeepingTimer_.Start();

    const auto initialFrame = modeManager_->StepAnimation(0.016f, aura::core::SteadyClock::now());
    overlayHost_.UpdateGeometryAndScale(
        initialFrame.targetGeometry, initialFrame.targetMonitor.ScaleFactor());
    overlayWindow_.Activate();
    EnsureFrameTimerRunning();

    return true;
}

void AuraApplicationCoordinator::EnsureFrameTimerRunning() {
    if (frameTimer_ && !frameTimer_.IsRunning()) {
        frameTimer_.Start();
    }
}

void AuraApplicationCoordinator::OnAnimationTick() {
    if (shutDown_ || !modeManager_) return;
    const auto frame = modeManager_->StepAnimation(0.016f, aura::core::SteadyClock::now());
    overlayHost_.UpdateGeometryAndScale(
        frame.targetGeometry, frame.targetMonitor.ScaleFactor());
    overlayHost_.SetOutsideClickWatchEnabled(
        frame.visualState == aura::core::IslandVisualState::Interactive);

    // Performance discipline: pause 60Hz frame timer immediately once spring settles!
    if (frame.animatedFrame.settled && frameTimer_ && frameTimer_.IsRunning()) {
        frameTimer_.Stop();
    }
}

void AuraApplicationCoordinator::OnHousekeepingTick() {
    if (shutDown_) return;
    const auto now = aura::core::SteadyClock::now();
    if (timerService_) {
        timerService_->Tick(now);
    }
    if (orchestrator_) {
        orchestrator_->Tick(now);
    }
    if (diagnostics_) {
        diagnostics_->UpdateResourceSample(processDiagnostics_.SampleNow());
    }
}

void AuraApplicationCoordinator::HandleRuntimeConfigApplied(const aura::core::AuraConfig& updated) {
    if (mediaProvider_) mediaProvider_->UpdateSettings(updated.activities);
    if (audioProvider_) audioProvider_->UpdateSettings(updated.activities);
    if (notificationProvider_) notificationProvider_->UpdateSettings(updated.activities, updated.notifications);
    overlayHost_.ConfigureEmergencyHotkey(updated.general.emergencyExitShortcut);
    EnsureFrameTimerRunning();
}
#endif

void AuraApplicationCoordinator::Shutdown() noexcept {
    if (shutDown_) return;
    shutDown_ = true;

#ifdef _WIN32
    if (frameTimer_) {
        frameTimer_.Stop();
        frameTimer_ = nullptr;
    }
    if (housekeepingTimer_) {
        housekeepingTimer_.Stop();
        housekeepingTimer_ = nullptr;
    }
#endif

    if (settingsController_) {
        settingsController_->CloseIfOpen();
        settingsController_.reset();
    }

    if (displayService_) {
        displayService_->StopMonitoring();
    }

    // Persist active/paused countdown timers and current configuration cleanly before exit
    if (settingsStore_ && modeManager_) {
        auto cfg = modeManager_->CurrentConfiguration();
        if (timerService_) {
            const auto epochMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            cfg.persistedTimers = timerService_->ExportState(epochMs);
        }
        settingsStore_->Save(cfg);
    }

    if (orchestrator_) {
        orchestrator_->UnregisterAllProviders();
    }

    overlayHost_.Shutdown();
}

} // namespace aura::app
