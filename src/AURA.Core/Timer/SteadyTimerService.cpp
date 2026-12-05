#include "SteadyTimerService.h"

#include <algorithm>

namespace aura::core {

ProviderHealthSnapshot SteadyTimerService::Health() const {
    std::scoped_lock lock(mutex_);
    return ProviderHealthSnapshot{
        .providerId = ProviderId(),
        .status = (sink_ != nullptr) ? ProviderHealthStatus::Healthy : ProviderHealthStatus::Stopped,
        .statusDetail = "Monotonic steady_clock countdown engine active",
        .eventsPublished = eventsPublished_,
        .errorCount = 0};
}

void SteadyTimerService::Start(IActivitySink& sink) {
    std::vector<InternalTimer> snapshot;
    const auto now = SteadyClock::now();
    {
        std::scoped_lock lock(mutex_);
        sink_ = &sink;
        snapshot = timers_;
    }
    for (const auto& t : snapshot) {
        PublishTimerUpdate(t, now, false);
    }
}

void SteadyTimerService::Stop() noexcept {
    IActivitySink* oldSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        oldSink = sink_;
        sink_ = nullptr;
    }
    if (oldSink != nullptr) {
        oldSink->WithdrawAllForProvider(ProviderId());
    }
}

std::chrono::milliseconds SteadyTimerService::ComputeRemaining(
    const InternalTimer& timer,
    SteadyTimePoint now) noexcept {
    if (timer.state == TimerRunState::Completed) {
        return std::chrono::milliseconds{0};
    }
    if (timer.state == TimerRunState::Paused) {
        return std::max(std::chrono::milliseconds{0}, timer.pausedRemaining);
    }
    if (now >= timer.targetEnd) {
        return std::chrono::milliseconds{0};
    }
    return std::chrono::duration_cast<std::chrono::milliseconds>(timer.targetEnd - now);
}

std::string SteadyTimerService::StartTimer(
    std::chrono::milliseconds duration,
    std::string label,
    SteadyTimePoint now) {
    const auto safeDuration = std::max(std::chrono::milliseconds{1000}, duration);
    InternalTimer created{};
    {
        std::scoped_lock lock(mutex_);
        created.id = "timer-" + std::to_string(nextTimerSeq_++);
        created.label = label.empty() ? "Timer" : std::move(label);
        created.totalDuration = safeDuration;
        created.pausedRemaining = safeDuration;
        created.targetEnd = now + safeDuration;
        created.state = TimerRunState::Running;
        timers_.push_back(created);
    }
    PublishTimerUpdate(created, now, false);
    return created.id;
}

bool SteadyTimerService::PauseTimer(const std::string& timerId, SteadyTimePoint now) {
    std::optional<InternalTimer> updated;
    {
        std::scoped_lock lock(mutex_);
        for (auto& t : timers_) {
            if (t.id == timerId && t.state == TimerRunState::Running) {
                t.pausedRemaining = ComputeRemaining(t, now);
                t.state = TimerRunState::Paused;
                updated = t;
                break;
            }
        }
    }
    if (!updated) return false;
    PublishTimerUpdate(*updated, now, false);
    return true;
}

bool SteadyTimerService::ResumeTimer(const std::string& timerId, SteadyTimePoint now) {
    std::optional<InternalTimer> updated;
    {
        std::scoped_lock lock(mutex_);
        for (auto& t : timers_) {
            if (t.id == timerId && t.state == TimerRunState::Paused && t.pausedRemaining.count() > 0) {
                t.targetEnd = now + t.pausedRemaining;
                t.state = TimerRunState::Running;
                updated = t;
                break;
            }
        }
    }
    if (!updated) return false;
    PublishTimerUpdate(*updated, now, false);
    return true;
}

bool SteadyTimerService::AddDuration(
    const std::string& timerId,
    std::chrono::milliseconds delta,
    SteadyTimePoint now) {
    if (delta.count() <= 0) return false;
    std::optional<InternalTimer> updated;
    {
        std::scoped_lock lock(mutex_);
        for (auto& t : timers_) {
            if (t.id == timerId && t.state != TimerRunState::Completed) {
                t.totalDuration += delta;
                if (t.state == TimerRunState::Running) {
                    t.targetEnd += delta;
                } else {
                    t.pausedRemaining += delta;
                }
                updated = t;
                break;
            }
        }
    }
    if (!updated) return false;
    PublishTimerUpdate(*updated, now, false);
    return true;
}

bool SteadyTimerService::CancelTimer(const std::string& timerId) {
    IActivitySink* activeSink = nullptr;
    bool found = false;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
        const auto before = timers_.size();
        std::erase_if(timers_, [&](const InternalTimer& t) { return t.id == timerId; });
        found = (timers_.size() != before);
    }
    if (found && activeSink != nullptr) {
        activeSink->WithdrawByKey(ProviderId(), timerId);
    }
    return found;
}

void SteadyTimerService::Tick(SteadyTimePoint now) {
    struct TickPublishItem {
        InternalTimer timer;
        bool justCompleted{false};
    };
    std::vector<TickPublishItem> items;
    CompletionCallback cbCopy{};

    {
        std::scoped_lock lock(mutex_);
        cbCopy = onCompleted_;
        for (auto& t : timers_) {
            if (t.state == TimerRunState::Running) {
                const auto rem = ComputeRemaining(t, now);
                if (rem.count() == 0) {
                    t.state = TimerRunState::Completed;
                    t.pausedRemaining = std::chrono::milliseconds{0};
                    t.completionPublished = true;
                    items.push_back({t, true});
                } else {
                    items.push_back({t, false});
                }
            }
        }
        std::erase_if(timers_, [](const InternalTimer& t) {
            return t.state == TimerRunState::Completed && t.completionPublished;
        });
    }

    for (const auto& item : items) {
        PublishTimerUpdate(item.timer, now, item.justCompleted);
        if (item.justCompleted && cbCopy) {
            cbCopy(item.timer.id, item.timer.label);
        }
    }
}

void SteadyTimerService::PublishTimerUpdate(
    const InternalTimer& timer,
    SteadyTimePoint now,
    bool justCompleted) {
    IActivitySink* activeSink = nullptr;
    {
        std::scoped_lock lock(mutex_);
        activeSink = sink_;
        if (activeSink != nullptr) {
            ++eventsPublished_;
        }
    }
    if (activeSink == nullptr) return;

    ActivityRequest req{};
    req.providerId = ProviderId();
    req.deduplicationKey = timer.id;
    if (justCompleted) {
        req.category = ActivityCategory::Transient;
        req.priority = ActivityPriority::CriticalSystem;
        req.ttl = std::chrono::milliseconds{6000};
    } else {
        req.category = ActivityCategory::Persistent;
        req.priority = ActivityPriority::PersistentActivity;
    }
    req.payload = TimerPayload{
        .timerId = timer.id,
        .label = timer.label,
        .remaining = ComputeRemaining(timer, now),
        .totalDuration = timer.totalDuration,
        .state = timer.state};

    activeSink->PublishActivity(req);
}

bool SteadyTimerService::HandleAction(const ActivityActionRequest& action) {
    const auto now = SteadyClock::now();
    std::string targetId = action.stringArgument;
    if (targetId.empty()) {
        std::scoped_lock lock(mutex_);
        if (!timers_.empty()) {
            targetId = timers_.front().id;
        }
    }
    if (targetId.empty()) return false;

    switch (action.kind) {
        case ActivityActionKind::TimerPause:
            return PauseTimer(targetId, now);
        case ActivityActionKind::TimerResume:
            return ResumeTimer(targetId, now);
        case ActivityActionKind::TimerCancel:
            return CancelTimer(targetId);
        case ActivityActionKind::TimerAddOneMinute:
            return AddDuration(targetId, std::chrono::minutes{1}, now);
        default:
            return false;
    }
}

std::optional<TimerPayload> SteadyTimerService::GetTimerSnapshot(
    const std::string& timerId,
    SteadyTimePoint now) const {
    std::scoped_lock lock(mutex_);
    for (const auto& t : timers_) {
        if (t.id == timerId) {
            return TimerPayload{
                .timerId = t.id,
                .label = t.label,
                .remaining = ComputeRemaining(t, now),
                .totalDuration = t.totalDuration,
                .state = t.state};
        }
    }
    return std::nullopt;
}

std::vector<TimerPayload> SteadyTimerService::ListTimers(SteadyTimePoint now) const {
    std::scoped_lock lock(mutex_);
    std::vector<TimerPayload> out;
    out.reserve(timers_.size());
    for (const auto& t : timers_) {
        out.push_back(TimerPayload{
            .timerId = t.id,
            .label = t.label,
            .remaining = ComputeRemaining(t, now),
            .totalDuration = t.totalDuration,
            .state = t.state});
    }
    return out;
}

std::vector<PersistedTimerRecord> SteadyTimerService::ExportState(
    std::int64_t currentWallEpochMs,
    SteadyTimePoint now) const {
    std::scoped_lock lock(mutex_);
    std::vector<PersistedTimerRecord> out;
    for (const auto& t : timers_) {
        if (t.state == TimerRunState::Completed) continue;
        out.push_back(PersistedTimerRecord{
            .timerId = t.id,
            .label = t.label,
            .totalDurationMs = t.totalDuration.count(),
            .remainingMsAtSave = ComputeRemaining(t, now).count(),
            .savedEpochMs = currentWallEpochMs,
            .wasRunning = (t.state == TimerRunState::Running)});
    }
    return out;
}

void SteadyTimerService::RestoreState(
    const std::vector<PersistedTimerRecord>& records,
    std::int64_t currentWallEpochMs,
    SteadyTimePoint now) {
    std::vector<std::pair<InternalTimer, bool>> toPublish;
    {
        std::scoped_lock lock(mutex_);
        timers_.clear();
        for (const auto& rec : records) {
            if (rec.totalDurationMs <= 0 || rec.remainingMsAtSave <= 0) continue;
            std::int64_t effectiveRemMs = rec.remainingMsAtSave;
            if (rec.wasRunning && currentWallEpochMs > rec.savedEpochMs) {
                effectiveRemMs -= (currentWallEpochMs - rec.savedEpochMs);
            }

            InternalTimer t{};
            t.id = rec.timerId.empty() ? ("timer-" + std::to_string(nextTimerSeq_++)) : rec.timerId;
            t.label = rec.label.empty() ? "Timer" : rec.label;
            t.totalDuration = std::chrono::milliseconds{rec.totalDurationMs};

            if (effectiveRemMs <= 0) {
                t.state = TimerRunState::Completed;
                t.pausedRemaining = std::chrono::milliseconds{0};
                t.completionPublished = true;
                toPublish.emplace_back(t, true);
            } else if (rec.wasRunning) {
                t.state = TimerRunState::Running;
                t.pausedRemaining = std::chrono::milliseconds{effectiveRemMs};
                t.targetEnd = now + std::chrono::milliseconds{effectiveRemMs};
                timers_.push_back(t);
                toPublish.emplace_back(t, false);
            } else {
                t.state = TimerRunState::Paused;
                t.pausedRemaining = std::chrono::milliseconds{effectiveRemMs};
                timers_.push_back(t);
                toPublish.emplace_back(t, false);
            }
        }
    }

    for (const auto& [timer, completed] : toPublish) {
        PublishTimerUpdate(timer, now, completed);
    }
}

void SteadyTimerService::SetCompletionCallback(CompletionCallback callback) {
    std::scoped_lock lock(mutex_);
    onCompleted_ = std::move(callback);
}

} // namespace aura::core
