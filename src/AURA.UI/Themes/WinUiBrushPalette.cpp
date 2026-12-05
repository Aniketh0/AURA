#include "WinUiBrushPalette.h"

#ifdef _WIN32
#include <algorithm>
#include <cmath>

namespace aura::ui {

winrt::Windows::UI::Color WinUiBrushPalette::ToWinRtColor(aura::core::RgbaColor c) noexcept {
    return winrt::Windows::UI::Color{c.a, c.r, c.g, c.b};
}

winrt::Microsoft::UI::Xaml::Media::SolidColorBrush WinUiBrushPalette::CreateSolidBrush(
    aura::core::RgbaColor c) {
    return winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(ToWinRtColor(c));
}

winrt::Microsoft::UI::Xaml::Media::Brush WinUiBrushPalette::CreateSurfaceBackgroundBrush(
    const aura::core::DesignTokens& tokens) {
    using namespace winrt::Microsoft::UI::Xaml::Media;

    aura::core::RgbaColor primary = tokens.surfacePrimary;
    primary.a = static_cast<std::uint8_t>(std::clamp(
        std::lround(static_cast<double>(primary.a) * tokens.surfaceOpacity), 64L, 255L));

    if (tokens.material == aura::core::SurfaceMaterialKind::NeonLuminescent ||
        tokens.material == aura::core::SurfaceMaterialKind::FrostedGlass) {
        LinearGradientBrush grad;
        grad.StartPoint({0.0f, 0.0f});
        grad.EndPoint({1.0f, 1.0f});

        GradientStop s0;
        s0.Offset(0.0);
        s0.Color(ToWinRtColor(tokens.surfaceElevated));

        GradientStop s1;
        s1.Offset(1.0);
        s1.Color(ToWinRtColor(primary));

        grad.GradientStops().Append(s0);
        grad.GradientStops().Append(s1);
        return grad;
    }

    return CreateSolidBrush(primary);
}

winrt::Microsoft::UI::Xaml::Media::Brush WinUiBrushPalette::CreateSurfaceBorderBrush(
    const aura::core::DesignTokens& tokens) {
    using namespace winrt::Microsoft::UI::Xaml::Media;

    if (tokens.material == aura::core::SurfaceMaterialKind::NeonLuminescent) {
        LinearGradientBrush grad;
        grad.StartPoint({0.0f, 0.0f});
        grad.EndPoint({1.0f, 0.5f});

        GradientStop s0;
        s0.Offset(0.0);
        s0.Color(ToWinRtColor(tokens.accentPrimary));

        GradientStop s1;
        s1.Offset(1.0);
        s1.Color(ToWinRtColor(tokens.accentSecondary));

        grad.GradientStops().Append(s0);
        grad.GradientStops().Append(s1);
        return grad;
    }

    return CreateSolidBrush(tokens.borderOuter);
}

} // namespace aura::ui
#endif
