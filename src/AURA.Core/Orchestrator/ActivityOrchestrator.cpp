#include "ActivityOrchestrator.h"

#include <algorithm>

namespace aura::core {

const char* ToString(ProviderHealthStatus status) noexcept {
    switch (status) {
        case ProviderHealthStatus::Healthy: return "Healthy";
        case ProviderHealthStatus::Degraded: return "Degraded";
        case ProviderHealthStatus::PermissionRequired: return "Permission Required";
        case ProviderHealthStatus::PermissionDenied: return "Permission Denied";
        case ProviderHealthStatus::UnavailableUnpackaged: return "Unavailable (Requires MSIX Package Identity)";
        case ProviderHealthStatus::UnsupportedByOs: return "Unsupported on This OS Build";
        case ProviderHealthStatus::DisabledByUser: return "Disabled in Settings";
        case ProviderHealthStatus::Stopped: return "Stopped";
    }
    return "Unknown";
}

ActivityOrchestrator::ActivityOrchestrator(std::size_t maxQueueSize)
    : maxQueueSize_(std::max<std::size_t>(4, maxQueueSize)) {}

ActivityOrchestrator::~ActivityOrchestrator() {
    UnregisterAllProviders();
}

void ActivityOrchestrator::RegisterProvider(std::shared_ptr<IActivityProvider> provider) {
    if (!provider) return;
    {
        std::scoped_lock lock(mutex_);
        providers_[provider->ProviderId()] = provider;
    }
    provider->Start(*this);
}

void ActivityOrchestrator::UnregisterAllProviders() noexcept {
    std::vector<std::shared_ptr<IActivityProvider>> copy;
    {
        std::scoped_lock lock(mutex_);
        copy.reserve(providers_.size());
        for (auto& [_, p] : providers_) {
            if (p) copy.push_back(p);
        }
        providers_.clear();
    }
    for (auto& p : copy) {
        p->Stop();
    }
}

ActivityId ActivityOrchestrator::PublishActivity(const ActivityRequest& request) {
    return UpsertActivity(request, SteadyClock::now());
}

void ActivityOrchestrator::WithdrawByKey(
    const std::string& providerId,
    const std::string& deduplicationKey) {
    OrchestratorSnapshot snap{};
    bool changed = false;
    {
        std::scoped_lock lock(mutex_);
        const auto before = records_.size();
        std::erase_if(records_, [&](const ActivityRecord& r) {
            return r.providerId == providerId && r.deduplicationKey == deduplicationKey;
        });
        if (records_.size() != before) {
            RecomputeScheduleLocked();
            ++revision_;
            snap = BuildSnapshotLocked();
            changed = true;
        }
    }
    if (changed) {
        NotifySubscribers(snap);
    }
}

void ActivityOrchestrator::WithdrawAllForProvider(const std::string& providerId) {
    OrchestratorSnapshot snap{};
    bool changed = false;
    {
        std::scoped_lock lock(mutex_);
        const auto before = records_.size();
        std::erase_if(records_, [&](const ActivityRecord& r) {
            return r.providerId == providerId;
        });
        if (records_.size() != before) {
            RecomputeScheduleLocked();
            ++revision_;
            snap = BuildSnapshotLocked();
            changed = true;
        }
    }
    if (changed) {
        NotifySubscribers(snap);
    }
}

bool ActivityOrchestrator::HasHigherPresentationRank(
    const ActivityRecord& a,
    const ActivityRecord& b) noexcept {
    // 1. Pinned activities stay on top unless preempted by CriticalSystem or DirectUserInteraction
    const bool aCrit = static_cast<std::uint16_t>(a.priority) >=
                       static_cast<std::uint16_t>(ActivityPriority::DirectUserInteraction);
    const bool bCrit = static_cast<std::uint16_t>(b.priority) >=
                       static_cast<std::uint16_t>(ActivityPriority::DirectUserInteraction);

    if (aCrit != bCrit) {
        return aCrit;
    }
    if (!aCrit && (a.category == ActivityCategory::Pinned) != (b.category == ActivityCategory::Pinned)) {
        return a.category == ActivityCategory::Pinned;
    }
    if (a.priority != b.priority) {
        return static_cast<std::uint16_t>(a.priority) > static_cast<std::uint16_t>(b.priority);
    }
    // Same priority: most recently updated wins for transients; older stable wins if identical timestamp
    if (a.updatedAt != b.updatedAt) {
        return a.updatedAt > b.updatedAt;
    }
    return a.id > b.id;
}

ActivityId ActivityOrchestrator::UpsertActivity(const ActivityRequest& request, SteadyTimePoint now) {
    OrchestratorSnapshot snap{};
    ActivityId assignedId = 0;

    {
        std::scoped_lock lock(mutex_);
        SweepExpiredLocked(now);

        std::optional<SteadyTimePoint> exp{};
        if (request.category == ActivityCategory::Transient) {
            const auto safeTtl = std::max(std::chrono::milliseconds(100), request.ttl);
            exp = now + safeTtl;
        }

        // Coalesce existing record matching providerId + non-empty deduplicationKey
        auto existingIt = records_.end();
        if (!request.deduplicationKey.empty()) {
            existingIt = std::find_if(records_.begin(), records_.end(), [&](const ActivityRecord& r) {
                return r.providerId == request.providerId &&
                       r.deduplicationKey == request.deduplicationKey;
            });
        }

        if (existingIt != records_.end()) {
            assignedId = existingIt->id;
            // Preserve user Pinned state unless upgraded explicitly
            if (existingIt->category != ActivityCategory::Pinned ||
                request.category == ActivityCategory::Transient) {
                existingIt->category = request.category;
            }
            existingIt->priority = request.priority;
            existingIt->updatedAt = now;
            existingIt->payload = request.payload;
            if (existingIt->category == ActivityCategory::Transient) {
                if (request.slidingExpiration || !existingIt->expiresAt.has_value()) {
                    existingIt->expiresAt = exp;
                }
            } else {
                existingIt->expiresAt.reset();
            }
        } else {
            // Enforce bounded capacity to prevent unbounded memory growth under notification storms
            if (records_.size() >= maxQueueSize_) {
                auto victimIt = std::min_element(
                    records_.begin(),
                    records_.end(),
                    [](const ActivityRecord& lhs, const ActivityRecord& rhs) {
                        // Prefer evicting lowest-rank item (never evict Pinned before Transient)
                        return HasHigherPresentationRank(rhs, lhs);
                    });
                if (victimIt != records_.end()) {
                    records_.erase(victimIt);
                }
            }

            assignedId = nextId_++;
            records_.push_back(ActivityRecord{
                .id = assignedId,
                .providerId = request.providerId,
                .deduplicationKey = request.deduplicationKey,
                .category = request.category,
                .priority = request.priority,
                .createdAt = now,
                .updatedAt = now,
                .expiresAt = exp,
                .payload = request.payload});
        }

        RecomputeScheduleLocked();
        ++revision_;
        snap = BuildSnapshotLocked();
    }

    NotifySubscribers(snap);
    return assignedId;
}

bool ActivityOrchestrator::DismissActivity(ActivityId id, SteadyTimePoint now) {
    OrchestratorSnapshot snap{};
    bool removed = false;
    {
        std::scoped_lock lock(mutex_);
        SweepExpiredLocked(now);
        const auto before = records_.size();
        std::erase_if(records_, [id](const ActivityRecord& r) { return r.id == id; });
        removed = (records_.size() != before);
        if (removed) {
            RecomputeScheduleLocked();
            ++revision_;
            snap = BuildSnapshotLocked();
        }
    }
    if (removed) {
        NotifySubscribers(snap);
    }
    return removed;
}

bool ActivityOrchestrator::SetPinned(ActivityId id, bool pinned, SteadyTimePoint now) {
    OrchestratorSnapshot snap{};
    bool found = false;
    {
        std::scoped_lock lock(mutex_);
        SweepExpiredLocked(now);
        for (auto& r : records_) {
            if (r.id == id) {
                r.category = pinned ? ActivityCategory::Pinned : ActivityCategory::Persistent;
                r.expiresAt.reset();
                r.updatedAt = now;
                found = true;
                break;
            }
        }
        if (found) {
            RecomputeScheduleLocked();
            ++revision_;
            snap = BuildSnapshotLocked();
        }
    }
    if (found) {
        NotifySubscribers(snap);
    }
    return found;
}

void ActivityOrchestrator::Tick(SteadyTimePoint now) {
    OrchestratorSnapshot snap{};
    bool changed = false;
    {
        std::scoped_lock lock(mutex_);
        const auto before = records_.size();
        const auto oldPrimary = primaryId_;
        const auto oldSecondary = secondaryId_;

        SweepExpiredLocked(now);
        RecomputeScheduleLocked();

        if (records_.size() != before || primaryId_ != oldPrimary || secondaryId_ != oldSecondary) {
            ++revision_;
            snap = BuildSnapshotLocked();
            changed = true;
        }
    }
    if (changed) {
        NotifySubscribers(snap);
    }
}

void ActivityOrchestrator::SweepExpiredLocked(SteadyTimePoint now) {
    std::erase_if(records_, [now](const ActivityRecord& r) {
        return r.category == ActivityCategory::Transient &&
               r.expiresAt.has_value() &&
               now >= *r.expiresAt;
    });
}

void ActivityOrchestrator::RecomputeScheduleLocked() {
    primaryId_.reset();
    secondaryId_.reset();
    if (records_.empty()) {
        return;
    }

    std::vector<const ActivityRecord*> sorted;
    sorted.reserve(records_.size());
    for (const auto& r : records_) {
        sorted.push_back(&r);
    }
    std::sort(sorted.begin(), sorted.end(), [](const ActivityRecord* a, const ActivityRecord* b) {
        return HasHigherPresentationRank(*a, *b);
    });

    primaryId_ = sorted[0]->id;

    // Secondary slot prefers an active Persistent/Pinned activity (e.g., Media icon badge while Volume shows)
    for (std::size_t i = 1; i < sorted.size(); ++i) {
        if (sorted[i]->category == ActivityCategory::Persistent ||
            sorted[i]->category == ActivityCategory::Pinned) {
            secondaryId_ = sorted[i]->id;
            break;
        }
    }
}

OrchestratorSnapshot ActivityOrchestrator::BuildSnapshotLocked() const {
    OrchestratorSnapshot out{};
    out.revision = revision_;

    for (const auto& r : records_) {
        if (primaryId_.has_value() && r.id == *primaryId_) {
            out.primaryActivity = r;
        } else if (secondaryId_.has_value() && r.id == *secondaryId_) {
            out.secondaryActivity = r;
        }

        if (r.category == ActivityCategory::Persistent || r.category == ActivityCategory::Pinned) {
            out.activePersistentPool.push_back(r);
        } else if (!primaryId_.has_value() || r.id != *primaryId_) {
            ++out.queuedTransientCount;
        }
    }
    return out;
}

bool ActivityOrchestrator::DispatchAction(const ActivityActionRequest& action) {
    std::shared_ptr<IActivityProvider> targetProvider;
    {
        std::scoped_lock lock(mutex_);
        std::string pid = action.providerId;
        if (pid.empty() && action.activityId != 0) {
            for (const auto& r : records_) {
                if (r.id == action.activityId) {
                    pid = r.providerId;
                    break;
                }
            }
        }
        if (auto it = providers_.find(pid); it != providers_.end()) {
            targetProvider = it->second;
        }
    }
    if (!targetProvider) {
        return false;
    }
    return targetProvider->HandleAction(action);
}

OrchestratorSnapshot ActivityOrchestrator::Snapshot() const {
    std::scoped_lock lock(mutex_);
    return BuildSnapshotLocked();
}

std::vector<ProviderHealthSnapshot> ActivityOrchestrator::ProviderHealth() const {
    std::vector<std::shared_ptr<IActivityProvider>> copy;
    {
        std::scoped_lock lock(mutex_);
        copy.reserve(providers_.size());
        for (const auto& [_, p] : providers_) {
            if (p) copy.push_back(p);
        }
    }
    std::vector<ProviderHealthSnapshot> health;
    health.reserve(copy.size());
    for (const auto& p : copy) {
        health.push_back(p->Health());
    }
    return health;
}

void ActivityOrchestrator::Subscribe(StateChangedCallback callback) {
    if (!callback) return;
    std::scoped_lock lock(mutex_);
    subscribers_.push_back(std::move(callback));
}

void ActivityOrchestrator::NotifySubscribers(const OrchestratorSnapshot& snapshot) {
    std::vector<StateChangedCallback> subsCopy;
    {
        std::scoped_lock lock(mutex_);
        subsCopy = subscribers_;
    }
    for (const auto& cb : subsCopy) {
        cb(snapshot);
    }
}

} // namespace aura::core
