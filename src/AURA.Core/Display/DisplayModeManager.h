#pragma once

#include "../Animation/SpringPhysicsSolver.h"
#include "../Configuration/SettingsModels.h"
#include "../Orchestrator/ActivityOrchestrator.h"
#include "../Themes/ThemeEngine.h"
#include "DisplayModels.h"

#include <memory>
#include <mutex>
#include <vector>

namespace aura::core {

struct PresentationFrame {
    DisplayMode mode{DisplayMode::DynamicIsland};
    IslandVisualState visualState{IslandVisualState::Idle};
    MonitorDescriptor targetMonitor{};
    SurfaceGeometryTarget targetGeometry{};
    AnimatedSurfaceFrame animatedFrame{};
    DesignTokens resolvedTheme{};
    OrchestratorSnapshot activities{};
    bool dragPositioningActive{false};
    bool backdropBlurSupported{true};
};

class IDisplayModeRenderer {
public:
    virtual ~IDisplayModeRenderer() = default;
    [[nodiscard]] virtual DisplayMode SupportedMode() const noexcept = 0;
    virtual void OnActivated(const PresentationFrame& initialFrame) = 0;
    virtual void RenderFrame(const PresentationFrame& frame) = 0;
    virtual void OnDeactivated() noexcept = 0;
};

class IDisplayModeManager {
public:
    virtual ~IDisplayModeManager() = default;

    [[nodiscard]] virtual DisplayMode ActiveMode() const noexcept = 0;
    virtual void SetMode(DisplayMode mode) = 0;

    virtual void RegisterRenderer(std::shared_ptr<IDisplayModeRenderer> renderer) = 0;

    virtual void ApplyConfiguration(const AuraConfig& config) = 0;
    virtual void UpdateMonitors(const std::vector<MonitorDescriptor>& monitors) = 0;
    virtual void UpdateForegroundObservation(const ForegroundWindowObservation& observation) = 0;
    virtual void SetBackdropBlurSupported(bool supported) = 0;

    // Desktop mouse & touchpad interactions
    virtual void OnPointerEntered(SteadyTimePoint now = SteadyClock::now()) = 0;
    virtual void OnPointerExited(SteadyTimePoint now = SteadyClock::now()) = 0;
    virtual void OnPrimaryClick(SteadyTimePoint now = SteadyClock::now()) = 0;
    virtual void OnOutsideClick(SteadyTimePoint now = SteadyClock::now()) = 0;
    virtual void OnDragHorizontalOffsetDip(float deltaDip) = 0;

    // Advances hover timers, spring physics, and emits PresentationFrame to active renderer
    virtual PresentationFrame StepAnimation(float dtSeconds, SteadyTimePoint now = SteadyClock::now()) = 0;
    [[nodiscard]] virtual PresentationFrame CurrentFrame() const = 0;
    [[nodiscard]] virtual AuraConfig CurrentConfiguration() const = 0;
};

class DisplayModeManager final : public IDisplayModeManager {
public:
    DisplayModeManager(
        std::shared_ptr<IActivityOrchestrator> orchestrator,
        std::shared_ptr<IThemeEngine> themeEngine,
        AuraConfig initialConfig = {});

    [[nodiscard]] DisplayMode ActiveMode() const noexcept override;
    void SetMode(DisplayMode mode) override;

    void RegisterRenderer(std::shared_ptr<IDisplayModeRenderer> renderer) override;

    void ApplyConfiguration(const AuraConfig& config) override;
    void UpdateMonitors(const std::vector<MonitorDescriptor>& monitors) override;
    void UpdateForegroundObservation(const ForegroundWindowObservation& observation) override;
    void SetBackdropBlurSupported(bool supported) override;

    void OnPointerEntered(SteadyTimePoint now) override;
    void OnPointerExited(SteadyTimePoint now) override;
    void OnPrimaryClick(SteadyTimePoint now) override;
    void OnOutsideClick(SteadyTimePoint now) override;
    void OnDragHorizontalOffsetDip(float deltaDip) override;

    PresentationFrame StepAnimation(float dtSeconds, SteadyTimePoint now) override;
    [[nodiscard]] PresentationFrame CurrentFrame() const override;
    [[nodiscard]] AuraConfig CurrentConfiguration() const override;

private:
    IslandVisualState DetermineDesiredVisualStateLocked(SteadyTimePoint now) const noexcept;
    SpringParameters ActiveSpringLocked() const noexcept;
    bool EffectiveReducedMotionLocked() const noexcept;
    PresentationFrame RecomputeTargetLocked(SteadyTimePoint now, bool snapImmediately);
    void DispatchToRenderer(
        const std::shared_ptr<IDisplayModeRenderer>& deactivated,
        const std::shared_ptr<IDisplayModeRenderer>& active,
        bool modeChanged,
        const PresentationFrame& frame);

    std::shared_ptr<IActivityOrchestrator> orchestrator_;
    std::shared_ptr<IThemeEngine> themeEngine_;

    mutable std::mutex mutex_;
    AuraConfig config_{};
    std::vector<MonitorDescriptor> monitors_{};
    ForegroundWindowObservation foreground_{};
    OrchestratorSnapshot latestOrchestratorSnapshot_{};
    MorphSurfaceAnimator animator_{};

    bool pointerHovered_{false};
    std::optional<SteadyTimePoint> hoverStartTime_{};
    bool userExpandedInteractive_{false};
    bool backdropBlurSupported_{true};
    bool systemReducedMotion_{false};

    std::shared_ptr<IDisplayModeRenderer> notchRenderer_{};
    std::shared_ptr<IDisplayModeRenderer> islandRenderer_{};
    PresentationFrame lastFrame_{};
};

} // namespace aura::core
