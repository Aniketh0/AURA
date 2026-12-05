#include "DynamicIslandRenderer.h"
#include "../Themes/WinUiBrushPalette.h"

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#endif

namespace aura::ui {

DynamicIslandRenderer::DynamicIslandRenderer(
    std::shared_ptr<ActivityContentPresenter> contentPresenter,
    std::shared_ptr<aura::core::IDisplayModeManager> modeManager)
    : contentPresenter_(std::move(contentPresenter)),
      modeManager_(std::move(modeManager)) {
#ifdef _WIN32
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    canvasRoot_ = Canvas();
    canvasRoot_.Visibility(Visibility::Collapsed);

    outerGlowRing_ = Border();
    outerGlowRing_.IsHitTestVisible(false);

    capsuleBorder_ = Border();
    capsuleBorder_.Translation({0.0f, 0.0f, 24.0f});
    capsuleBorder_.Shadow(Media::ThemeShadow());

    capsuleBorder_.PointerEntered([weakMgr = modeManager_](const auto&, const auto&) {
        if (auto m = weakMgr.lock()) m->OnPointerEntered();
    });
    capsuleBorder_.PointerExited([weakMgr = modeManager_](const auto&, const auto&) {
        if (auto m = weakMgr.lock()) m->OnPointerExited();
    });
    capsuleBorder_.Tapped([weakMgr = modeManager_](const auto&, const Input::TappedRoutedEventArgs& e) {
        if (!e.Handled()) {
            if (auto m = weakMgr.lock()) m->OnPrimaryClick();
        }
    });

    canvasRoot_.Children().Append(outerGlowRing_);
    canvasRoot_.Children().Append(capsuleBorder_);
#endif
}

void DynamicIslandRenderer::OnActivated(const aura::core::PresentationFrame& initialFrame) {
    active_ = true;
#ifdef _WIN32
    if (canvasRoot_ && capsuleBorder_ && contentPresenter_) {
        capsuleBorder_.Child(contentPresenter_->RootElement());
        canvasRoot_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
    }
#endif
    RenderFrame(initialFrame);
}

void DynamicIslandRenderer::OnDeactivated() noexcept {
    active_ = false;
#ifdef _WIN32
    if (capsuleBorder_) {
        capsuleBorder_.Child(nullptr);
    }
    if (canvasRoot_) {
        canvasRoot_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
    }
#endif
}

void DynamicIslandRenderer::RenderFrame(const aura::core::PresentationFrame& frame) {
    if (!active_) return;
#ifdef _WIN32
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    if (!canvasRoot_ || !capsuleBorder_) return;

    const auto& af = frame.animatedFrame;
    const auto& tok = frame.resolvedTheme;

    Canvas::SetLeft(capsuleBorder_, af.surfaceInCanvasDip.x);
    Canvas::SetTop(capsuleBorder_, af.surfaceInCanvasDip.y);
    capsuleBorder_.Width(af.surfaceInCanvasDip.width);
    capsuleBorder_.Height(af.surfaceInCanvasDip.height);
    capsuleBorder_.Opacity(af.opacity);

    const double radius = af.topCornerRadiusDip;
    capsuleBorder_.CornerRadius(CornerRadiusHelper::FromUniformRadius(radius));
    capsuleBorder_.Background(WinUiBrushPalette::CreateSurfaceBackgroundBrush(tok));
    capsuleBorder_.BorderBrush(WinUiBrushPalette::CreateSurfaceBorderBrush(tok));
    capsuleBorder_.BorderThickness(ThicknessHelper::FromUniformLength(tok.borderThicknessDip));

    // Render subtle luminescent halo ring when Neon / glowing theme is active
    if (tok.glowRadiusDip > 0.5f && tok.accentGlow.a > 0) {
        const double pad = 3.0;
        outerGlowRing_.Visibility(Visibility::Visible);
        Canvas::SetLeft(outerGlowRing_, af.surfaceInCanvasDip.x - pad);
        Canvas::SetTop(outerGlowRing_, af.surfaceInCanvasDip.y - pad);
        outerGlowRing_.Width(af.surfaceInCanvasDip.width + pad * 2.0);
        outerGlowRing_.Height(af.surfaceInCanvasDip.height + pad * 2.0);
        outerGlowRing_.CornerRadius(CornerRadiusHelper::FromUniformRadius(radius + pad));
        outerGlowRing_.BorderBrush(WinUiBrushPalette::CreateSolidBrush(tok.accentGlow));
        outerGlowRing_.BorderThickness(ThicknessHelper::FromUniformLength(2.0));
        outerGlowRing_.Opacity(af.opacity * 0.75);
    } else {
        outerGlowRing_.Visibility(Visibility::Collapsed);
    }

    if (contentPresenter_) {
        if (auto mgr = modeManager_.lock()) {
            contentPresenter_->UpdatePresentation(frame, mgr->CurrentConfiguration());
        }
    }
#else
    (void)frame;
#endif
}

} // namespace aura::ui
