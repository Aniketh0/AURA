#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace aura::core {

inline constexpr std::uint32_t kCurrentConfigSchemaVersion = 1;

enum class DisplayMode : std::uint8_t {
    Notch = 0,
    DynamicIsland = 1
};

enum class IslandVisualState : std::uint8_t {
    Idle = 0,
    Compact = 1,
    Expanded = 2,
    Interactive = 3,
    HiddenFullscreen = 4
};

enum class HorizontalAlignmentMode : std::uint8_t {
    Left = 0,
    Center = 1,
    Right = 2,
    CustomOffset = 3
};

enum class IdleVisibilityPolicy : std::uint8_t {
    AlwaysVisible = 0,
    AutoHideWhenIdle = 1,
    ShowOnHoverOnly = 2
};

enum class FullscreenBehaviorPolicy : std::uint8_t {
    AlwaysShow = 0,
    HideInFullscreenApps = 1,
    ShowOnlyOnInteraction = 2,
    HideInGamesAndPresentations = 3
};

enum class EasingStyle : std::uint8_t {
    SpringNatural = 0,
    SpringSnappy = 1,
    SpringBouncy = 2,
    SmoothCubic = 3,
    InstantReducedMotion = 4
};

struct HotkeyBinding {
    bool ctrl{true};
    bool alt{true};
    bool shift{true};
    std::uint32_t virtualKey{0x7B}; // VK_F12 default: Ctrl + Alt + Shift + F12
};

struct GeneralSettings {
    bool hoverToExpand{true};
    std::uint32_t hoverExpandDelayMs{220};
    bool clickOutsideToDismiss{true};
    bool allowDragReposition{false};
    bool enableDiagnosticsOverlay{false};
    HotkeyBinding emergencyExitShortcut{};
};

struct DisplayModeSettings {
    DisplayMode activeMode{DisplayMode::DynamicIsland};
};

// Preserved independently when switching to DynamicIslandMode
struct NotchSettings {
    float compactWidthDip{208.0f};
    float compactHeightDip{32.0f};
    float expandedWidthDip{392.0f};
    float expandedHeightDip{156.0f};
    float bottomCornerRadiusDip{16.0f};
    float topShoulderFilletDip{10.0f};
    std::string backgroundColorHex{"#FF0A0A0E"};
    float opacity{0.98f};
    float blurIntensity{0.0f};
    std::string borderColorHex{"#26FFFFFF"};
    float borderThicknessDip{1.0f};
    float shadowIntensity{0.38f};
    HorizontalAlignmentMode horizontalAlignment{HorizontalAlignmentMode::Center};
    float customHorizontalOffsetDip{0.0f};
    IdleVisibilityPolicy idlePolicy{IdleVisibilityPolicy::AlwaysVisible};
    bool showIdleClock{true};
    bool showIdleStatusDot{true};
    std::uint32_t expansionDurationMs{260};
    std::uint32_t collapseDurationMs{220};
};

// Preserved independently when switching to NotchMode
struct DynamicIslandSettings {
    float idleWidthDip{124.0f};
    float idleHeightDip{34.0f};
    float compactWidthDip{236.0f};
    float compactHeightDip{38.0f};
    float expandedWidthDip{368.0f};
    float expandedHeightDip{116.0f};
    float interactiveWidthDip{416.0f};
    float interactiveHeightDip{172.0f};
    float topOffsetDip{12.0f};
    float cornerRadiusOverrideDip{-1.0f}; // < 0 means full pill capsule (height / 2)
    float contentPaddingDip{14.0f};
    std::string backgroundColorHex{"#F2101218"};
    std::string accentColorHex{"#FF5E8BFF"};
    float opacity{0.96f};
    float blurIntensity{0.65f};
    std::string borderColorHex{"#2EFFFFFF"};
    float borderThicknessDip{1.0f};
    float shadowIntensity{0.45f};
    HorizontalAlignmentMode horizontalAlignment{HorizontalAlignmentMode::Center};
    float customHorizontalOffsetDip{0.0f};
    IdleVisibilityPolicy idlePolicy{IdleVisibilityPolicy::AlwaysVisible};
    float springResponseSeconds{0.30f};
    float springDampingRatio{0.82f};
    EasingStyle easing{EasingStyle::SpringNatural};
};

struct ThemeOverrides {
    bool useCustomBackground{false};
    std::string customBackgroundHex{"#F5101218"};
    bool useCustomAccent{false};
    std::string customAccentHex{"#FF5E8BFF"};
    bool useCustomText{false};
    std::string customTextHex{"#FFF5F7FA"};
    bool useCustomBorder{false};
    std::string customBorderHex{"#33FFFFFF"};
    float opacityMultiplier{1.0f};
    float blurOverride{-1.0f}; // < 0 uses theme default
    float shadowOverride{-1.0f};
};

struct ThemeSettings {
    std::string activeThemeId{"obsidian"}; // obsidian | glass | neon | minimal
    ThemeOverrides overrides{};
};

struct ActivitySettings {
    bool enableMedia{true};
    bool enableVolume{true};
    bool enableTimer{true};
    bool enableNotifications{true};
    bool enableProgress{true};
    std::uint32_t volumeHudDurationMs{1800};
    std::uint32_t notificationDurationMs{4500};
    bool volumeYieldsToPersistent{true};
};

struct NotificationSettings {
    bool listenerEnabled{false}; // Opt-in: never silently collect notifications
    bool showBodyPreview{true};
    bool hideWhenScreenLocked{true};
    std::vector<std::string> mutedAppIds{};
};

struct AnimationSettings {
    float globalSpeedMultiplier{1.0f};
    bool respectSystemReducedMotion{true};
    bool forceReducedMotion{false};
    EasingStyle defaultEasing{EasingStyle::SpringNatural};
};

struct DisplaySettings {
    std::string preferredMonitorId{}; // Empty = system primary display
    FullscreenBehaviorPolicy fullscreenPolicy{FullscreenBehaviorPolicy::HideInFullscreenApps};
    bool highDpiCrispPixelSnap{true};
};

struct PersistedTimerRecord {
    std::string timerId;
    std::string label;
    std::int64_t totalDurationMs{0};
    std::int64_t remainingMsAtSave{0};
    std::int64_t savedEpochMs{0};
    bool wasRunning{false};
};

struct AuraConfig {
    std::uint32_t schemaVersion{kCurrentConfigSchemaVersion};
    GeneralSettings general{};
    DisplayModeSettings displayMode{};
    NotchSettings notch{};
    DynamicIslandSettings island{};
    ThemeSettings theme{};
    ActivitySettings activities{};
    NotificationSettings notifications{};
    AnimationSettings animation{};
    DisplaySettings display{};
    std::vector<PersistedTimerRecord> persistedTimers{};

    // Clamps out-of-bounds geometry, opacity, blur, and timing fields safely in place.
    // Returns true if all incoming fields were already valid; false if clamping/repairs occurred.
    bool ValidateAndClamp() noexcept;
};

[[nodiscard]] const char* ToString(DisplayMode mode) noexcept;
[[nodiscard]] DisplayMode ParseDisplayMode(const std::string& value, DisplayMode fallback = DisplayMode::DynamicIsland) noexcept;
[[nodiscard]] const char* ToString(IslandVisualState state) noexcept;
[[nodiscard]] const char* ToString(HorizontalAlignmentMode mode) noexcept;
[[nodiscard]] HorizontalAlignmentMode ParseHorizontalAlignment(const std::string& value) noexcept;
[[nodiscard]] const char* ToString(IdleVisibilityPolicy policy) noexcept;
[[nodiscard]] IdleVisibilityPolicy ParseIdleVisibilityPolicy(const std::string& value) noexcept;
[[nodiscard]] const char* ToString(FullscreenBehaviorPolicy policy) noexcept;
[[nodiscard]] FullscreenBehaviorPolicy ParseFullscreenPolicy(const std::string& value) noexcept;
[[nodiscard]] const char* ToString(EasingStyle style) noexcept;
[[nodiscard]] EasingStyle ParseEasingStyle(const std::string& value) noexcept;

} // namespace aura::core
