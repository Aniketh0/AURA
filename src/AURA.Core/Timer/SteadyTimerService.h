#pragma once

#include "../Configuration/SettingsModels.h"
#include "../Providers/ProviderContracts.h"

#include <chrono>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace aura::core {

class SteadyTimerService final : public IActivityProvider {
public:
    using CompletionCallback = std::function<void(const std::string& timerId, const std::string& label)>;

    SteadyTimerService() = default;

    // IActivityProvider
    [[nodiscard]] std::string ProviderId() const noexcept override { return "aura.timer"; }
    [[nodiscard]] ProviderHealthSnapshot Health() const override;
    void Start(IActivitySink& sink) override;
    void Stop() noexcept override;
    bool HandleAction(const ActivityActionRequest& action) override;

    // Timer API (monotonic steady clock — never drifts on UI frame jitter)
    std::string StartTimer(
        std::chrono::milliseconds duration,
        std::string label = "Focus Timer",
        SteadyTimePoint now = SteadyClock::now());

    bool PauseTimer(const std::string& timerId, SteadyTimePoint now = SteadyClock::now());
    bool ResumeTimer(const std::string& timerId, SteadyTimePoint now = SteadyClock::now());
    bool AddDuration(
        const std::string& timerId,
        std::chrono::milliseconds delta,
        SteadyTimePoint now = SteadyClock::now());
    bool CancelTimer(const std::string& timerId);

    // Advances countdowns and fires completion notifications when remaining reaches 0.
    void Tick(SteadyTimePoint now = SteadyClock::now());

    [[nodiscard]] std::optional<TimerPayload> GetTimerSnapshot(
        const std::string& timerId,
        SteadyTimePoint now = SteadyClock::now()) const;
    [[nodiscard]] std::vector<TimerPayload> ListTimers(SteadyTimePoint now = SteadyClock::now()) const;

    // Persistence across restarts (uses wall-clock epoch delta only at save/restore boundary)
    [[nodiscard]] std::vector<PersistedTimerRecord> ExportState(
        std::int64_t currentWallEpochMs,
        SteadyTimePoint now = SteadyClock::now()) const;
    void RestoreState(
        const std::vector<PersistedTimerRecord>& records,
        std::int64_t currentWallEpochMs,
        SteadyTimePoint now = SteadyClock::now());

    void SetCompletionCallback(CompletionCallback callback);

private:
    struct InternalTimer {
        std::string id;
        std::string label;
        std::chrono::milliseconds totalDuration{0};
        std::chrono::milliseconds pausedRemaining{0};
        SteadyTimePoint targetEnd{};
        TimerRunState state{TimerRunState::Running};
        bool completionPublished{false};
    };

    [[nodiscard]] static std::chrono::milliseconds ComputeRemaining(
        const InternalTimer& timer,
        SteadyTimePoint now) noexcept;
    void PublishTimerUpdate(const InternalTimer& timer, SteadyTimePoint now, bool justCompleted);

    mutable std::mutex mutex_;
    IActivitySink* sink_{nullptr};
    std::uint64_t nextTimerSeq_{1};
    std::uint64_t eventsPublished_{0};
    std::vector<InternalTimer> timers_;
    CompletionCallback onCompleted_{};
};

} // namespace aura::core
