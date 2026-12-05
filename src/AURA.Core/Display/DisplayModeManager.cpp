#include "DisplayModeManager.h"

#include <algorithm>

namespace aura::core {

DisplayModeManager::DisplayModeManager(
    std::shared_ptr<IActivityOrchestrator> orchestrator,
    std::shared_ptr<IThemeEngine> themeEngine,
    AuraConfig initialConfig)
    : orchestrator_(std::move(orchestrator)),
      themeEngine_(std::move(themeEngine)),
      config_(std::move(initialConfig)) {
    config_.ValidateAndClamp();

    if (orchestrator_) {
        latestOrchestratorSnapshot_ = orchestrator_->Snapshot();
        orchestrator_->Subscribe([this](const OrchestratorSnapshot& snap) {
            std::shared_ptr<IDisplayModeRenderer> active;
            PresentationFrame frame{};
            {
                std::scoped_lock lock(mutex_);
                latestOrchestratorSnapshot_ = snap;
                if (!snap.primaryActivity.has_value()) {
                    userExpandedInteractive_ = false;
                }
                frame = RecomputeTargetLocked(SteadyClock::now(), false);
                active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
            }
            DispatchToRenderer(nullptr, active, false, frame);
        });
    }

    std::scoped_lock lock(mutex_);
    lastFrame_ = RecomputeTargetLocked(SteadyClock::now(), true);
}

DisplayMode DisplayModeManager::ActiveMode() const noexcept {
    std::scoped_lock lock(mutex_);
    return config_.displayMode.activeMode;
}

void DisplayModeManager::RegisterRenderer(std::shared_ptr<IDisplayModeRenderer> renderer) {
    if (!renderer) return;
    std::shared_ptr<IDisplayModeRenderer> toActivate;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        if (renderer->SupportedMode() == DisplayMode::Notch) {
            notchRenderer_ = renderer;
        } else {
            islandRenderer_ = renderer;
        }
        if (renderer->SupportedMode() == config_.displayMode.activeMode) {
            toActivate = renderer;
            frame = lastFrame_;
        }
    }
    if (toActivate) {
        toActivate->OnActivated(frame);
    }
}

void DisplayModeManager::SetMode(DisplayMode mode) {
    std::shared_ptr<IDisplayModeRenderer> oldRenderer;
    std::shared_ptr<IDisplayModeRenderer> newRenderer;
    PresentationFrame frame{};
    bool changed = false;

    {
        std::scoped_lock lock(mutex_);
        if (config_.displayMode.activeMode != mode) {
            oldRenderer = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
            // Crucial: ONLY activeMode changes — NotchSettings and DynamicIslandSettings remain untouched!
            config_.displayMode.activeMode = mode;
            newRenderer = (mode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
            frame = RecomputeTargetLocked(SteadyClock::now(), false);
            changed = true;
        }
    }

    if (changed) {
        DispatchToRenderer(oldRenderer, newRenderer, true, frame);
    }
}

void DisplayModeManager::ApplyConfiguration(const AuraConfig& config) {
    std::shared_ptr<IDisplayModeRenderer> oldRenderer;
    std::shared_ptr<IDisplayModeRenderer> activeRenderer;
    PresentationFrame frame{};
    bool modeChanged = false;

    {
        std::scoped_lock lock(mutex_);
        const DisplayMode prevMode = config_.displayMode.activeMode;
        config_ = config;
        config_.ValidateAndClamp();

        modeChanged = (prevMode != config_.displayMode.activeMode);
        if (modeChanged) {
            oldRenderer = (prevMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
        }
        activeRenderer = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
        frame = RecomputeTargetLocked(SteadyClock::now(), EffectiveReducedMotionLocked());
    }

    DispatchToRenderer(oldRenderer, activeRenderer, modeChanged, frame);
}

void DisplayModeManager::UpdateMonitors(const std::vector<MonitorDescriptor>& monitors) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        monitors_ = monitors;
        frame = RecomputeTargetLocked(SteadyClock::now(), true);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::UpdateForegroundObservation(const ForegroundWindowObservation& observation) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        foreground_ = observation;
        frame = RecomputeTargetLocked(SteadyClock::now(), false);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::SetBackdropBlurSupported(bool supported) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        backdropBlurSupported_ = supported;
        frame = RecomputeTargetLocked(SteadyClock::now(), false);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::OnPointerEntered(SteadyTimePoint now) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        pointerHovered_ = true;
        hoverStartTime_ = now;
        frame = RecomputeTargetLocked(now, false);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::OnPointerExited(SteadyTimePoint now) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        pointerHovered_ = false;
        hoverStartTime_.reset();
        frame = RecomputeTargetLocked(now, false);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::OnPrimaryClick(SteadyTimePoint now) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        userExpandedInteractive_ = !userExpandedInteractive_;
        frame = RecomputeTargetLocked(now, false);
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }
    DispatchToRenderer(nullptr, active, false, frame);
}

void DisplayModeManager::OnOutsideClick(SteadyTimePoint now) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    bool changed = false;
    {
        std::scoped_lock lock(mutex_);
        if (config_.general.clickOutsideToDismiss && userExpandedInteractive_) {
            userExpandedInteractive_ = false;
            pointerHovered_ = false;
            hoverStartTime_.reset();
            frame = RecomputeTargetLocked(now, false);
            active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
            changed = true;
        }
    }
    if (changed) {
        DispatchToRenderer(nullptr, active, false, frame);
    }
}

void DisplayModeManager::OnDragHorizontalOffsetDip(float deltaDip) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    bool changed = false;
    {
        std::scoped_lock lock(mutex_);
        if (config_.general.allowDragReposition) {
            if (config_.displayMode.activeMode == DisplayMode::Notch) {
                config_.notch.horizontalAlignment = HorizontalAlignmentMode::CustomOffset;
                config_.notch.customHorizontalOffsetDip += deltaDip;
            } else {
                config_.island.horizontalAlignment = HorizontalAlignmentMode::CustomOffset;
                config_.island.customHorizontalOffsetDip += deltaDip;
            }
            config_.ValidateAndClamp();
            frame = RecomputeTargetLocked(SteadyClock::now(), true);
            active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
            changed = true;
        }
    }
    if (changed) {
        DispatchToRenderer(nullptr, active, false, frame);
    }
}

IslandVisualState DisplayModeManager::DetermineDesiredVisualStateLocked(SteadyTimePoint now) const noexcept {
    const auto targetMon = ViewportGeometryCalculator::SelectTargetMonitor(
        monitors_, config_.display.preferredMonitorId);
    const auto fgClass = FullscreenClassifier::Classify(foreground_, targetMon);
    if (FullscreenClassifier::ShouldSuppressOverlay(
            fgClass,
            config_.display.fullscreenPolicy,
            pointerHovered_ || userExpandedInteractive_)) {
        return IslandVisualState::HiddenFullscreen;
    }

    if (userExpandedInteractive_) {
        return IslandVisualState::Interactive;
    }

    const bool hasPrimary = latestOrchestratorSnapshot_.primaryActivity.has_value();
    const bool hoverReady = pointerHovered_ &&
        config_.general.hoverToExpand &&
        hoverStartTime_.has_value() &&
        (std::chrono::duration_cast<std::chrono::milliseconds>(now - *hoverStartTime_).count() >=
         static_cast<std::int64_t>(config_.general.hoverExpandDelayMs));

    if (!hasPrimary) {
        return hoverReady ? IslandVisualState::Expanded : IslandVisualState::Idle;
    }

    const auto& primary = *latestOrchestratorSnapshot_.primaryActivity;
    if (hoverReady || primary.category == ActivityCategory::Pinned) {
        return IslandVisualState::Interactive;
    }

    // Incoming notifications and critical volume feedback appear in Expanded preview automatically
    if (primary.category == ActivityCategory::Transient &&
        static_cast<std::uint16_t>(primary.priority) >=
            static_cast<std::uint16_t>(ActivityPriority::StandardNotification)) {
        return IslandVisualState::Expanded;
    }

    return IslandVisualState::Compact;
}

SpringParameters DisplayModeManager::ActiveSpringLocked() const noexcept {
    if (config_.displayMode.activeMode == DisplayMode::Notch) {
        const bool expanding = (lastFrame_.visualState == IslandVisualState::Expanded ||
                                lastFrame_.visualState == IslandVisualState::Interactive);
        const float durationSec = static_cast<float>(
            expanding ? config_.notch.expansionDurationMs : config_.notch.collapseDurationMs) / 1000.0f;
        return SpringParameters::FromEasingStyle(
            config_.animation.defaultEasing,
            durationSec,
            0.88f,
            config_.animation.globalSpeedMultiplier);
    }

    return SpringParameters::FromEasingStyle(
        config_.island.easing,
        config_.island.springResponseSeconds,
        config_.island.springDampingRatio,
        config_.animation.globalSpeedMultiplier);
}

bool DisplayModeManager::EffectiveReducedMotionLocked() const noexcept {
    return config_.animation.forceReducedMotion ||
           config_.animation.defaultEasing == EasingStyle::InstantReducedMotion ||
           (config_.animation.respectSystemReducedMotion && systemReducedMotion_);
}

PresentationFrame DisplayModeManager::RecomputeTargetLocked(SteadyTimePoint now, bool snapImmediately) {
    PresentationFrame frame{};
    frame.mode = config_.displayMode.activeMode;
    frame.visualState = DetermineDesiredVisualStateLocked(now);
    frame.targetMonitor = ViewportGeometryCalculator::SelectTargetMonitor(
        monitors_, config_.display.preferredMonitorId);
    frame.targetGeometry = ViewportGeometryCalculator::ComputeTarget(
        frame.targetMonitor, config_, frame.visualState, pointerHovered_);

    if (themeEngine_) {
        frame.resolvedTheme = themeEngine_->Resolve(config_.theme, backdropBlurSupported_);
    } else {
        frame.resolvedTheme = ThemeEngine::CreateObsidianPreset();
    }

    frame.activities = latestOrchestratorSnapshot_;
    frame.dragPositioningActive = config_.general.allowDragReposition;
    frame.backdropBlurSupported = backdropBlurSupported_;

    if (snapImmediately || EffectiveReducedMotionLocked()) {
        animator_.SnapToTarget(frame.targetGeometry);
    } else {
        animator_.Retarget(frame.targetGeometry);
    }
    frame.animatedFrame = animator_.CurrentFrame();
    lastFrame_ = frame;
    return frame;
}

PresentationFrame DisplayModeManager::StepAnimation(float dtSeconds, SteadyTimePoint now) {
    std::shared_ptr<IDisplayModeRenderer> active;
    PresentationFrame frame{};
    {
        std::scoped_lock lock(mutex_);
        const auto desired = DetermineDesiredVisualStateLocked(now);
        if (desired != lastFrame_.visualState) {
            RecomputeTargetLocked(now, false);
        }
        lastFrame_.animatedFrame = animator_.Step(
            dtSeconds, ActiveSpringLocked(), EffectiveReducedMotionLocked());

        // Keep live physical hit-test rect synchronized with animated DIP coordinates
        const float scale = lastFrame_.targetMonitor.ScaleFactor();
        const bool snap = config_.display.highDpiCrispPixelSnap;
        lastFrame_.targetGeometry.surfaceScreenPhysical = PhysicalRect{
            .x = lastFrame_.targetGeometry.canvasPhysicalBounds.x +
                 ViewportGeometryCalculator::DipToPhysical(lastFrame_.animatedFrame.surfaceInCanvasDip.x, scale, snap),
            .y = lastFrame_.targetGeometry.canvasPhysicalBounds.y +
                 ViewportGeometryCalculator::DipToPhysical(lastFrame_.animatedFrame.surfaceInCanvasDip.y, scale, snap),
            .width = ViewportGeometryCalculator::DipToPhysical(lastFrame_.animatedFrame.surfaceInCanvasDip.width, scale, snap),
            .height = ViewportGeometryCalculator::DipToPhysical(lastFrame_.animatedFrame.surfaceInCanvasDip.height, scale, snap)};

        frame = lastFrame_;
        active = (config_.displayMode.activeMode == DisplayMode::Notch) ? notchRenderer_ : islandRenderer_;
    }

    if (active) {
        active->RenderFrame(frame);
    }
    return frame;
}

PresentationFrame DisplayModeManager::CurrentFrame() const {
    std::scoped_lock lock(mutex_);
    return lastFrame_;
}

AuraConfig DisplayModeManager::CurrentConfiguration() const {
    std::scoped_lock lock(mutex_);
    return config_;
}

void DisplayModeManager::DispatchToRenderer(
    const std::shared_ptr<IDisplayModeRenderer>& deactivated,
    const std::shared_ptr<IDisplayModeRenderer>& active,
    bool modeChanged,
    const PresentationFrame& frame) {
    if (modeChanged && deactivated) {
        deactivated->OnDeactivated();
    }
    if (active) {
        if (modeChanged) {
            active->OnActivated(frame);
        } else {
            active->RenderFrame(frame);
        }
    }
}

} // namespace aura::core
