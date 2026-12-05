#pragma once

#include "../Activities/ActivityModels.h"
#include "../Providers/ProviderContracts.h"

#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace aura::core {

struct OrchestratorSnapshot {
    std::optional<ActivityRecord> primaryActivity{};
    std::optional<ActivityRecord> secondaryActivity{}; // Background persistent activity (e.g., Media while Timer or Volume shows)
    std::vector<ActivityRecord> activePersistentPool{};
    std::size_t queuedTransientCount{0};
    std::uint64_t revision{0};
};

class IActivityOrchestrator : public IActivitySink {
public:
    using StateChangedCallback = std::function<void(const OrchestratorSnapshot& snapshot)>;

    ~IActivityOrchestrator() override = default;

    virtual void RegisterProvider(std::shared_ptr<IActivityProvider> provider) = 0;
    virtual void UnregisterAllProviders() noexcept = 0;

    virtual ActivityId UpsertActivity(const ActivityRequest& request, SteadyTimePoint now) = 0;
    virtual bool DismissActivity(ActivityId id, SteadyTimePoint now) = 0;
    virtual bool SetPinned(ActivityId id, bool pinned, SteadyTimePoint now) = 0;
    virtual void Tick(SteadyTimePoint now) = 0;

    virtual bool DispatchAction(const ActivityActionRequest& action) = 0;

    [[nodiscard]] virtual OrchestratorSnapshot Snapshot() const = 0;
    [[nodiscard]] virtual std::vector<ProviderHealthSnapshot> ProviderHealth() const = 0;
    virtual void Subscribe(StateChangedCallback callback) = 0;
};

class ActivityOrchestrator final : public IActivityOrchestrator {
public:
    static constexpr std::size_t kDefaultMaxQueueSize = 32;

    explicit ActivityOrchestrator(std::size_t maxQueueSize = kDefaultMaxQueueSize);
    ~ActivityOrchestrator() override;

    // IActivitySink (uses SteadyClock::now())
    ActivityId PublishActivity(const ActivityRequest& request) override;
    void WithdrawByKey(const std::string& providerId, const std::string& deduplicationKey) override;
    void WithdrawAllForProvider(const std::string& providerId) override;

    // Deterministic clock APIs for core engine & unit tests
    void RegisterProvider(std::shared_ptr<IActivityProvider> provider) override;
    void UnregisterAllProviders() noexcept override;

    ActivityId UpsertActivity(const ActivityRequest& request, SteadyTimePoint now) override;
    bool DismissActivity(ActivityId id, SteadyTimePoint now) override;
    bool SetPinned(ActivityId id, bool pinned, SteadyTimePoint now) override;
    void Tick(SteadyTimePoint now) override;

    bool DispatchAction(const ActivityActionRequest& action) override;

    [[nodiscard]] OrchestratorSnapshot Snapshot() const override;
    [[nodiscard]] std::vector<ProviderHealthSnapshot> ProviderHealth() const override;
    void Subscribe(StateChangedCallback callback) override;

private:
    void SweepExpiredLocked(SteadyTimePoint now);
    void RecomputeScheduleLocked();
    OrchestratorSnapshot BuildSnapshotLocked() const;
    void NotifySubscribers(const OrchestratorSnapshot& snapshot);

    static bool HasHigherPresentationRank(const ActivityRecord& a, const ActivityRecord& b) noexcept;

    const std::size_t maxQueueSize_;
    mutable std::mutex mutex_;
    ActivityId nextId_{1};
    std::uint64_t revision_{0};

    std::vector<ActivityRecord> records_;
    std::optional<ActivityId> primaryId_{};
    std::optional<ActivityId> secondaryId_{};

    std::unordered_map<std::string, std::shared_ptr<IActivityProvider>> providers_;
    std::vector<StateChangedCallback> subscribers_;
};

} // namespace aura::core
