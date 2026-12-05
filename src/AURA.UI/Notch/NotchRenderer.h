#pragma once

#include "../../AURA.Core/Display/DisplayModeManager.h"
#include "../Components/ActivityContentPresenter.h"

#include <memory>

#ifdef _WIN32
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#endif

namespace aura::ui {

class NotchRenderer final : public aura::core::IDisplayModeRenderer {
public:
    NotchRenderer(
        std::shared_ptr<ActivityContentPresenter> contentPresenter,
        std::shared_ptr<aura::core::IDisplayModeManager> modeManager);

    [[nodiscard]] aura::core::DisplayMode SupportedMode() const noexcept override {
        return aura::core::DisplayMode::Notch;
    }

    void OnActivated(const aura::core::PresentationFrame& initialFrame) override;
    void RenderFrame(const aura::core::PresentationFrame& frame) override;
    void OnDeactivated() noexcept override;

#ifdef _WIN32
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement VisualRoot() const { return canvasRoot_; }

private:
    void UpdateShoulderFillets(float xDip, float widthDip, float shoulderDip, const aura::core::DesignTokens& tokens);

    winrt::Microsoft::UI::Xaml::Controls::Canvas canvasRoot_{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Border notchBody_{nullptr};
    winrt::Microsoft::UI::Xaml::Shapes::Path leftShoulderPath_{nullptr};
    winrt::Microsoft::UI::Xaml::Shapes::Path rightShoulderPath_{nullptr};
#endif

    std::shared_ptr<ActivityContentPresenter> contentPresenter_;
    std::weak_ptr<aura::core::IDisplayModeManager> modeManager_;
    bool active_{false};
};

} // namespace aura::ui
