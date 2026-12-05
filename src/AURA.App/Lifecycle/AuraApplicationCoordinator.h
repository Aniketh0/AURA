#pragma once

#include "../../AURA.Core/Diagnostics/DiagnosticsCollector.h"
#include "../../AURA.Core/Display/DisplayModeManager.h"
#include "../../AURA.Core/Orchestrator/ActivityOrchestrator.h"
#include "../../AURA.Core/Providers/BuiltInProviders.h"
#include "../../AURA.Core/Themes/ThemeEngine.h"
#include "../../AURA.Core/Timer/SteadyTimerService.h"
#include "../../AURA.Persistence/Settings/SettingsStore.h"
#include "../../AURA.Platform.Windows/Audio/CoreAudioEndpointService.h"
#include "../../AURA.Platform.Windows/Diagnostics/Win32ProcessDiagnostics.h"
#include "../../AURA.Platform.Windows/Displays/Win32DisplayAndFullscreenService.h"
#include "../../AURA.Platform.Windows/Media/GsmtcMediaSessionService.h"
#include "../../AURA.Platform.Windows/Notifications/WindowsNotificationService.h"
#include "../../AURA.Platform.Windows/Startup/PackagedStartupService.h"
#include "../../AURA.Platform.Windows/Windowing/OverlayWindowHost.h"
#include "../../AURA.UI/Components/ActivityContentPresenter.h"
#include "../../AURA.UI/Island/DynamicIslandRenderer.h"
#include "../../AURA.UI/Notch/NotchRenderer.h"
#include "../../AURA.UI/Settings/SettingsWindowController.h"

#include <memory>

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#endif

namespace aura::app {

// Wires all Core, Persistence, Platform.Windows, and UI subsystems with explicit ownership,
// event-driven wakeups (0% CPU animation sleep when settled), and deterministic shutdown.
class AuraApplicationCoordinator {
public:
    AuraApplicationCoordinator();
    ~AuraApplicationCoordinator();

    AuraApplicationCoordinator(const AuraApplicationCoordinator&) = delete;
    AuraApplicationCoordinator& operator=(const AuraApplicationCoordinator&) = delete;

#ifdef _WIN32
    bool InitializeAndShowOverlay(const winrt::Microsoft::UI::Xaml::Window& overlayWindow);
#endif

    void Shutdown() noexcept;

private:
#ifdef _WIN32
    void LoadBuiltInThemeFilesIntoEngine();
    void EnsureFrameTimerRunning();
    void OnAnimationTick();
    void OnHousekeepingTick();
    void HandleRuntimeConfigApplied(const aura::core::AuraConfig& updated);

    winrt::Microsoft::UI::Xaml::Window overlayWindow_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Grid rootOverlayCanvas_{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcherQueue_{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer frameTimer_{nullptr};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer housekeepingTimer_{nullptr};
#endif

    std::shared_ptr<aura::core::DiagnosticsCollector> diagnostics_;
    std::shared_ptr<aura::persistence::JsonSettingsStore> settingsStore_;
    std::shared_ptr<aura::core::ThemeEngine> themeEngine_;
    std::shared_ptr<aura::core::ActivityOrchestrator> orchestrator_;
    std::shared_ptr<aura::core::SteadyTimerService> timerService_;
    std::shared_ptr<aura::core::ProgressActivityProvider> progressProvider_;

    std::shared_ptr<aura::platform::windows::GsmtcMediaSessionService> mediaService_;
    std::shared_ptr<aura::platform::windows::CoreAudioEndpointService> audioService_;
    std::shared_ptr<aura::platform::windows::WindowsNotificationService> notificationService_;
    std::shared_ptr<aura::platform::windows::Win32DisplayAndFullscreenService> displayService_;
    std::shared_ptr<aura::platform::windows::PackagedStartupService> startupService_;
    aura::platform::windows::Win32ProcessDiagnostics processDiagnostics_{};
    aura::platform::windows::OverlayWindowHost overlayHost_{};

    std::shared_ptr<aura::core::MediaActivityProvider> mediaProvider_;
    std::shared_ptr<aura::core::AudioActivityProvider> audioProvider_;
    std::shared_ptr<aura::core::NotificationActivityProvider> notificationProvider_;

    std::shared_ptr<aura::core::DisplayModeManager> modeManager_;
    std::shared_ptr<aura::ui::ActivityContentPresenter> contentPresenter_;
    std::shared_ptr<aura::ui::NotchRenderer> notchRenderer_;
    std::shared_ptr<aura::ui::DynamicIslandRenderer> islandRenderer_;
    std::unique_ptr<aura::ui::SettingsWindowController> settingsController_;

    bool shutDown_{false};
};

} // namespace aura::app
