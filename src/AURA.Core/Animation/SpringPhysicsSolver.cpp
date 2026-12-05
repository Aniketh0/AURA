#include "SpringPhysicsSolver.h"

#include <algorithm>
#include <cmath>

namespace aura::core {

namespace {
constexpr float kTwoPi = 6.283185307179586f;
} // namespace

SpringParameters SpringParameters::FromEasingStyle(
    EasingStyle style,
    float baseResponseSeconds,
    float baseDampingRatio,
    float speedMultiplier) noexcept {
    const float speed = std::clamp(speedMultiplier, 0.25f, 3.0f);
    SpringParameters p{};
    switch (style) {
        case EasingStyle::SpringSnappy:
            p.responseSeconds = 0.21f / speed;
            p.dampingRatio = 0.88f;
            break;
        case EasingStyle::SpringBouncy:
            p.responseSeconds = 0.34f / speed;
            p.dampingRatio = 0.66f;
            break;
        case EasingStyle::SmoothCubic:
            p.responseSeconds = 0.26f / speed;
            p.dampingRatio = 1.0f; // Critically damped -> zero overshoot
            break;
        case EasingStyle::InstantReducedMotion:
            p.responseSeconds = 0.01f;
            p.dampingRatio = 1.0f;
            break;
        case EasingStyle::SpringNatural:
        default:
            p.responseSeconds = std::clamp(baseResponseSeconds, 0.08f, 1.2f) / speed;
            p.dampingRatio = std::clamp(baseDampingRatio, 0.35f, 1.25f);
            break;
    }
    return p;
}

ScalarSpringDamper::ScalarSpringDamper(float initialValue) noexcept
    : value_(initialValue), target_(initialValue), velocity_(0.0f) {}

void ScalarSpringDamper::SnapTo(float value) noexcept {
    value_ = value;
    target_ = value;
    velocity_ = 0.0f;
}

void ScalarSpringDamper::SetTarget(float target) noexcept {
    target_ = target;
}

bool ScalarSpringDamper::IsSettled(float positionEpsilon, float velocityEpsilon) const noexcept {
    return std::abs(target_ - value_) <= positionEpsilon &&
           std::abs(velocity_) <= velocityEpsilon;
}

float ScalarSpringDamper::Step(float dtSeconds, const SpringParameters& params, bool reducedMotion) noexcept {
    if (reducedMotion || dtSeconds <= 0.0f || params.responseSeconds <= 0.02f) {
        if (reducedMotion || params.responseSeconds <= 0.02f) {
            SnapTo(target_);
        }
        return value_;
    }

    // Clamp overly large frame hitch dt (e.g. debugger pause) and substep at <= 4ms for unconditional stability
    const float clampedDt = std::min(dtSeconds, 0.1f);
    const int substeps = std::max(1, static_cast<int>(std::ceil(clampedDt / 0.004f)));
    const float h = clampedDt / static_cast<float>(substeps);

    const float omega = kTwoPi / std::max(0.05f, params.responseSeconds);
    const float zeta = std::clamp(params.dampingRatio, 0.25f, 2.0f);
    const float stiffness = omega * omega;
    const float damping = 2.0f * zeta * omega;

    for (int i = 0; i < substeps; ++i) {
        // Implicitly damped semi-implicit Euler / symplectic step
        const float displacement = value_ - target_;
        const float accel = -stiffness * displacement - damping * velocity_;
        velocity_ = (velocity_ + accel * h) / (1.0f + damping * h * 0.15f);
        value_ += velocity_ * h;
    }

    if (IsSettled(0.05f, 0.25f)) {
        SnapTo(target_);
    }
    return value_;
}

void MorphSurfaceAnimator::SnapToTarget(const SurfaceGeometryTarget& target) noexcept {
    x_.SnapTo(target.surfaceInCanvasDip.x);
    y_.SnapTo(target.surfaceInCanvasDip.y);
    width_.SnapTo(target.surfaceInCanvasDip.width);
    height_.SnapTo(target.surfaceInCanvasDip.height);
    topRadius_.SnapTo(target.topCornerRadiusDip);
    bottomRadius_.SnapTo(target.bottomCornerRadiusDip);
    opacity_.SnapTo(target.opacity);
    scale_.SnapTo(target.scale);
    initialized_ = true;
}

void MorphSurfaceAnimator::Retarget(const SurfaceGeometryTarget& target) noexcept {
    if (!initialized_) {
        SnapToTarget(target);
        return;
    }
    x_.SetTarget(target.surfaceInCanvasDip.x);
    y_.SetTarget(target.surfaceInCanvasDip.y);
    width_.SetTarget(target.surfaceInCanvasDip.width);
    height_.SetTarget(target.surfaceInCanvasDip.height);
    topRadius_.SetTarget(target.topCornerRadiusDip);
    bottomRadius_.SetTarget(target.bottomCornerRadiusDip);
    opacity_.SetTarget(target.opacity);
    scale_.SetTarget(target.scale);
}

AnimatedSurfaceFrame MorphSurfaceAnimator::Step(
    float dtSeconds,
    const SpringParameters& geometrySpring,
    bool reducedMotion) noexcept {
    const SpringParameters opacitySpring{
        .responseSeconds = std::min(geometrySpring.responseSeconds, 0.18f),
        .dampingRatio = 1.0f}; // Never overshoot opacity past [0, 1]

    x_.Step(dtSeconds, geometrySpring, reducedMotion);
    y_.Step(dtSeconds, geometrySpring, reducedMotion);
    width_.Step(dtSeconds, geometrySpring, reducedMotion);
    height_.Step(dtSeconds, geometrySpring, reducedMotion);
    topRadius_.Step(dtSeconds, geometrySpring, reducedMotion);
    bottomRadius_.Step(dtSeconds, geometrySpring, reducedMotion);
    opacity_.Step(dtSeconds, opacitySpring, reducedMotion);
    scale_.Step(dtSeconds, geometrySpring, reducedMotion);

    return CurrentFrame();
}

bool MorphSurfaceAnimator::IsSettled() const noexcept {
    return x_.IsSettled(0.15f, 0.5f) &&
           y_.IsSettled(0.15f, 0.5f) &&
           width_.IsSettled(0.15f, 0.5f) &&
           height_.IsSettled(0.15f, 0.5f) &&
           topRadius_.IsSettled(0.15f, 0.5f) &&
           bottomRadius_.IsSettled(0.15f, 0.5f) &&
           opacity_.IsSettled(0.005f, 0.05f) &&
           scale_.IsSettled(0.005f, 0.05f);
}

AnimatedSurfaceFrame MorphSurfaceAnimator::CurrentFrame() const noexcept {
    return AnimatedSurfaceFrame{
        .surfaceInCanvasDip = {
            .x = x_.Value(),
            .y = y_.Value(),
            .width = std::max(0.0f, width_.Value()),
            .height = std::max(0.0f, height_.Value())},
        .topCornerRadiusDip = std::max(0.0f, topRadius_.Value()),
        .bottomCornerRadiusDip = std::max(0.0f, bottomRadius_.Value()),
        .opacity = std::clamp(opacity_.Value(), 0.0f, 1.0f),
        .scale = std::clamp(scale_.Value(), 0.5f, 1.5f),
        .settled = IsSettled()};
}

} // namespace aura::core
