#pragma once

#include "../../AURA.Core/Display/DisplayModeManager.h"
#include "../../AURA.Core/Orchestrator/ActivityOrchestrator.h"
#include "../../AURA.Core/Timer/SteadyTimerService.h"

#include <functional>
#include <memory>
#include <string>

#ifdef _WIN32
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#endif

namespace aura::ui {

// Shared content presenter used by BOTH NotchRenderer and DynamicIslandRenderer
// so zero media, volume, timer, or notification UI logic is duplicated across modes.
class ActivityContentPresenter {
public:
    ActivityContentPresenter(
        std::shared_ptr<aura::core::IActivityOrchestrator> orchestrator,
        std::shared_ptr<aura::core::SteadyTimerService> timerService,
        std::function<void()> onOpenSettingsRequested);

    [[nodiscard]] static std::string FormatDurationMmSs(std::chrono::milliseconds duration);

#ifdef _WIN32
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement RootElement() const { return rootGrid_; }
    void UpdatePresentation(const aura::core::PresentationFrame& frame, const aura::core::AuraConfig& config);

private:
    void BuildIdleView(const aura::core::PresentationFrame& frame, const aura::core::AuraConfig& config);
    void BuildCompactView(const aura::core::PresentationFrame& frame);
    void BuildExpandedOrInteractiveView(const aura::core::PresentationFrame& frame, bool interactive);

    void PopulateMediaInteractive(
        const winrt::Microsoft::UI::Xaml::Controls::StackPanel& host,
        const aura::core::ActivityRecord& rec,
        const aura::core::MediaPayload& media,
        const aura::core::DesignTokens& tokens,
        bool interactive);

    void PopulateVolumeInteractive(
        const winrt::Microsoft::UI::Xaml::Controls::StackPanel& host,
        const aura::core::VolumePayload& vol,
        const aura::core::DesignTokens& tokens,
        bool interactive);

    void PopulateTimerInteractive(
        const winrt::Microsoft::UI::Xaml::Controls::StackPanel& host,
        const aura::core::TimerPayload& timer,
        const aura::core::DesignTokens& tokens,
        bool interactive);

    void PopulateNotificationInteractive(
        const winrt::Microsoft::UI::Xaml::Controls::StackPanel& host,
        const aura::core::NotificationPayload& notif,
        const aura::core::DesignTokens& tokens,
        bool interactive);

    void PopulateQuickIdleLauncher(
        const winrt::Microsoft::UI::Xaml::Controls::StackPanel& host,
        const aura::core::DesignTokens& tokens);

    winrt::Microsoft::UI::Xaml::Controls::Grid rootGrid_{nullptr};
    std::uint64_t lastRenderedRevision_{0};
    aura::core::IslandVisualState lastState_{aura::core::IslandVisualState::Idle};
    std::string lastThemeId_{};
#endif

    std::shared_ptr<aura::core::IActivityOrchestrator> orchestrator_;
    std::shared_ptr<aura::core::SteadyTimerService> timerService_;
    std::function<void()> onOpenSettingsRequested_;
};

} // namespace aura::ui
