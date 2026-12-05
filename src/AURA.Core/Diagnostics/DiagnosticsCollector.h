#pragma once

#include "../Configuration/SettingsModels.h"
#include "../Providers/ProviderContracts.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace aura::core {

enum class LogSeverity : std::uint8_t {
    Debug = 0,
    Info = 1,
    Warning = 2,
    Error = 3
};

struct DiagnosticLogEntry {
    std::int64_t epochMs{0};
    LogSeverity severity{LogSeverity::Info};
    std::string component{};
    std::string message{}; // Strictly sanitized operational diagnostic message (no PII)
};

struct ProcessResourceSample {
    double cpuUsagePercent{0.0};
    double workingSetMegabytes{0.0};
    double privateBytesMegabytes{0.0};
};

struct DiagnosticsReport {
    ProcessResourceSample resources{};
    DisplayMode activeMode{DisplayMode::DynamicIsland};
    IslandVisualState visualState{IslandVisualState::Idle};
    bool animationsSettled{true};
    std::size_t activePersistentActivities{0};
    std::size_t queuedTransientActivities{0};
    std::uint64_t orchestratorRevision{0};
    std::vector<ProviderHealthSnapshot> providers{};
    std::vector<DiagnosticLogEntry> recentLogs{};
};

class DiagnosticsCollector {
public:
    static constexpr std::size_t kMaxRingLogEntries = 200;

    void UpdateResourceSample(const ProcessResourceSample& sample) noexcept;
    void Log(LogSeverity severity, std::string component, std::string sanitizedMessage);

    [[nodiscard]] DiagnosticsReport BuildReport(
        DisplayMode activeMode,
        IslandVisualState visualState,
        bool animationsSettled,
        std::size_t persistentCount,
        std::size_t queuedCount,
        std::uint64_t revision,
        std::vector<ProviderHealthSnapshot> providerHealth) const;

    [[nodiscard]] std::string FormatPlainTextSummary(const DiagnosticsReport& report) const;

private:
    mutable std::mutex mutex_;
    ProcessResourceSample latestResources_{};
    std::deque<DiagnosticLogEntry> logRing_{};
};

} // namespace aura::core
