#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace aura::platform::windows {

struct OsVersionInfo {
    std::uint32_t major{10};
    std::uint32_t minor{0};
    std::uint32_t build{19045};

    [[nodiscard]] constexpr bool IsWindows10_22H2OrGreater() const noexcept {
        return major > 10 || (major == 10 && build >= 19045);
    }

    [[nodiscard]] constexpr bool IsWindows11OrGreater() const noexcept {
        return major > 10 || (major == 10 && build >= 22000);
    }
};

class OsCompatibilityProbe {
public:
    [[nodiscard]] static OsVersionInfo QueryOsVersion() noexcept;
    [[nodiscard]] static bool HasPackageIdentity() noexcept;
    [[nodiscard]] static std::string QueryPackageFamilyName();
    [[nodiscard]] static bool IsSystemReducedMotionEnabled() noexcept;
    [[nodiscard]] static bool IsHighContrastEnabled() noexcept;

    // Resolves %LOCALAPPDATA%\AURA\settings.json cleanly for both packaged and unpackaged runs.
    [[nodiscard]] static std::filesystem::path ResolveConfigDirectory();
};

} // namespace aura::platform::windows
