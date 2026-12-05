#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace aura::core {

struct RgbaColor {
    std::uint8_t r{0};
    std::uint8_t g{0};
    std::uint8_t b{0};
    std::uint8_t a{255};

    constexpr bool operator==(const RgbaColor&) const noexcept = default;

    [[nodiscard]] static std::optional<RgbaColor> TryParseHex(const std::string& hex) noexcept;
    [[nodiscard]] static RgbaColor ParseHexOrDefault(const std::string& hex, RgbaColor fallback) noexcept;
    [[nodiscard]] std::string ToArgbHex() const;

    // WCAG 2.1 relative luminance [0.0..1.0] (composited over dark desktop fallback when alpha < 255)
    [[nodiscard]] double RelativeLuminance() const noexcept;
    [[nodiscard]] static double ContrastRatio(RgbaColor foreground, RgbaColor background) noexcept;
};

enum class SurfaceMaterialKind : std::uint8_t {
    SolidMatte = 0,       // Obsidian / Minimal
    FrostedGlass = 1,     // Glass (Acrylic / Composition HostBackdrop with fallback)
    NeonLuminescent = 2,  // Neon (Gradient sheen + outer/inner glow border)
    FlatNeutral = 3       // Minimal low-noise surface
};

struct DesignTokens {
    std::string themeId{"obsidian"};
    std::string displayName{"Obsidian"};
    std::uint32_t schemaVersion{1};
    SurfaceMaterialKind material{SurfaceMaterialKind::SolidMatte};

    RgbaColor surfacePrimary{10, 11, 15, 250};
    RgbaColor surfaceElevated{20, 22, 30, 255};
    RgbaColor surfaceInteractiveHover{32, 36, 48, 255};

    RgbaColor textPrimary{245, 247, 250, 255};
    RgbaColor textSecondary{172, 179, 194, 255};
    RgbaColor textMuted{118, 126, 143, 255};

    RgbaColor accentPrimary{94, 139, 255, 255};
    RgbaColor accentSecondary{130, 102, 255, 255};
    RgbaColor accentGlow{94, 139, 255, 0};

    RgbaColor borderOuter{255, 255, 255, 36};
    RgbaColor borderInnerHighlight{255, 255, 255, 16};
    RgbaColor statusSuccess{62, 207, 142, 255};
    RgbaColor statusWarning{245, 166, 35, 255};
    RgbaColor statusDanger{255, 92, 92, 255};

    float surfaceOpacity{0.98f};
    float backdropBlurIntensity{0.0f};   // [0.0..1.0]
    float backdropTintOpacity{0.92f};    // Prevents illegible washed-out text over white windows
    float borderThicknessDip{1.0f};
    float glowRadiusDip{0.0f};
    float shadowElevationDip{18.0f};
    float shadowOpacity{0.42f};
    bool enableAnimatedHighlight{false};
};

} // namespace aura::core
