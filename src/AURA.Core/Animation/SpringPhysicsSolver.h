#pragma once

#include "../Configuration/SettingsModels.h"
#include "../Display/DisplayModels.h"

namespace aura::core {

struct SpringParameters {
    float responseSeconds{0.30f}; // Natural period scale (smaller = faster)
    float dampingRatio{0.82f};    // < 1.0 underdamped, 1.0 critical, > 1.0 overdamped

    [[nodiscard]] static SpringParameters FromEasingStyle(
        EasingStyle style,
        float baseResponseSeconds = 0.30f,
        float baseDampingRatio = 0.82f,
        float speedMultiplier = 1.0f) noexcept;
};

class ScalarSpringDamper {
public:
    explicit ScalarSpringDamper(float initialValue = 0.0f) noexcept;

    void SnapTo(float value) noexcept;
    void SetTarget(float target) noexcept;

    // Advances simulation by dtSeconds while preserving current velocity on mid-flight retargets.
    float Step(float dtSeconds, const SpringParameters& params, bool reducedMotion = false) noexcept;

    [[nodiscard]] float Value() const noexcept { return value_; }
    [[nodiscard]] float Target() const noexcept { return target_; }
    [[nodiscard]] float Velocity() const noexcept { return velocity_; }
    [[nodiscard]] bool IsSettled(float positionEpsilon = 0.15f, float velocityEpsilon = 0.5f) const noexcept;

private:
    float value_{0.0f};
    float target_{0.0f};
    float velocity_{0.0f};
};

struct AnimatedSurfaceFrame {
    LogicalRect surfaceInCanvasDip{};
    float topCornerRadiusDip{0.0f};
    float bottomCornerRadiusDip{16.0f};
    float opacity{1.0f};
    float scale{1.0f};
    bool settled{true};
};

// Smoothly morphs Notch or Dynamic Island geometry across Idle/Compact/Expanded/Interactive
// and across runtime DisplayMode switches without sudden jumps or idle CPU spin.
class MorphSurfaceAnimator {
public:
    MorphSurfaceAnimator() = default;

    void SnapToTarget(const SurfaceGeometryTarget& target) noexcept;
    void Retarget(const SurfaceGeometryTarget& target) noexcept;

    [[nodiscard]] AnimatedSurfaceFrame Step(
        float dtSeconds,
        const SpringParameters& geometrySpring,
        bool reducedMotion = false) noexcept;

    [[nodiscard]] bool IsSettled() const noexcept;
    [[nodiscard]] AnimatedSurfaceFrame CurrentFrame() const noexcept;

private:
    bool initialized_{false};
    ScalarSpringDamper x_{0.0f};
    ScalarSpringDamper y_{0.0f};
    ScalarSpringDamper width_{124.0f};
    ScalarSpringDamper height_{34.0f};
    ScalarSpringDamper topRadius_{17.0f};
    ScalarSpringDamper bottomRadius_{17.0f};
    ScalarSpringDamper opacity_{1.0f};
    ScalarSpringDamper scale_{1.0f};
};

} // namespace aura::core
