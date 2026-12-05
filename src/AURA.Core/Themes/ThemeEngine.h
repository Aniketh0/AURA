#pragma once

#include "../Configuration/SettingsModels.h"
#include "DesignTokens.h"

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace aura::core {

class IThemeEngine {
public:
    virtual ~IThemeEngine() = default;

    [[nodiscard]] virtual std::vector<DesignTokens> ListThemes() const = 0;
    [[nodiscard]] virtual std::optional<DesignTokens> FindTheme(const std::string& themeId) const = 0;
    virtual bool RegisterCustomTheme(DesignTokens tokens) = 0;

    // Resolves the effective DesignTokens by combining the selected theme preset,
    // user overrides, and OS capability flags (e.g., whether backdrop blur is supported).
    [[nodiscard]] virtual DesignTokens Resolve(
        const ThemeSettings& settings,
        bool backdropBlurSupported = true) const = 0;
};

class ThemeEngine final : public IThemeEngine {
public:
    ThemeEngine();

    [[nodiscard]] std::vector<DesignTokens> ListThemes() const override;
    [[nodiscard]] std::optional<DesignTokens> FindTheme(const std::string& themeId) const override;
    bool RegisterCustomTheme(DesignTokens tokens) override;

    [[nodiscard]] DesignTokens Resolve(
        const ThemeSettings& settings,
        bool backdropBlurSupported = true) const override;

    [[nodiscard]] static DesignTokens CreateObsidianPreset();
    [[nodiscard]] static DesignTokens CreateGlassPreset();
    [[nodiscard]] static DesignTokens CreateNeonPreset();
    [[nodiscard]] static DesignTokens CreateMinimalPreset();

    // Ensures textPrimary maintains >= 4.5:1 WCAG AA contrast against surfacePrimary.
    static void EnsureReadableContrast(DesignTokens& tokens) noexcept;

private:
    mutable std::mutex mutex_;
    std::vector<std::string> insertionOrder_;
    std::unordered_map<std::string, DesignTokens> registry_;
};

} // namespace aura::core
