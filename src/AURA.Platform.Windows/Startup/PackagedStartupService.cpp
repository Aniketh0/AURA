#include "PackagedStartupService.h"
#include "../SystemEvents/OsCompatibilityProbe.h"

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.h>

namespace aura::platform::windows {

namespace {
aura::core::StartupRegistrationState MapState(winrt::Windows::ApplicationModel::StartupTaskState st) noexcept {
    using winrt::Windows::ApplicationModel::StartupTaskState;
    switch (st) {
        case StartupTaskState::Enabled:
            return aura::core::StartupRegistrationState::Enabled;
        case StartupTaskState::DisabledByUser:
            return aura::core::StartupRegistrationState::DisabledByUserInTaskManager;
        case StartupTaskState::DisabledByPolicy:
            return aura::core::StartupRegistrationState::DisabledByPolicy;
        case StartupTaskState::EnabledByPolicy:
            return aura::core::StartupRegistrationState::EnabledByPolicy;
        case StartupTaskState::Disabled:
        default:
            return aura::core::StartupRegistrationState::Disabled;
    }
}
} // namespace

PackagedStartupService::PackagedStartupService(std::wstring startupTaskId)
    : taskId_(std::move(startupTaskId)) {}

aura::core::StartupRegistrationState PackagedStartupService::QueryState() const {
    if (!OsCompatibilityProbe::HasPackageIdentity()) {
        return aura::core::StartupRegistrationState::UnavailableUnpackaged;
    }
    try {
        const auto task = winrt::Windows::ApplicationModel::StartupTask::GetAsync(taskId_).get();
        return MapState(task.State());
    } catch (...) {
        return aura::core::StartupRegistrationState::UnavailableUnpackaged;
    }
}

aura::core::StartupRegistrationState PackagedStartupService::SetEnabled(bool enabled) {
    if (!OsCompatibilityProbe::HasPackageIdentity()) {
        return aura::core::StartupRegistrationState::UnavailableUnpackaged;
    }
    try {
        const auto task = winrt::Windows::ApplicationModel::StartupTask::GetAsync(taskId_).get();
        if (enabled) {
            const auto newState = task.RequestEnableAsync().get();
            return MapState(newState);
        }
        task.Disable();
        return MapState(task.State());
    } catch (...) {
        return aura::core::StartupRegistrationState::UnavailableUnpackaged;
    }
}

} // namespace aura::platform::windows
#endif
