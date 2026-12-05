#pragma once

#include "../../AURA.Core/Configuration/SettingsModels.h"
#include "../Json/JsonValue.h"

#include <filesystem>
#include <mutex>
#include <string>

namespace aura::persistence {

enum class LoadOutcome : std::uint8_t {
    LoadedClean = 0,
    CreatedDefaultNewFile = 1,
    MigratedAndClamped = 2,
    RecoveredFromCorruptFile = 3
};

struct SettingsLoadResult {
    aura::core::AuraConfig config{};
    LoadOutcome outcome{LoadOutcome::LoadedClean};
    std::string diagnosticNote{};
};

class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;

    virtual SettingsLoadResult Load() = 0;
    virtual bool Save(const aura::core::AuraConfig& config, std::string* errorOut = nullptr) = 0;
    [[nodiscard]] virtual std::filesystem::path FilePath() const = 0;
};

class JsonSettingsStore final : public ISettingsStore {
public:
    explicit JsonSettingsStore(std::filesystem::path settingsFilePath);

    SettingsLoadResult Load() override;
    bool Save(const aura::core::AuraConfig& config, std::string* errorOut = nullptr) override;
    [[nodiscard]] std::filesystem::path FilePath() const override { return filePath_; }

    [[nodiscard]] static JsonValue SerializeToJson(const aura::core::AuraConfig& config);
    [[nodiscard]] static aura::core::AuraConfig DeserializeFromJson(
        const JsonValue& root,
        bool* migratedOrClampedOut = nullptr);

private:
    std::filesystem::path filePath_;
    mutable std::mutex ioMutex_;
};

} // namespace aura::persistence
