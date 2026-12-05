#include "ThemeEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace aura::core {

namespace {

int HexNibble(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

int ParseByte(char hi, char lo) noexcept {
    const int h = HexNibble(hi);
    const int l = HexNibble(lo);
    if (h < 0 || l < 0) return -1;
    return (h << 4) | l;
}

double LinearizeChannel(std::uint8_t channel) noexcept {
    const double srgb = static_cast<double>(channel) / 255.0;
    return (srgb <= 0.03928) ? (srgb / 12.92) : std::pow((srgb + 0.055) / 1.055, 2.4);
}

} // namespace

std::optional<RgbaColor> RgbaColor::TryParseHex(const std::string& hex) noexcept {
    if (hex.empty() || hex[0] != '#') {
        return std::nullopt;
    }
    if (hex.size() == 7) {
        const int r = ParseByte(hex[1], hex[2]);
        const int g = ParseByte(hex[3], hex[4]);
        const int b = ParseByte(hex[5], hex[6]);
        if (r < 0 || g < 0 || b < 0) return std::nullopt;
        return RgbaColor{
            static_cast<std::uint8_t>(r),
            static_cast<std::uint8_t>(g),
            static_cast<std::uint8_t>(b),
            255};
    }
    if (hex.size() == 9) {
        const int a = ParseByte(hex[1], hex[2]);
        const int r = ParseByte(hex[3], hex[4]);
        const int g = ParseByte(hex[5], hex[6]);
        const int b = ParseByte(hex[7], hex[8]);
        if (a < 0 || r < 0 || g < 0 || b < 0) return std::nullopt;
        return RgbaColor{
            static_cast<std::uint8_t>(r),
            static_cast<std::uint8_t>(g),
            static_cast<std::uint8_t>(b),
            static_cast<std::uint8_t>(a)};
    }
    return std::nullopt;
}

RgbaColor RgbaColor::ParseHexOrDefault(const std::string& hex, RgbaColor fallback) noexcept {
    return TryParseHex(hex).value_or(fallback);
}

std::string RgbaColor::ToArgbHex() const {
    char buf[10]{};
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", a, r, g, b);
    return std::string(buf);
}

double RgbaColor::RelativeLuminance() const noexcept {
    return 0.2126 * LinearizeChannel(r) +
           0.7152 * LinearizeChannel(g) +
           0.0722 * LinearizeChannel(b);
}

double RgbaColor::ContrastRatio(RgbaColor foreground, RgbaColor background) noexcept {
    const double l1 = foreground.RelativeLuminance();
    const double l2 = background.RelativeLuminance();
    const double lighter = std::max(l1, l2);
    const double darker = std::min(l1, l2);
    return (lighter + 0.05) / (darker + 0.05);
}

ThemeEngine::ThemeEngine() {
    RegisterCustomTheme(CreateObsidianPreset());
    RegisterCustomTheme(CreateGlassPreset());
    RegisterCustomTheme(CreateNeonPreset());
    RegisterCustomTheme(CreateMinimalPreset());
}

DesignTokens ThemeEngine::CreateObsidianPreset() {
    DesignTokens t{};
    t.themeId = "obsidian";
    t.displayName = "Obsidian";
    t.material = SurfaceMaterialKind::SolidMatte;
    t.surfacePrimary = {8, 9, 13, 252};
    t.surfaceElevated = {18, 20, 28, 255};
    t.surfaceInteractiveHover = {30, 34, 46, 255};
    t.textPrimary = {246, 248, 252, 255};
    t.textSecondary = {166, 174, 190, 255};
    t.textMuted = {112, 120, 138, 255};
    t.accentPrimary = {94, 139, 255, 255};
    t.accentSecondary = {130, 108, 255, 255};
    t.accentGlow = {94, 139, 255, 0};
    t.borderOuter = {255, 255, 255, 28};
    t.borderInnerHighlight = {255, 255, 255, 14};
    t.surfaceOpacity = 0.99f;
    t.backdropBlurIntensity = 0.0f;
    t.backdropTintOpacity = 0.98f;
    t.borderThicknessDip = 1.0f;
    t.glowRadiusDip = 0.0f;
    t.shadowElevationDip = 20.0f;
    t.shadowOpacity = 0.48f;
    t.enableAnimatedHighlight = false;
    return t;
}

DesignTokens ThemeEngine::CreateGlassPreset() {
    DesignTokens t{};
    t.themeId = "glass";
    t.displayName = "Glass";
    t.material = SurfaceMaterialKind::FrostedGlass;
    t.surfacePrimary = {22, 26, 36, 198};
    t.surfaceElevated = {34, 40, 54, 216};
    t.surfaceInteractiveHover = {50, 58, 76, 228};
    t.textPrimary = {250, 252, 255, 255};
    t.textSecondary = {202, 212, 228, 255};
    t.textMuted = {150, 162, 182, 255};
    t.accentPrimary = {112, 184, 255, 255};
    t.accentSecondary = {160, 214, 255, 255};
    t.accentGlow = {112, 184, 255, 42};
    t.borderOuter = {255, 255, 255, 68};
    t.borderInnerHighlight = {255, 255, 255, 38};
    t.surfaceOpacity = 0.84f;
    t.backdropBlurIntensity = 0.85f;
    t.backdropTintOpacity = 0.72f;
    t.borderThicknessDip = 1.0f;
    t.glowRadiusDip = 4.0f;
    t.shadowElevationDip = 24.0f;
    t.shadowOpacity = 0.34f;
    t.enableAnimatedHighlight = false;
    return t;
}

DesignTokens ThemeEngine::CreateNeonPreset() {
    DesignTokens t{};
    t.themeId = "neon";
    t.displayName = "Neon";
    t.material = SurfaceMaterialKind::NeonLuminescent;
    t.surfacePrimary = {11, 10, 22, 245};
    t.surfaceElevated = {21, 18, 40, 252};
    t.surfaceInteractiveHover = {34, 29, 64, 255};
    t.textPrimary = {248, 246, 255, 255};
    t.textSecondary = {190, 184, 226, 255};
    t.textMuted = {132, 124, 174, 255};
    t.accentPrimary = {0, 229, 255, 255};
    t.accentSecondary = {196, 77, 255, 255};
    t.accentGlow = {0, 229, 255, 148};
    t.borderOuter = {0, 229, 255, 156};
    t.borderInnerHighlight = {196, 77, 255, 92};
    t.surfaceOpacity = 0.96f;
    t.backdropBlurIntensity = 0.45f;
    t.backdropTintOpacity = 0.88f;
    t.borderThicknessDip = 1.5f;
    t.glowRadiusDip = 14.0f;
    t.shadowElevationDip = 22.0f;
    t.shadowOpacity = 0.55f;
    t.enableAnimatedHighlight = true;
    return t;
}

DesignTokens ThemeEngine::CreateMinimalPreset() {
    DesignTokens t{};
    t.themeId = "minimal";
    t.displayName = "Minimal";
    t.material = SurfaceMaterialKind::FlatNeutral;
    t.surfacePrimary = {24, 25, 28, 255};
    t.surfaceElevated = {34, 36, 40, 255};
    t.surfaceInteractiveHover = {46, 49, 54, 255};
    t.textPrimary = {242, 243, 245, 255};
    t.textSecondary = {176, 180, 188, 255};
    t.textMuted = {124, 128, 136, 255};
    t.accentPrimary = {224, 228, 236, 255};
    t.accentSecondary = {168, 174, 186, 255};
    t.accentGlow = {0, 0, 0, 0};
    t.borderOuter = {255, 255, 255, 24};
    t.borderInnerHighlight = {0, 0, 0, 0};
    t.surfaceOpacity = 1.0f;
    t.backdropBlurIntensity = 0.0f;
    t.backdropTintOpacity = 1.0f;
    t.borderThicknessDip = 1.0f;
    t.glowRadiusDip = 0.0f;
    t.shadowElevationDip = 6.0f;
    t.shadowOpacity = 0.16f;
    t.enableAnimatedHighlight = false;
    return t;
}

std::vector<DesignTokens> ThemeEngine::ListThemes() const {
    std::scoped_lock lock(mutex_);
    std::vector<DesignTokens> out;
    out.reserve(insertionOrder_.size());
    for (const auto& id : insertionOrder_) {
        if (auto it = registry_.find(id); it != registry_.end()) {
            out.push_back(it->second);
        }
    }
    return out;
}

std::optional<DesignTokens> ThemeEngine::FindTheme(const std::string& themeId) const {
    std::scoped_lock lock(mutex_);
    if (auto it = registry_.find(themeId); it != registry_.end()) {
        return it->second;
    }
    return std::nullopt;
}

bool ThemeEngine::RegisterCustomTheme(DesignTokens tokens) {
    if (tokens.themeId.empty()) {
        return false;
    }
    tokens.surfaceOpacity = std::clamp(tokens.surfaceOpacity, 0.35f, 1.0f);
    tokens.backdropBlurIntensity = std::clamp(tokens.backdropBlurIntensity, 0.0f, 1.0f);
    tokens.backdropTintOpacity = std::clamp(tokens.backdropTintOpacity, 0.35f, 1.0f);
    tokens.borderThicknessDip = std::clamp(tokens.borderThicknessDip, 0.0f, 4.0f);
    tokens.glowRadiusDip = std::clamp(tokens.glowRadiusDip, 0.0f, 32.0f);
    tokens.shadowElevationDip = std::clamp(tokens.shadowElevationDip, 0.0f, 48.0f);
    tokens.shadowOpacity = std::clamp(tokens.shadowOpacity, 0.0f, 1.0f);
    EnsureReadableContrast(tokens);

    std::scoped_lock lock(mutex_);
    if (!registry_.contains(tokens.themeId)) {
        insertionOrder_.push_back(tokens.themeId);
    }
    registry_[tokens.themeId] = std::move(tokens);
    return true;
}

void ThemeEngine::EnsureReadableContrast(DesignTokens& tokens) noexcept {
    if (RgbaColor::ContrastRatio(tokens.textPrimary, tokens.surfacePrimary) < 4.5) {
        const double bgLum = tokens.surfacePrimary.RelativeLuminance();
        tokens.textPrimary = (bgLum > 0.35)
            ? RgbaColor{16, 18, 24, 255}
            : RgbaColor{248, 250, 252, 255};
    }
}

DesignTokens ThemeEngine::Resolve(
    const ThemeSettings& settings,
    bool backdropBlurSupported) const {
    DesignTokens resolved = FindTheme(settings.activeThemeId).value_or(CreateObsidianPreset());

    const auto& ov = settings.overrides;
    if (ov.useCustomBackground) {
        resolved.surfacePrimary = RgbaColor::ParseHexOrDefault(ov.customBackgroundHex, resolved.surfacePrimary);
    }
    if (ov.useCustomAccent) {
        resolved.accentPrimary = RgbaColor::ParseHexOrDefault(ov.customAccentHex, resolved.accentPrimary);
    }
    if (ov.useCustomText) {
        resolved.textPrimary = RgbaColor::ParseHexOrDefault(ov.customTextHex, resolved.textPrimary);
    }
    if (ov.useCustomBorder) {
        resolved.borderOuter = RgbaColor::ParseHexOrDefault(ov.customBorderHex, resolved.borderOuter);
    }

    resolved.surfaceOpacity = std::clamp(
        resolved.surfaceOpacity * std::clamp(ov.opacityMultiplier, 0.35f, 1.0f),
        0.35f,
        1.0f);

    if (ov.blurOverride >= 0.0f && ov.blurOverride <= 1.0f) {
        resolved.backdropBlurIntensity = ov.blurOverride;
    }
    if (ov.shadowOverride >= 0.0f && ov.shadowOverride <= 1.0f) {
        resolved.shadowOpacity = ov.shadowOverride;
    }

    // Graceful fallback if OS/GPU disables or lacks Composition backdrop blur
    if (!backdropBlurSupported && resolved.material == SurfaceMaterialKind::FrostedGlass) {
        resolved.backdropBlurIntensity = 0.0f;
        resolved.surfaceOpacity = std::max(resolved.surfaceOpacity, 0.94f);
        resolved.backdropTintOpacity = std::max(resolved.backdropTintOpacity, 0.94f);
        resolved.surfacePrimary.a = std::max<std::uint8_t>(resolved.surfacePrimary.a, 240);
    }

    EnsureReadableContrast(resolved);
    return resolved;
}

} // namespace aura::core
