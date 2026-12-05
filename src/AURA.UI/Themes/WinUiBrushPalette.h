#pragma once

#include "../../AURA.Core/Themes/DesignTokens.h"

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Microsoft.UI.Composition.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Windows.UI.h>
#endif

namespace aura::ui {

#ifdef _WIN32
class WinUiBrushPalette {
public:
    [[nodiscard]] static winrt::Windows::UI::Color ToWinRtColor(aura::core::RgbaColor c) noexcept;
    [[nodiscard]] static winrt::Microsoft::UI::Xaml::Media::SolidColorBrush CreateSolidBrush(
        aura::core::RgbaColor c);
    [[nodiscard]] static winrt::Microsoft::UI::Xaml::Media::Brush CreateSurfaceBackgroundBrush(
        const aura::core::DesignTokens& tokens);
    [[nodiscard]] static winrt::Microsoft::UI::Xaml::Media::Brush CreateSurfaceBorderBrush(
        const aura::core::DesignTokens& tokens);
};
#endif

} // namespace aura::ui
