#include "SettingsModels.h"

#include <algorithm>
#include <cmath>

namespace aura::core {

namespace {

template <typename T>
bool ClampField(T& field, T minVal, T maxVal) noexcept {
    if (field < minVal) {
        field = minVal;
        return false;
    }
    if (field > maxVal) {
        field = maxVal;
        return false;
    }
    return true;
}

bool ClampFloatFinite(float& field, float minVal, float maxVal, float fallback) noexcept {
    if (!std::isfinite(field)) {
        field = fallback;
        return false;
    }
    return ClampField(field, minVal, maxVal);
}

bool ValidateHexColor(std::string& hex, const char* fallback) noexcept {
    if (hex.size() != 7 && hex.size() != 9) {
        hex = fallback;
        return false;
    }
    if (hex[0] != '#') {
        hex = fallback;
        return false;
    }
    for (std::size_t i = 1; i < hex.size(); ++i) {
        const char c = hex[i];
        const bool isHex = (c >= '0' && c <= '9') ||
                           (c >= 'a' && c <= 'f') ||
                           (c >= 'A' && c <= 'F');
        if (!isHex) {
            hex = fallback;
            return false;
        }
    }
    return true;
}

} // namespace

bool AuraConfig::ValidateAndClamp() noexcept {
    bool clean = true;

    if (schemaVersion == 0) {
        schemaVersion = kCurrentConfigSchemaVersion;
        clean = false;
    }

    clean = ClampField<std::uint32_t>(general.hoverExpandDelayMs, 0u, 2000u) && clean;
    if (general.emergencyExitShortcut.virtualKey == 0) {
        general.emergencyExitShortcut.virtualKey = 0x7B; // VK_F12
        clean = false;
    }

    // Notch bounds validation
    clean = ClampFloatFinite(notch.compactWidthDip, 100.0f, 600.0f, 208.0f) && clean;
    clean = ClampFloatFinite(notch.compactHeightDip, 20.0f, 80.0f, 32.0f) && clean;
    clean = ClampFloatFinite(notch.expandedWidthDip, notch.compactWidthDip, 820.0f, 392.0f) && clean;
    clean = ClampFloatFinite(notch.expandedHeightDip, notch.compactHeightDip + 24.0f, 420.0f, 156.0f) && clean;
    clean = ClampFloatFinite(notch.bottomCornerRadiusDip, 0.0f, 48.0f, 16.0f) && clean;
    clean = ClampFloatFinite(notch.topShoulderFilletDip, 0.0f, 24.0f, 10.0f) && clean;
    clean = ValidateHexColor(notch.backgroundColorHex, "#FF0A0A0E") && clean;
    clean = ClampFloatFinite(notch.opacity, 0.25f, 1.0f, 0.98f) && clean;
    clean = ClampFloatFinite(notch.blurIntensity, 0.0f, 1.0f, 0.0f) && clean;
    clean = ValidateHexColor(notch.borderColorHex, "#26FFFFFF") && clean;
    clean = ClampFloatFinite(notch.borderThicknessDip, 0.0f, 4.0f, 1.0f) && clean;
    clean = ClampFloatFinite(notch.shadowIntensity, 0.0f, 1.0f, 0.38f) && clean;
    clean = ClampFloatFinite(notch.customHorizontalOffsetDip, -2000.0f, 2000.0f, 0.0f) && clean;
    clean = ClampField<std::uint32_t>(notch.expansionDurationMs, 60u, 1200u) && clean;
    clean = ClampField<std::uint32_t>(notch.collapseDurationMs, 60u, 1200u) && clean;

    // Dynamic Island bounds validation
    clean = ClampFloatFinite(island.idleWidthDip, 64.0f, 360.0f, 124.0f) && clean;
    clean = ClampFloatFinite(island.idleHeightDip, 22.0f, 64.0f, 34.0f) && clean;
    clean = ClampFloatFinite(island.compactWidthDip, island.idleWidthDip, 480.0f, 236.0f) && clean;
    clean = ClampFloatFinite(island.compactHeightDip, island.idleHeightDip, 72.0f, 38.0f) && clean;
    clean = ClampFloatFinite(island.expandedWidthDip, island.compactWidthDip, 760.0f, 368.0f) && clean;
    clean = ClampFloatFinite(island.expandedHeightDip, island.compactHeightDip + 20.0f, 360.0f, 116.0f) && clean;
    clean = ClampFloatFinite(island.interactiveWidthDip, island.expandedWidthDip, 840.0f, 416.0f) && clean;
    clean = ClampFloatFinite(island.interactiveHeightDip, island.expandedHeightDip, 420.0f, 172.0f) && clean;
    clean = ClampFloatFinite(island.topOffsetDip, 2.0f, 96.0f, 12.0f) && clean;
    if (!std::isfinite(island.cornerRadiusOverrideDip) || island.cornerRadiusOverrideDip > 96.0f) {
        island.cornerRadiusOverrideDip = -1.0f;
        clean = false;
    }
    clean = ClampFloatFinite(island.contentPaddingDip, 4.0f, 32.0f, 14.0f) && clean;
    clean = ValidateHexColor(island.backgroundColorHex, "#F2101218") && clean;
    clean = ValidateHexColor(island.accentColorHex, "#FF5E8BFF") && clean;
    clean = ClampFloatFinite(island.opacity, 0.25f, 1.0f, 0.96f) && clean;
    clean = ClampFloatFinite(island.blurIntensity, 0.0f, 1.0f, 0.65f) && clean;
    clean = ValidateHexColor(island.borderColorHex, "#2EFFFFFF") && clean;
    clean = ClampFloatFinite(island.borderThicknessDip, 0.0f, 4.0f, 1.0f) && clean;
    clean = ClampFloatFinite(island.shadowIntensity, 0.0f, 1.0f, 0.45f) && clean;
    clean = ClampFloatFinite(island.customHorizontalOffsetDip, -2000.0f, 2000.0f, 0.0f) && clean;
    clean = ClampFloatFinite(island.springResponseSeconds, 0.08f, 1.20f, 0.30f) && clean;
    clean = ClampFloatFinite(island.springDampingRatio, 0.35f, 1.25f, 0.82f) && clean;

    // Theme validation
    if (theme.activeThemeId.empty()) {
        theme.activeThemeId = "obsidian";
        clean = false;
    }
    clean = ValidateHexColor(theme.overrides.customBackgroundHex, "#F5101218") && clean;
    clean = ValidateHexColor(theme.overrides.customAccentHex, "#FF5E8BFF") && clean;
    clean = ValidateHexColor(theme.overrides.customTextHex, "#FFF5F7FA") && clean;
    clean = ValidateHexColor(theme.overrides.customBorderHex, "#33FFFFFF") && clean;
    clean = ClampFloatFinite(theme.overrides.opacityMultiplier, 0.35f, 1.0f, 1.0f) && clean;
    if (!std::isfinite(theme.overrides.blurOverride) || theme.overrides.blurOverride > 1.0f) {
        theme.overrides.blurOverride = -1.0f;
        clean = false;
    }
    if (!std::isfinite(theme.overrides.shadowOverride) || theme.overrides.shadowOverride > 1.0f) {
        theme.overrides.shadowOverride = -1.0f;
        clean = false;
    }

    // Activity timings
    clean = ClampField<std::uint32_t>(activities.volumeHudDurationMs, 600u, 10000u) && clean;
    clean = ClampField<std::uint32_t>(activities.notificationDurationMs, 1500u, 20000u) && clean;

    // Animation speed
    clean = ClampFloatFinite(animation.globalSpeedMultiplier, 0.25f, 3.0f, 1.0f) && clean;

    return clean;
}

const char* ToString(DisplayMode mode) noexcept {
    switch (mode) {
        case DisplayMode::Notch: return "notch";
        case DisplayMode::DynamicIsland: return "dynamic_island";
    }
    return "dynamic_island";
}

DisplayMode ParseDisplayMode(const std::string& value, DisplayMode fallback) noexcept {
    if (value == "notch" || value == "Notch") return DisplayMode::Notch;
    if (value == "dynamic_island" || value == "DynamicIsland") return DisplayMode::DynamicIsland;
    return fallback;
}

const char* ToString(IslandVisualState state) noexcept {
    switch (state) {
        case IslandVisualState::Idle: return "idle";
        case IslandVisualState::Compact: return "compact";
        case IslandVisualState::Expanded: return "expanded";
        case IslandVisualState::Interactive: return "interactive";
        case IslandVisualState::HiddenFullscreen: return "hidden_fullscreen";
    }
    return "idle";
}

const char* ToString(HorizontalAlignmentMode mode) noexcept {
    switch (mode) {
        case HorizontalAlignmentMode::Left: return "left";
        case HorizontalAlignmentMode::Center: return "center";
        case HorizontalAlignmentMode::Right: return "right";
        case HorizontalAlignmentMode::CustomOffset: return "custom_offset";
    }
    return "center";
}

HorizontalAlignmentMode ParseHorizontalAlignment(const std::string& value) noexcept {
    if (value == "left") return HorizontalAlignmentMode::Left;
    if (value == "right") return HorizontalAlignmentMode::Right;
    if (value == "custom_offset") return HorizontalAlignmentMode::CustomOffset;
    return HorizontalAlignmentMode::Center;
}

const char* ToString(IdleVisibilityPolicy policy) noexcept {
    switch (policy) {
        case IdleVisibilityPolicy::AlwaysVisible: return "always_visible";
        case IdleVisibilityPolicy::AutoHideWhenIdle: return "auto_hide_when_idle";
        case IdleVisibilityPolicy::ShowOnHoverOnly: return "show_on_hover_only";
    }
    return "always_visible";
}

IdleVisibilityPolicy ParseIdleVisibilityPolicy(const std::string& value) noexcept {
    if (value == "auto_hide_when_idle") return IdleVisibilityPolicy::AutoHideWhenIdle;
    if (value == "show_on_hover_only") return IdleVisibilityPolicy::ShowOnHoverOnly;
    return IdleVisibilityPolicy::AlwaysVisible;
}

const char* ToString(FullscreenBehaviorPolicy policy) noexcept {
    switch (policy) {
        case FullscreenBehaviorPolicy::AlwaysShow: return "always_show";
        case FullscreenBehaviorPolicy::HideInFullscreenApps: return "hide_in_fullscreen_apps";
        case FullscreenBehaviorPolicy::ShowOnlyOnInteraction: return "show_only_on_interaction";
        case FullscreenBehaviorPolicy::HideInGamesAndPresentations: return "hide_in_games_and_presentations";
    }
    return "hide_in_fullscreen_apps";
}

FullscreenBehaviorPolicy ParseFullscreenPolicy(const std::string& value) noexcept {
    if (value == "always_show") return FullscreenBehaviorPolicy::AlwaysShow;
    if (value == "show_only_on_interaction") return FullscreenBehaviorPolicy::ShowOnlyOnInteraction;
    if (value == "hide_in_games_and_presentations") return FullscreenBehaviorPolicy::HideInGamesAndPresentations;
    return FullscreenBehaviorPolicy::HideInFullscreenApps;
}

const char* ToString(EasingStyle style) noexcept {
    switch (style) {
        case EasingStyle::SpringNatural: return "spring_natural";
        case EasingStyle::SpringSnappy: return "spring_snappy";
        case EasingStyle::SpringBouncy: return "spring_bouncy";
        case EasingStyle::SmoothCubic: return "smooth_cubic";
        case EasingStyle::InstantReducedMotion: return "instant_reduced_motion";
    }
    return "spring_natural";
}

EasingStyle ParseEasingStyle(const std::string& value) noexcept {
    if (value == "spring_snappy") return EasingStyle::SpringSnappy;
    if (value == "spring_bouncy") return EasingStyle::SpringBouncy;
    if (value == "smooth_cubic") return EasingStyle::SmoothCubic;
    if (value == "instant_reduced_motion") return EasingStyle::InstantReducedMotion;
    return EasingStyle::SpringNatural;
}

} // namespace aura::core
