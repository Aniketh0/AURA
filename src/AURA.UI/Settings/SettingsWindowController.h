#pragma once

#include "../../AURA.Core/Diagnostics/DiagnosticsCollector.h"
#include "../../AURA.Core/Display/DisplayModeManager.h"
#include "../../AURA.Core/Providers/ProviderContracts.h"
#include "../../AURA.Persistence/Settings/SettingsStore.h"

#include <functional>
#include <memory>

#ifdef _WIN32
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#endif

namespace aura::ui {

struct SettingsDependencies {
    std::shared_ptr<aura::core::IDisplayModeManager> modeManager;
    std::shared_ptr<aura::core::IThemeEngine> themeEngine;
    std::shared_ptr<aura::core::IActivityOrchestrator> orchestrator;
    std::shared_ptr<aura::persistence::ISettingsStore> settingsStore;
    std::shared_ptr<aura::core::IDisplayService> displayService;
    std::shared_ptr<aura::core::INotificationService> notificationService;
    std::shared_ptr<aura::core::IStartupService> startupService;
    std::shared_ptr<aura::core::DiagnosticsCollector> diagnostics;
    std::function<void(const aura::core::AuraConfig&)> onConfigApplied;
};

// Manages the 12-section WinUI 3 Settings Window with Live Mode & Theme Preview
// and zero-restart hot configuration application.
class SettingsWindowController {
public:
    explicit SettingsWindowController(SettingsDependencies deps);

    void ShowOrActivate();
    void CloseIfOpen() noexcept;

private:
#ifdef _WIN32
    void BuildShell();
    void NavigateToSection(const std::string& tag);
    void CommitConfigChange(const aura::core::AuraConfig& updated);
    void RefreshLivePreviewBanner();

    winrt::Microsoft::UI::Xaml::UIElement BuildLivePreviewCard(const aura::core::AuraConfig& cfg);
    winrt::Microsoft::UI::Xaml::UIElement BuildGeneralPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildDisplayModePage();
    winrt::Microsoft::UI::Xaml::UIElement BuildAppearancePage();
    winrt::Microsoft::UI::Xaml::UIElement BuildAnimationPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildActivitiesPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildMediaPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildNotificationsPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildPositionAndDisplaysPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildPermissionsPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildStartupPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildDiagnosticsPage();
    winrt::Microsoft::UI::Xaml::UIElement BuildAboutPage();

    winrt::Microsoft::UI::Xaml::Window window_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ContentControl pageHost_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Border livePreviewHost_{nullptr};
    std::string activeSectionTag_{"general"};
#endif

    SettingsDependencies deps_;
};

} // namespace aura::ui
