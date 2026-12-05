#include "WindowsNotificationService.h"
#include "../SystemEvents/OsCompatibilityProbe.h"

#ifdef _WIN32
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.Foundation.Collections.h>

namespace aura::platform::windows {

namespace {
aura::core::NotificationAccessState MapAccessStatus(
    winrt::Windows::UI::Notifications::Management::UserNotificationListenerAccessStatus st) noexcept {
    using S = winrt::Windows::UI::Notifications::Management::UserNotificationListenerAccessStatus;
    switch (st) {
        case S::Allowed: return aura::core::NotificationAccessState::Allowed;
        case S::Denied: return aura::core::NotificationAccessState::Denied;
        case S::Unspecified:
        default: return aura::core::NotificationAccessState::Unspecified;
    }
}
} // namespace

WindowsNotificationService::~WindowsNotificationService() {
    Stop();
}

aura::core::NotificationAccessState WindowsNotificationService::QueryAccessState() const {
    // Verified Microsoft requirement: UserNotificationListener strictly requires MSIX package identity.
    // An unpackaged process calling GetNotificationsAsync receives empty results silently.
    if (!OsCompatibilityProbe::HasPackageIdentity()) {
        return aura::core::NotificationAccessState::UnpackagedUnavailable;
    }
    try {
        const auto current = Listener::Current();
        if (!current) return aura::core::NotificationAccessState::UnsupportedOs;
        return MapAccessStatus(current.GetAccessStatus());
    } catch (...) {
        return aura::core::NotificationAccessState::UnsupportedOs;
    }
}

aura::core::NotificationAccessState WindowsNotificationService::RequestAccess() {
    if (!OsCompatibilityProbe::HasPackageIdentity()) {
        return aura::core::NotificationAccessState::UnpackagedUnavailable;
    }
    try {
        const auto current = Listener::Current();
        if (!current) return aura::core::NotificationAccessState::UnsupportedOs;
        const auto res = current.RequestAccessAsync().get();
        return MapAccessStatus(res);
    } catch (...) {
        return aura::core::NotificationAccessState::UnsupportedOs;
    }
}

bool WindowsNotificationService::Start(
    NotificationArrivedCallback onArrived,
    NotificationRemovedCallback onRemoved) {
    const auto access = QueryAccessState();
    {
        std::scoped_lock lock(mutex_);
        if (access == aura::core::NotificationAccessState::UnpackagedUnavailable) {
            status_ = aura::core::ProviderHealthStatus::UnavailableUnpackaged;
            statusDetail_ = "Notification listener requires signed MSIX package identity";
            return false;
        }
        if (access == aura::core::NotificationAccessState::Denied) {
            status_ = aura::core::ProviderHealthStatus::PermissionDenied;
            statusDetail_ = "User denied notification access in Windows Privacy & Security -> Notifications";
            return false;
        }
        if (access != aura::core::NotificationAccessState::Allowed) {
            status_ = aura::core::ProviderHealthStatus::PermissionRequired;
            statusDetail_ = "User permission has not yet been granted";
            return false;
        }

        arrivedCb_ = std::move(onArrived);
        removedCb_ = std::move(onRemoved);
        listener_ = Listener::Current();
        changedToken_ = listener_.NotificationChanged({this, &WindowsNotificationService::OnNotificationChanged});
        status_ = aura::core::ProviderHealthStatus::Healthy;
        statusDetail_ = "Listening to Windows toast notification events";
    }

    BaselineExistingNotificationsAsync();
    return true;
}

winrt::fire_and_forget WindowsNotificationService::BaselineExistingNotificationsAsync() {
    try {
        Listener current{nullptr};
        {
            std::scoped_lock lock(mutex_);
            current = listener_;
        }
        if (!current) co_return;

        const auto existing = co_await current.GetNotificationsAsync(
            winrt::Windows::UI::Notifications::NotificationKinds::Toast);
        std::scoped_lock lock(mutex_);
        baselineIds_.clear();
        for (const auto& item : existing) {
            baselineIds_.insert(item.Id());
        }
    } catch (...) {
        std::scoped_lock lock(mutex_);
        ++errorCount_;
    }
}

void WindowsNotificationService::OnNotificationChanged(
    const Listener& sender,
    const winrt::Windows::UI::Notifications::UserNotificationChangedEventArgs& args) {
    using winrt::Windows::UI::Notifications::UserNotificationChangedKind;
    const std::uint32_t id = args.UserNotificationId();

    if (args.ChangeKind() == UserNotificationChangedKind::Removed) {
        NotificationRemovedCallback remCb;
        {
            std::scoped_lock lock(mutex_);
            baselineIds_.erase(id);
            remCb = removedCb_;
        }
        if (remCb) remCb(id);
        return;
    }

    NotificationArrivedCallback arrCb;
    {
        std::scoped_lock lock(mutex_);
        if (baselineIds_.contains(id)) return;
        baselineIds_.insert(id);
        arrCb = arrivedCb_;
    }
    if (!arrCb) return;

    // Isolate individual toast parsing inside try/catch per official Microsoft guidance
    try {
        const auto userNotif = sender.GetNotification(id);
        if (!userNotif) return;

        aura::core::NotificationPayload payload{};
        payload.windowsNotificationId = id;

        if (const auto appInfo = userNotif.AppInfo()) {
            payload.appUserModelId = winrt::to_string(appInfo.AppUserModelId());
            if (const auto dispInfo = appInfo.DisplayInfo()) {
                payload.appDisplayName = winrt::to_string(dispInfo.DisplayName());
            }
        }
        if (payload.appDisplayName.empty()) {
            payload.appDisplayName = "System Notification";
        }

        const auto visual = userNotif.Notification().Visual();
        if (visual) {
            const auto binding = visual.GetBinding(
                winrt::Windows::UI::Notifications::KnownNotificationBindings::ToastGeneric());
            if (binding) {
                const auto textElements = binding.GetTextElements();
                if (textElements.Size() >= 1) {
                    payload.title = winrt::to_string(textElements.GetAt(0).Text());
                }
                if (textElements.Size() >= 2) {
                    payload.bodyPreview = winrt::to_string(textElements.GetAt(1).Text());
                }
            }
        }

        arrCb(payload);
    } catch (...) {
        std::scoped_lock lock(mutex_);
        ++errorCount_;
    }
}

void WindowsNotificationService::Stop() noexcept {
    std::scoped_lock lock(mutex_);
    arrivedCb_ = nullptr;
    removedCb_ = nullptr;
    if (listener_) {
        try {
            if (changedToken_.value != 0) {
                listener_.NotificationChanged(changedToken_);
            }
        } catch (...) {
        }
        changedToken_ = {};
        listener_ = nullptr;
    }
    baselineIds_.clear();
    status_ = aura::core::ProviderHealthStatus::Stopped;
    statusDetail_ = "Stopped";
}

aura::core::ProviderHealthSnapshot WindowsNotificationService::Health() const {
    std::scoped_lock lock(mutex_);
    return {"windows.notifications.listener", status_, statusDetail_, 0, errorCount_};
}

bool WindowsNotificationService::DismissNotification(std::uint32_t windowsNotificationId) {
    std::scoped_lock lock(mutex_);
    if (!listener_) return false;
    try {
        listener_.RemoveNotification(windowsNotificationId);
        baselineIds_.erase(windowsNotificationId);
        return true;
    } catch (...) {
        ++errorCount_;
        return false;
    }
}

} // namespace aura::platform::windows
#endif
