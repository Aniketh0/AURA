#include "DisplayModels.h"

#include <algorithm>
#include <cmath>

namespace aura::core {

namespace {

constexpr float kCanvasHorizontalShadowMarginDip = 36.0f;
constexpr float kCanvasBottomShadowMarginDip = 40.0f;
constexpr float kHoverStripHeightDip = 4.0f;

float ComputeAlignedXInMonitorDip(
    float monitorWidthDip,
    float itemWidthDip,
    HorizontalAlignmentMode alignment,
    float customOffsetDip) noexcept {
    switch (alignment) {
        case HorizontalAlignmentMode::Left:
            return std::clamp(24.0f + customOffsetDip, 0.0f, std::max(0.0f, monitorWidthDip - itemWidthDip));
        case HorizontalAlignmentMode::Right:
            return std::clamp(monitorWidthDip - itemWidthDip - 24.0f + customOffsetDip, 0.0f, std::max(0.0f, monitorWidthDip - itemWidthDip));
        case HorizontalAlignmentMode::CustomOffset:
            return std::clamp((monitorWidthDip - itemWidthDip) * 0.5f + customOffsetDip, 0.0f, std::max(0.0f, monitorWidthDip - itemWidthDip));
        case HorizontalAlignmentMode::Center:
        default:
            return std::max(0.0f, (monitorWidthDip - itemWidthDip) * 0.5f);
    }
}

bool PointInRoundedBox(
    float px,
    float py,
    float rx,
    float ry,
    float rw,
    float rh,
    float topRadius,
    float bottomRadius) noexcept {
    if (px < rx || px > rx + rw || py < ry || py > ry + rh) {
        return false;
    }

    const float halfW = rw * 0.5f;
    const float halfH = rh * 0.5f;
    const float cx = rx + halfW;
    const float cy = ry + halfH;
    const float dx = std::abs(px - cx);
    const float dy = py - cy; // negative = top half, positive = bottom half

    const float r = std::clamp((dy < 0.0f) ? topRadius : bottomRadius, 0.0f, std::min(halfW, halfH));
    if (r <= 0.5f) {
        return true;
    }

    const float qx = dx - (halfW - r);
    const float qy = std::abs(dy) - (halfH - r);
    if (qx <= 0.0f || qy <= 0.0f) {
        return true;
    }
    return (qx * qx + qy * qy) <= (r * r);
}

} // namespace

MonitorDescriptor ViewportGeometryCalculator::SelectTargetMonitor(
    const std::vector<MonitorDescriptor>& monitors,
    const std::string& preferredMonitorId) {
    if (monitors.empty()) {
        return MonitorDescriptor{
            .monitorId = "\\\\.\\DISPLAY1",
            .friendlyName = "Fallback Display (1920x1080)",
            .isPrimary = true,
            .bounds = {0, 0, 1920, 1080},
            .workArea = {0, 0, 1920, 1040},
            .dpiX = 96,
            .dpiY = 96,
            .rotationDegrees = 0};
    }

    if (!preferredMonitorId.empty()) {
        for (const auto& m : monitors) {
            if (m.monitorId == preferredMonitorId) {
                return m;
            }
        }
    }

    for (const auto& m : monitors) {
        if (m.isPrimary) {
            return m;
        }
    }
    return monitors.front();
}

std::int32_t ViewportGeometryCalculator::DipToPhysical(float dip, float scaleFactor, bool snapPixel) noexcept {
    const float scaled = dip * std::max(0.5f, scaleFactor);
    return snapPixel ? static_cast<std::int32_t>(std::lround(scaled))
                     : static_cast<std::int32_t>(scaled);
}

float ViewportGeometryCalculator::PhysicalToDip(std::int32_t px, float scaleFactor) noexcept {
    return static_cast<float>(px) / std::max(0.5f, scaleFactor);
}

SurfaceGeometryTarget ViewportGeometryCalculator::ComputeTarget(
    const MonitorDescriptor& monitor,
    const AuraConfig& config,
    IslandVisualState visualState,
    bool isHovered) {
    SurfaceGeometryTarget out{};
    out.mode = config.displayMode.activeMode;
    out.state = visualState;

    const float scale = monitor.ScaleFactor();
    const bool snap = config.display.highDpiCrispPixelSnap;
    const float monitorWidthDip = PhysicalToDip(monitor.bounds.width, scale);

    // Compute fixed maximum canvas size so AppWindow never needs per-frame MoveAndResize
    const float maxInteractiveWidthDip = std::max(
        config.notch.expandedWidthDip + config.notch.topShoulderFilletDip * 2.0f,
        config.island.interactiveWidthDip);
    const float maxInteractiveHeightDip = std::max(
        config.notch.expandedHeightDip,
        config.island.topOffsetDip + config.island.interactiveHeightDip);

    const float canvasWidthDip = std::min(
        monitorWidthDip,
        maxInteractiveWidthDip + kCanvasHorizontalShadowMarginDip * 2.0f);
    const float canvasHeightDip = maxInteractiveHeightDip + kCanvasBottomShadowMarginDip;

    float activeWidthDip = 0.0f;
    float activeHeightDip = 0.0f;
    float activeTopDip = 0.0f;
    HorizontalAlignmentMode align = HorizontalAlignmentMode::Center;
    float customOffsetDip = 0.0f;
    IdleVisibilityPolicy idlePolicy = IdleVisibilityPolicy::AlwaysVisible;

    if (out.mode == DisplayMode::Notch) {
        const auto& n = config.notch;
        align = n.horizontalAlignment;
        customOffsetDip = n.customHorizontalOffsetDip;
        idlePolicy = n.idlePolicy;
        activeTopDip = 0.0f; // Strictly anchored to top physical pixel edge of monitor!
        out.topCornerRadiusDip = 0.0f;
        out.bottomCornerRadiusDip = n.bottomCornerRadiusDip;
        out.topShoulderFilletDip = n.topShoulderFilletDip;

        switch (visualState) {
            case IslandVisualState::HiddenFullscreen:
                activeWidthDip = n.compactWidthDip;
                activeHeightDip = 0.0f;
                out.opacity = 0.0f;
                out.interactiveHitTestEnabled = false;
                break;
            case IslandVisualState::Idle:
                if (!isHovered && (idlePolicy == IdleVisibilityPolicy::AutoHideWhenIdle ||
                                   idlePolicy == IdleVisibilityPolicy::ShowOnHoverOnly)) {
                    activeWidthDip = n.compactWidthDip;
                    activeHeightDip = kHoverStripHeightDip;
                    out.opacity = 0.02f;
                    out.hoverStripOnly = true;
                } else {
                    activeWidthDip = n.compactWidthDip;
                    activeHeightDip = n.compactHeightDip;
                    out.opacity = n.opacity;
                }
                break;
            case IslandVisualState::Compact:
                activeWidthDip = n.compactWidthDip + 36.0f;
                activeHeightDip = n.compactHeightDip + 2.0f;
                out.opacity = n.opacity;
                break;
            case IslandVisualState::Expanded:
                activeWidthDip = n.expandedWidthDip * 0.92f;
                activeHeightDip = n.expandedHeightDip * 0.78f;
                out.opacity = 1.0f;
                break;
            case IslandVisualState::Interactive:
                activeWidthDip = n.expandedWidthDip;
                activeHeightDip = n.expandedHeightDip;
                out.opacity = 1.0f;
                break;
        }
    } else {
        const auto& d = config.island;
        align = d.horizontalAlignment;
        customOffsetDip = d.customHorizontalOffsetDip;
        idlePolicy = d.idlePolicy;
        activeTopDip = d.topOffsetDip;
        out.topShoulderFilletDip = 0.0f;

        switch (visualState) {
            case IslandVisualState::HiddenFullscreen:
                activeWidthDip = d.idleWidthDip;
                activeHeightDip = d.idleHeightDip;
                out.opacity = 0.0f;
                out.scale = 0.88f;
                out.interactiveHitTestEnabled = false;
                break;
            case IslandVisualState::Idle:
                if (!isHovered && (idlePolicy == IdleVisibilityPolicy::AutoHideWhenIdle ||
                                   idlePolicy == IdleVisibilityPolicy::ShowOnHoverOnly)) {
                    activeWidthDip = d.idleWidthDip;
                    activeHeightDip = kHoverStripHeightDip;
                    activeTopDip = 0.0f;
                    out.opacity = 0.02f;
                    out.hoverStripOnly = true;
                } else {
                    activeWidthDip = d.idleWidthDip;
                    activeHeightDip = d.idleHeightDip;
                    out.opacity = d.opacity;
                }
                break;
            case IslandVisualState::Compact:
                activeWidthDip = d.compactWidthDip;
                activeHeightDip = d.compactHeightDip;
                out.opacity = d.opacity;
                break;
            case IslandVisualState::Expanded:
                activeWidthDip = d.expandedWidthDip;
                activeHeightDip = d.expandedHeightDip;
                out.opacity = 1.0f;
                break;
            case IslandVisualState::Interactive:
                activeWidthDip = d.interactiveWidthDip;
                activeHeightDip = d.interactiveHeightDip;
                out.opacity = 1.0f;
                break;
        }

        const float autoCapsuleRadius = activeHeightDip * 0.5f;
        const float resolvedRadius = (d.cornerRadiusOverrideDip >= 0.0f)
            ? std::min(d.cornerRadiusOverrideDip, autoCapsuleRadius)
            : ((visualState == IslandVisualState::Expanded || visualState == IslandVisualState::Interactive)
                   ? std::min(26.0f, autoCapsuleRadius)
                   : autoCapsuleRadius);
        out.topCornerRadiusDip = resolvedRadius;
        out.bottomCornerRadiusDip = resolvedRadius;
    }

    const float canvasXInMonitorDip = ComputeAlignedXInMonitorDip(
        monitorWidthDip, canvasWidthDip, align, customOffsetDip);
    const float surfaceXInMonitorDip = ComputeAlignedXInMonitorDip(
        monitorWidthDip, activeWidthDip, align, customOffsetDip);

    out.canvasPhysicalBounds = PhysicalRect{
        .x = monitor.bounds.x + DipToPhysical(canvasXInMonitorDip, scale, snap),
        .y = monitor.bounds.y, // Always flush with top of target monitor
        .width = DipToPhysical(canvasWidthDip, scale, snap),
        .height = DipToPhysical(canvasHeightDip, scale, snap)};

    out.surfaceInCanvasDip = LogicalRect{
        .x = surfaceXInMonitorDip - canvasXInMonitorDip,
        .y = activeTopDip,
        .width = activeWidthDip,
        .height = activeHeightDip};

    out.surfaceScreenPhysical = PhysicalRect{
        .x = monitor.bounds.x + DipToPhysical(surfaceXInMonitorDip, scale, snap),
        .y = monitor.bounds.y + DipToPhysical(activeTopDip, scale, snap),
        .width = DipToPhysical(activeWidthDip, scale, snap),
        .height = DipToPhysical(activeHeightDip, scale, snap)};

    return out;
}

HitZone HitTestGeometry::EvaluatePhysicalPoint(
    std::int32_t screenX,
    std::int32_t screenY,
    const SurfaceGeometryTarget& geometry,
    float monitorScaleFactor) noexcept {
    if (!geometry.interactiveHitTestEnabled || geometry.surfaceScreenPhysical.height <= 0) {
        return HitZone::TransparentPassThrough;
    }

    const float scale = std::max(0.5f, monitorScaleFactor);
    const float px = static_cast<float>(screenX);
    const float py = static_cast<float>(screenY);
    const float rx = static_cast<float>(geometry.surfaceScreenPhysical.x);
    const float ry = static_cast<float>(geometry.surfaceScreenPhysical.y);
    const float rw = static_cast<float>(geometry.surfaceScreenPhysical.width);
    const float rh = static_cast<float>(geometry.surfaceScreenPhysical.height);

    if (geometry.hoverStripOnly) {
        if (px >= rx && px <= rx + rw && py >= ry && py <= ry + std::max(rh, 6.0f * scale)) {
            return HitZone::HoverTriggerStrip;
        }
        return HitZone::TransparentPassThrough;
    }

    const float topRadPx = geometry.topCornerRadiusDip * scale;
    const float bottomRadPx = geometry.bottomCornerRadiusDip * scale;

    if (PointInRoundedBox(px, py, rx, ry, rw, rh, topRadPx, bottomRadPx)) {
        return HitZone::InteractiveSurface;
    }

    // In Notch mode, also include the top reverse-fillet shoulder band right at the top bezel
    if (geometry.mode == DisplayMode::Notch && geometry.topShoulderFilletDip > 0.0f) {
        const float shoulderPx = geometry.topShoulderFilletDip * scale;
        if (py >= ry && py <= ry + shoulderPx &&
            px >= (rx - shoulderPx) && px <= (rx + rw + shoulderPx)) {
            return HitZone::InteractiveSurface;
        }
    }

    return HitZone::TransparentPassThrough;
}

ForegroundClassification FullscreenClassifier::Classify(
    const ForegroundWindowObservation& obs,
    const MonitorDescriptor& targetMonitor) noexcept {
    if (obs.osState == OsNotificationState::RunningD3dFullscreen ||
        obs.osState == OsNotificationState::PresentationMode) {
        return ForegroundClassification::FullscreenGameOrPresentation;
    }

    if (!obs.hasForegroundWindow || obs.isAuraOwnWindow || obs.isDesktopOrShellWindow) {
        return ForegroundClassification::NormalDesktop;
    }

    // Check if window is on the same monitor (intersects significantly)
    const std::int32_t overlapLeft = std::max(obs.windowBounds.x, targetMonitor.bounds.x);
    const std::int32_t overlapTop = std::max(obs.windowBounds.y, targetMonitor.bounds.y);
    const std::int32_t overlapRight = std::min(obs.windowBounds.Right(), targetMonitor.bounds.Right());
    const std::int32_t overlapBottom = std::min(obs.windowBounds.Bottom(), targetMonitor.bounds.Bottom());
    const bool onTargetMonitor = (overlapRight > overlapLeft) && (overlapBottom > overlapTop);

    if (!onTargetMonitor) {
        return ForegroundClassification::NormalDesktop;
    }

    // Standard maximized windows either carry WS_MAXIMIZE with standard frame/caption
    // OR match rcWork while leaving a visible taskbar (rcWork != rcMonitor).
    const bool taskbarPresent = (targetMonitor.workArea != targetMonitor.bounds);
    const bool matchesWorkAreaOnly = taskbarPresent &&
        std::abs(obs.windowBounds.x - targetMonitor.workArea.x) <= 12 &&
        std::abs(obs.windowBounds.y - targetMonitor.workArea.y) <= 12 &&
        std::abs(obs.windowBounds.width - targetMonitor.workArea.width) <= 24 &&
        std::abs(obs.windowBounds.height - targetMonitor.workArea.height) <= 24 &&
        (obs.windowBounds.height < targetMonitor.bounds.height - 16);

    if (matchesWorkAreaOnly || (obs.isMaximizedStyle && obs.hasCaptionOrThickFrame)) {
        return ForegroundClassification::MaximizedWindow;
    }

    const bool coversFullMonitor =
        obs.windowBounds.x <= targetMonitor.bounds.x &&
        obs.windowBounds.y <= targetMonitor.bounds.y &&
        obs.windowBounds.Right() >= targetMonitor.bounds.Right() &&
        obs.windowBounds.Bottom() >= targetMonitor.bounds.Bottom();

    if (coversFullMonitor && !obs.hasCaptionOrThickFrame) {
        return (obs.osState == OsNotificationState::BusyFullscreenApp)
            ? ForegroundClassification::FullscreenApplication
            : ForegroundClassification::FullscreenApplication;
    }

    return obs.isMaximizedStyle
        ? ForegroundClassification::MaximizedWindow
        : ForegroundClassification::NormalDesktop;
}

bool FullscreenClassifier::ShouldSuppressOverlay(
    ForegroundClassification classification,
    FullscreenBehaviorPolicy policy,
    bool userExplicitlyInteracting) noexcept {
    if (classification == ForegroundClassification::NormalDesktop ||
        classification == ForegroundClassification::MaximizedWindow) {
        return false; // Crucial rule: NEVER hide merely because a window is maximized!
    }

    switch (policy) {
        case FullscreenBehaviorPolicy::AlwaysShow:
            return false;
        case FullscreenBehaviorPolicy::ShowOnlyOnInteraction:
            return !userExplicitlyInteracting;
        case FullscreenBehaviorPolicy::HideInGamesAndPresentations:
            return classification == ForegroundClassification::FullscreenGameOrPresentation;
        case FullscreenBehaviorPolicy::HideInFullscreenApps:
        default:
            return true;
    }
}

} // namespace aura::core
