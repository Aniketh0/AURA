#include "NotchRenderer.h"
#include "../Themes/WinUiBrushPalette.h"

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#endif

namespace aura::ui {

NotchRenderer::NotchRenderer(
    std::shared_ptr<ActivityContentPresenter> contentPresenter,
    std::shared_ptr<aura::core::IDisplayModeManager> modeManager)
    : contentPresenter_(std::move(contentPresenter)),
      modeManager_(std::move(modeManager)) {
#ifdef _WIN32
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    canvasRoot_ = Canvas();
    canvasRoot_.Visibility(Visibility::Collapsed);

    leftShoulderPath_ = Shapes::Path();
    rightShoulderPath_ = Shapes::Path();

    notchBody_ = Border();
    notchBody_.PointerEntered([weakMgr = modeManager_](const auto&, const auto&) {
        if (auto m = weakMgr.lock()) m->OnPointerEntered();
    });
    notchBody_.PointerExited([weakMgr = modeManager_](const auto&, const auto&) {
        if (auto m = weakMgr.lock()) m->OnPointerExited();
    });
    notchBody_.Tapped([weakMgr = modeManager_](const auto&, const Input::TappedRoutedEventArgs& e) {
        if (!e.Handled()) {
            if (auto m = weakMgr.lock()) m->OnPrimaryClick();
        }
    });

    canvasRoot_.Children().Append(leftShoulderPath_);
    canvasRoot_.Children().Append(rightShoulderPath_);
    canvasRoot_.Children().Append(notchBody_);
#endif
}

void NotchRenderer::OnActivated(const aura::core::PresentationFrame& initialFrame) {
    active_ = true;
#ifdef _WIN32
    if (canvasRoot_ && notchBody_ && contentPresenter_) {
        notchBody_.Child(contentPresenter_->RootElement());
        canvasRoot_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Visible);
    }
#endif
    RenderFrame(initialFrame);
}

void NotchRenderer::OnDeactivated() noexcept {
    active_ = false;
#ifdef _WIN32
    if (notchBody_) {
        notchBody_.Child(nullptr);
    }
    if (canvasRoot_) {
        canvasRoot_.Visibility(winrt::Microsoft::UI::Xaml::Visibility::Collapsed);
    }
#endif
}

void NotchRenderer::RenderFrame(const aura::core::PresentationFrame& frame) {
    if (!active_) return;
#ifdef _WIN32
    using namespace winrt::Microsoft::UI::Xaml;
    using namespace winrt::Microsoft::UI::Xaml::Controls;

    if (!canvasRoot_ || !notchBody_) return;

    const auto& af = frame.animatedFrame;
    const auto& tok = frame.resolvedTheme;

    // Top-edge anchored geometry: top corners are strictly 0 so notch attaches flush to monitor top
    Canvas::SetLeft(notchBody_, af.surfaceInCanvasDip.x);
    Canvas::SetTop(notchBody_, 0.0);
    notchBody_.Width(af.surfaceInCanvasDip.width);
    notchBody_.Height(af.surfaceInCanvasDip.height);
    notchBody_.Opacity(af.opacity);

    const double bottomR = af.bottomCornerRadiusDip;
    notchBody_.CornerRadius(CornerRadius{0.0, 0.0, bottomR, bottomR});
    notchBody_.Background(WinUiBrushPalette::CreateSurfaceBackgroundBrush(tok));
    notchBody_.BorderBrush(WinUiBrushPalette::CreateSurfaceBorderBrush(tok));
    // No top border so notch blends seamlessly into physical display top bezel
    const double bt = tok.borderThicknessDip;
    notchBody_.BorderThickness(Thickness{bt, 0.0, bt, bt});

    UpdateShoulderFillets(
        af.surfaceInCanvasDip.x,
        af.surfaceInCanvasDip.width,
        frame.targetGeometry.topShoulderFilletDip,
        tok);

    if (contentPresenter_) {
        if (auto mgr = modeManager_.lock()) {
            contentPresenter_->UpdatePresentation(frame, mgr->CurrentConfiguration());
        }
    }
#else
    (void)frame;
#endif
}

#ifdef _WIN32
void NotchRenderer::UpdateShoulderFillets(
    float xDip,
    float widthDip,
    float shoulderDip,
    const aura::core::DesignTokens& tokens) {
    using namespace winrt::Microsoft::UI::Xaml::Controls;
    using namespace winrt::Microsoft::UI::Xaml::Media;

    if (shoulderDip <= 0.5f) {
        leftShoulderPath_.Data(nullptr);
        rightShoulderPath_.Data(nullptr);
        return;
    }

    auto fillBrush = WinUiBrushPalette::CreateSolidBrush(tokens.surfacePrimary);

    // Left reverse-fillet curve anchored at (xDip - s, 0) -> (xDip, 0) -> (xDip, s)
    {
        PathGeometry geo;
        PathFigure fig;
        fig.StartPoint({xDip - shoulderDip, 0.0f});
        fig.IsClosed(true);
        fig.IsFilled(true);

        LineSegment topEdge;
        topEdge.Point({xDip, 0.0f});

        LineSegment innerVert;
        innerVert.Point({xDip, shoulderDip});

        QuadraticBezierSegment filletCurve;
        filletCurve.Point1({xDip, 0.0f});
        filletCurve.Point2({xDip - shoulderDip, 0.0f});

        fig.Segments().Append(topEdge);
        fig.Segments().Append(innerVert);
        fig.Segments().Append(filletCurve);
        geo.Figures().Append(fig);

        leftShoulderPath_.Data(geo);
        leftShoulderPath_.Fill(fillBrush);
    }

    // Right reverse-fillet curve anchored at (xDip + w, 0) -> (xDip + w + s, 0) -> (xDip + w, s)
    {
        const float rx = xDip + widthDip;
        PathGeometry geo;
        PathFigure fig;
        fig.StartPoint({rx, 0.0f});
        fig.IsClosed(true);
        fig.IsFilled(true);

        LineSegment topEdge;
        topEdge.Point({rx + shoulderDip, 0.0f});

        QuadraticBezierSegment filletCurve;
        filletCurve.Point1({rx, 0.0f});
        filletCurve.Point2({rx, shoulderDip});

        fig.Segments().Append(topEdge);
        fig.Segments().Append(filletCurve);
        geo.Figures().Append(fig);

        rightShoulderPath_.Data(geo);
        rightShoulderPath_.Fill(fillBrush);
    }
}
#endif

} // namespace aura::ui
