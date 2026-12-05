#pragma once

#include "../../AURA.Core/Themes/ThemeEngine.h"
#include "../Json/JsonValue.h"

#include <filesystem>
#include <optional>
#include <string>

namespace aura::persistence {

class ThemeJsonSerializer {
public:
    [[nodiscard]] static JsonValue Serialize(const aura::core::DesignTokens& tokens);
    [[nodiscard]] static std::optional<aura::core::DesignTokens> Deserialize(
        const JsonValue& root,
        std::string* errorOut = nullptr);

    [[nodiscard]] static std::optional<aura::core::DesignTokens> LoadFromFile(
        const std::filesystem::path& path,
        std::string* errorOut = nullptr);
    static bool SaveToFile(
        const aura::core::DesignTokens& tokens,
        const std::filesystem::path& path,
        std::string* errorOut = nullptr);
};

} // namespace aura::persistence
