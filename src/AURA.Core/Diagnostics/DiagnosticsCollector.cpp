#include "DiagnosticsCollector.h"

#include <chrono>
#include <sstream>

namespace aura::core {

namespace {
const char* SeverityName(LogSeverity s) noexcept {
    switch (s) {
        case LogSeverity::Debug: return "DEBUG";
        case LogSeverity::Info: return "INFO";
        case LogSeverity::Warning: return "WARN";
        case LogSeverity::Error: return "ERROR";
    }
    return "INFO";
}
} // namespace

void DiagnosticsCollector::UpdateResourceSample(const ProcessResourceSample& sample) noexcept {
    std::scoped_lock lock(mutex_);
    latestResources_ = sample;
}

void DiagnosticsCollector::Log(
    LogSeverity severity,
    std::string component,
    std::string sanitizedMessage) {
    const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();

    std::scoped_lock lock(mutex_);
    if (logRing_.size() >= kMaxRingLogEntries) {
        logRing_.pop_front();
    }
    logRing_.push_back(DiagnosticLogEntry{
        .epochMs = nowMs,
        .severity = severity,
        .component = std::move(component),
        .message = std::move(sanitizedMessage)});
}

DiagnosticsReport DiagnosticsCollector::BuildReport(
    DisplayMode activeMode,
    IslandVisualState visualState,
    bool animationsSettled,
    std::size_t persistentCount,
    std::size_t queuedCount,
    std::uint64_t revision,
    std::vector<ProviderHealthSnapshot> providerHealth) const {
    std::scoped_lock lock(mutex_);
    return DiagnosticsReport{
        .resources = latestResources_,
        .activeMode = activeMode,
        .visualState = visualState,
        .animationsSettled = animationsSettled,
        .activePersistentActivities = persistentCount,
        .queuedTransientActivities = queuedCount,
        .orchestratorRevision = revision,
        .providers = std::move(providerHealth),
        .recentLogs = {logRing_.begin(), logRing_.end()}};
}

std::string DiagnosticsCollector::FormatPlainTextSummary(const DiagnosticsReport& report) const {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(2);
    out << "AURA Diagnostics Summary (Privacy-Safe)\n";
    out << "=======================================\n";
    out << "Display Mode       : " << ToString(report.activeMode) << "\n";
    out << "Visual State       : " << ToString(report.visualState) << "\n";
    out << "Renderer Settled   : " << (report.animationsSettled ? "yes (0 animation wakeups)" : "animating") << "\n";
    out << "CPU Usage          : " << report.resources.cpuUsagePercent << " %\n";
    out << "Working Set        : " << report.resources.workingSetMegabytes << " MB\n";
    out << "Persistent Pool    : " << report.activePersistentActivities << "\n";
    out << "Queued Transients  : " << report.queuedTransientActivities << "\n";
    out << "Orchestrator Rev   : " << report.orchestratorRevision << "\n\n";
    out << "Providers:\n";
    for (const auto& p : report.providers) {
        out << "  - " << p.providerId << ": " << ToString(p.status)
            << " (events=" << p.eventsPublished << ", errors=" << p.errorCount << ") — "
            << p.statusDetail << "\n";
    }
    out << "\nRecent Operational Log (" << report.recentLogs.size() << " entries):\n";
    for (const auto& entry : report.recentLogs) {
        out << "  [" << entry.epochMs << "] [" << SeverityName(entry.severity) << "] "
            << entry.component << ": " << entry.message << "\n";
    }
    return out.str();
}

} // namespace aura::core
