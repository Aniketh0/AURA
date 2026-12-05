#pragma once

#include "../Configuration/SettingsModels.h"

#include <cstdint>
#include <string>
#include <vector>

namespace aura::core {

struct PhysicalRect {
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t width{0};
    std::int32_t height{0};

    [[nodiscard]] constexpr std::int32_t Right() const noexcept { return x + width; }
    [[nodiscard]] constexpr std::int32_t Bottom() const noexcept { return y + height; }
    [[nodiscard]] constexpr bool Contains(std::int32_t px, std::int32_t py) const noexcept {
        return px >= x && px < Right() && py >= y && py < Bottom();
    }
    constexpr bool operator==(const PhysicalRect&) const noexcept = default;
};

struct LogicalRect {
    float x{0.0f};
    float y{0.0f};
    float width{0.0f};
    float height{0.0f};
};

struct MonitorDescriptor {
    std::string monitorId{};     // Stable device path / GDI name e.g. "\\.\DISPLAY1"
    std::string friendlyName{};  // e.g. "Primary Display (2560x1440)"
    bool isPrimary{false};
    PhysicalRect bounds{};       // Full physical monitor rect (rcMonitor)
    PhysicalRect workArea{};     // Taskbar-excluded work area (rcWork)
    std::uint32_t dpiX{96};
    std::uint32_t dpiY{96};
    std::uint32_t rotationDegrees{0}; // 0, 90, 180, 270

    [[nodiscard]] float ScaleFactor() const noexcept {
        return (dpiX == 0) ? 1.0f : static_cast<float>(dpiX) / 96.0f;
    }
};

struct SurfaceGeometryTarget {
    DisplayMode mode{DisplayMode::DynamicIsland};
    IslandVisualState state{IslandVisualState::Idle};

    // Fixed outer HWND/AppWindow canvas in virtual-desktop physical pixels
    // (includes shadow & glow margin so AppWindow doesn't resize every 16ms frame)
    PhysicalRect canvasPhysicalBounds{};

    // Surface rect inside the canvas in logical DIPs (consumed by WinUI/Composition)
    LogicalRect surfaceInCanvasDip{};

    // Exact live interactive surface in virtual-desktop physical pixels (consumed by WM_NCHITTEST)
    PhysicalRect surfaceScreenPhysical{};

    float topCornerRadiusDip{0.0f};     // 0 for Notch, height/2 for Dynamic Island
    float bottomCornerRadiusDip{16.0f}; // Configurable for Notch, height/2 for Dynamic Island
    float topShoulderFilletDip{0.0f};   // Outward top bezel fillet in Notch mode
    float opacity{1.0f};
    float scale{1.0f};
    bool interactiveHitTestEnabled{true};
    bool hoverStripOnly{false};
};

class ViewportGeometryCalculator {
public:
    // Selects preferredMonitorId if currently connected; falls back to primary monitor,
    // or first monitor if OS reports none marked primary. Does NOT mutate DisplaySettings.
    [[nodiscard]] static MonitorDescriptor SelectTargetMonitor(
        const std::vector<MonitorDescriptor>& monitors,
        const std::string& preferredMonitorId);

    [[nodiscard]] static std::int32_t DipToPhysical(float dip, float scaleFactor, bool snapPixel = true) noexcept;
    [[nodiscard]] static float PhysicalToDip(std::int32_t px, float scaleFactor) noexcept;

    [[nodiscard]] static SurfaceGeometryTarget ComputeTarget(
        const MonitorDescriptor& monitor,
        const AuraConfig& config,
        IslandVisualState visualState,
        bool isHovered = false);
};

enum class HitZone : std::uint8_t {
    TransparentPassThrough = 0, // Return HTTRANSPARENT -> click reaches app beneath
    HoverTriggerStrip = 1,      // Thin top edge trigger when idle policy = AutoHide / ShowOnHover
    InteractiveSurface = 2      // Return HTCLIENT -> XAML / pointer controls receive input
};

class HitTestGeometry {
public:
    // Evaluates physical cursor coordinates (e.g., from GET_X_LPARAM / GET_Y_LPARAM on WM_NCHITTEST)
    // against the live morphed Notch or Dynamic Island silhouette.
    [[nodiscard]] static HitZone EvaluatePhysicalPoint(
        std::int32_t screenX,
        std::int32_t screenY,
        const SurfaceGeometryTarget& geometry,
        float monitorScaleFactor) noexcept;
};

enum class OsNotificationState : std::uint8_t {
    AcceptsNotifications = 0,     // QUNS_ACCEPTS_NOTIFICATIONS
    QuietTime = 1,                // QUNS_QUIET_TIME
    BusyFullscreenApp = 2,        // QUNS_BUSY (F11 browser video, borderless fullscreen app)
    RunningD3dFullscreen = 3,     // QUNS_RUNNING_D3D_FULL_SCREEN (exclusive fullscreen game)
    PresentationMode = 4,         // QUNS_PRESENTATION_MODE (PowerPoint slideshow, screen share)
    AppNotPresent = 5             // Locked / screensaver
};

struct ForegroundWindowObservation {
    bool hasForegroundWindow{false};
    bool isAuraOwnWindow{false};
    bool isDesktopOrShellWindow{false}; // Progman, WorkerW, Shell_TrayWnd
    bool isMaximizedStyle{false};       // WS_MAXIMIZE
    bool hasCaptionOrThickFrame{true};  // WS_CAPTION | WS_THICKFRAME
    PhysicalRect windowBounds{};
    OsNotificationState osState{OsNotificationState::AcceptsNotifications};
};

enum class ForegroundClassification : std::uint8_t {
    NormalDesktop = 0,
    MaximizedWindow = 1,
    FullscreenApplication = 2,
    FullscreenGameOrPresentation = 3
};

class FullscreenClassifier {
public:
    [[nodiscard]] static ForegroundClassification Classify(
        const ForegroundWindowObservation& obs,
        const MonitorDescriptor& targetMonitor) noexcept;

    [[nodiscard]] static bool ShouldSuppressOverlay(
        ForegroundClassification classification,
        FullscreenBehaviorPolicy policy,
        bool userExplicitlyInteracting) noexcept;
};

} // namespace aura::core
