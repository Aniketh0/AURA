#include "../TestHarness.h"

#include "../../src/AURA.Core/Animation/SpringPhysicsSolver.h"
#include "../../src/AURA.Core/Display/DisplayModeManager.h"
#include "../../src/AURA.Core/Orchestrator/ActivityOrchestrator.h"
#include "../../src/AURA.Core/Themes/ThemeEngine.h"

using namespace aura::core;
using namespace std::chrono_literals;

namespace {

class RecordingRenderer final : public IDisplayModeRenderer {
public:
    explicit RecordingRenderer(DisplayMode mode) : mode_(mode) {}
    DisplayMode SupportedMode() const noexcept override { return mode_; }
    void OnActivated(const PresentationFrame& frame) override {
        active = true;
        ++activations;
        lastFrame = frame;
    }
    void RenderFrame(const PresentationFrame& frame) override {
        ++framesRendered;
        lastFrame = frame;
    }
    void OnDeactivated() noexcept override {
        active = false;
        ++deactivations;
    }

    bool active{false};
    int activations{0};
    int deactivations{0};
    int framesRendered{0};
    PresentationFrame lastFrame{};
private:
    DisplayMode mode_;
};

} // namespace

AURA_TEST(DisplayModeManager_RuntimeModeSwitchPreservesIndependentSettingsAndActivities) {
    auto orchestrator = std::make_shared<ActivityOrchestrator>();
    auto themeEngine = std::make_shared<ThemeEngine>();

    AuraConfig cfg{};
    cfg.displayMode.activeMode = DisplayMode::DynamicIsland;
    cfg.island.idleWidthDip = 140.0f;
    cfg.island.topOffsetDip = 16.0f;
    cfg.notch.compactWidthDip = 224.0f;
    cfg.notch.bottomCornerRadiusDip = 18.0f;

    DisplayModeManager mgr(orchestrator, themeEngine, cfg);
    auto notchRenderer = std::make_shared<RecordingRenderer>(DisplayMode::Notch);
    auto islandRenderer = std::make_shared<RecordingRenderer>(DisplayMode::DynamicIsland);
    mgr.RegisterRenderer(notchRenderer);
    mgr.RegisterRenderer(islandRenderer);

    AURA_REQUIRE(islandRenderer->active);
    AURA_REQUIRE(!notchRenderer->active);
    AURA_REQUIRE_NEAR(islandRenderer->lastFrame.targetGeometry.surfaceInCanvasDip.y, 16.0, 0.01);

    // Publish active media session, then hot-switch to Notch Mode without restart
    orchestrator->PublishActivity({
        .providerId = "windows.media.gsmtc",
        .deduplicationKey = "media.active",
        .category = ActivityCategory::Persistent,
        .priority = ActivityPriority::PersistentActivity,
        .payload = MediaPayload{.title = "Starlight", .status = PlaybackStatus::Playing}});

    mgr.SetMode(DisplayMode::Notch);
    AURA_REQUIRE(!islandRenderer->active);
    AURA_REQUIRE(islandRenderer->deactivations == 1);
    AURA_REQUIRE(notchRenderer->active);
    AURA_REQUIRE(notchRenderer->activations == 1);
    // Notch top Y is strictly 0, and active media session carried across seamlessly!
    AURA_REQUIRE_NEAR(notchRenderer->lastFrame.targetGeometry.surfaceInCanvasDip.y, 0.0, 0.01);
    AURA_REQUIRE(notchRenderer->lastFrame.activities.primaryActivity.has_value());

    // Switch back to Dynamic Island -> custom island width 140 & topOffset 16 were NEVER overwritten!
    mgr.SetMode(DisplayMode::DynamicIsland);
    const auto savedCfg = mgr.CurrentConfiguration();
    AURA_REQUIRE_NEAR(savedCfg.island.idleWidthDip, 140.0, 0.01);
    AURA_REQUIRE_NEAR(savedCfg.island.topOffsetDip, 16.0, 0.01);
    AURA_REQUIRE_NEAR(savedCfg.notch.compactWidthDip, 224.0, 0.01);
}

AURA_TEST(DisplayModeManager_HoverClickExpandAndClickOutsideDismiss) {
    auto orchestrator = std::make_shared<ActivityOrchestrator>();
    auto themeEngine = std::make_shared<ThemeEngine>();
    DisplayModeManager mgr(orchestrator, themeEngine);

    const SteadyTimePoint t0{};
    AURA_REQUIRE(mgr.CurrentFrame().visualState == IslandVisualState::Idle);

    // Hover for 250ms (> 220ms default delay) -> expands preview
    mgr.OnPointerEntered(t0);
    mgr.StepAnimation(0.016f, t0 + 100ms);
    AURA_REQUIRE(mgr.CurrentFrame().visualState == IslandVisualState::Idle);
    mgr.StepAnimation(0.016f, t0 + 250ms);
    AURA_REQUIRE(mgr.CurrentFrame().visualState == IslandVisualState::Expanded);

    // Primary click -> promotes to full Interactive controls
    mgr.OnPrimaryClick(t0 + 300ms);
    AURA_REQUIRE(mgr.CurrentFrame().visualState == IslandVisualState::Interactive);

    // Click outside -> cleanly dismisses back to Idle
    mgr.OnOutsideClick(t0 + 600ms);
    AURA_REQUIRE(mgr.CurrentFrame().visualState == IslandVisualState::Idle);
}

AURA_TEST(SpringPhysics_InterruptedAnimationContinuityAndReducedMotion) {
    AuraConfig cfg{};
    MonitorDescriptor mon{.monitorId = "D1", .isPrimary = true, .bounds = {0, 0, 1920, 1080}, .workArea = {0, 0, 1920, 1040}};
    const auto idleTarget = ViewportGeometryCalculator::ComputeTarget(mon, cfg, IslandVisualState::Idle);
    const auto interactiveTarget = ViewportGeometryCalculator::ComputeTarget(mon, cfg, IslandVisualState::Interactive);

    MorphSurfaceAnimator anim;
    anim.SnapToTarget(idleTarget);
    AURA_REQUIRE(anim.IsSettled());

    // Begin expansion toward 416x172
    anim.Retarget(interactiveTarget);
    const SpringParameters spring{.responseSeconds = 0.30f, .dampingRatio = 0.82f};
    AnimatedSurfaceFrame midFrame{};
    for (int i = 0; i < 8; ++i) {
        midFrame = anim.Step(0.016f, spring, false);
    }
    AURA_REQUIRE(midFrame.surfaceInCanvasDip.width > idleTarget.surfaceInCanvasDip.width + 20.0f);
    AURA_REQUIRE(midFrame.surfaceInCanvasDip.width < interactiveTarget.surfaceInCanvasDip.width);

    // Interrupt mid-flight back to Idle -> must NOT snap/teleport on first frame after retarget!
    const float widthAtInterrupt = midFrame.surfaceInCanvasDip.width;
    anim.Retarget(idleTarget);
    const auto nextFrame = anim.Step(0.008f, spring, false);
    AURA_REQUIRE(std::abs(nextFrame.surfaceInCanvasDip.width - widthAtInterrupt) < 45.0f);

    // Converges cleanly to exact Idle target within 1.2s with zero oscillation drift
    for (int i = 0; i < 90; ++i) {
        (void)anim.Step(0.016f, spring, false);
    }
    AURA_REQUIRE(anim.IsSettled());
    AURA_REQUIRE_NEAR(anim.CurrentFrame().surfaceInCanvasDip.width, idleTarget.surfaceInCanvasDip.width, 0.01);

    // Reduced motion snaps in a single step
    anim.Retarget(interactiveTarget);
    const auto rmFrame = anim.Step(0.016f, spring, /*reducedMotion=*/true);
    AURA_REQUIRE(rmFrame.settled);
    AURA_REQUIRE_NEAR(rmFrame.surfaceInCanvasDip.width, interactiveTarget.surfaceInCanvasDip.width, 0.01);
}

AURA_TEST(ThemeEngine_FourDistinctThemesOverridesAndGlassFallback) {
    ThemeEngine engine;
    const auto themes = engine.ListThemes();
    AURA_REQUIRE(themes.size() == 4);

    // Glass fallback when backdrop blur is unsupported increases opacity for legibility
    ThemeSettings glassSettings{.activeThemeId = "glass"};
    const auto withBlur = engine.Resolve(glassSettings, /*backdropBlurSupported=*/true);
    const auto withoutBlur = engine.Resolve(glassSettings, /*backdropBlurSupported=*/false);
    AURA_REQUIRE(withBlur.backdropBlurIntensity > 0.7f);
    AURA_REQUIRE_NEAR(withoutBlur.backdropBlurIntensity, 0.0, 0.001);
    AURA_REQUIRE(withoutBlur.surfaceOpacity >= 0.94f);

    // Bad user override (black text on dark obsidian background) is automatically corrected for WCAG AA readability!
    ThemeSettings badContrast{.activeThemeId = "obsidian"};
    badContrast.overrides.useCustomText = true;
    badContrast.overrides.customTextHex = "#FF050505";
    const auto safeResolved = engine.Resolve(badContrast, true);
    AURA_REQUIRE(RgbaColor::ContrastRatio(safeResolved.textPrimary, safeResolved.surfacePrimary) >= 4.5);
}

int main() {
    return aura::testing::RunAllTests("AURA UI State, DisplayMode, Spring & Theme Tests");
}
