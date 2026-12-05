#pragma once

#include "../../AURA.Core/Providers/ProviderContracts.h"

#include <mutex>
#include <unordered_set>

#ifdef _WIN32
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.Notifications.Management.h>
#endif

namespace aura::platform::windows {

class WindowsNotificationService final : public aura::core::INotificationService {
public:
    WindowsNotificationService() = default;
    ~WindowsNotificationService() override;

    [[nodiscard]] aura::core::NotificationAccessState QueryAccessState() const override;
    // MUST be called on the main UI thread so Windows can present its permission consent dialog.
    aura::core::NotificationAccessState RequestAccess() override;

    bool Start(
        NotificationArrivedCallback onArrived,
        NotificationRemovedCallback onRemoved) override;
    void Stop() noexcept override;
    [[nodiscard]] aura::core::ProviderHealthSnapshot Health() const override;

    bool DismissNotification(std::uint32_t windowsNotificationId) override;

private:
#ifdef _WIN32
    using Listener = winrt::Windows::UI::Notifications::Management::UserNotificationListener;

    winrt::fire_and_forget BaselineExistingNotificationsAsync();
    void OnNotificationChanged(
        const Listener& sender,
        const winrt::Windows::UI::Notifications::UserNotificationChangedEventArgs& args);

    Listener listener_{nullptr};
    winrt::event_token changedToken_{};
#endif

    mutable std::mutex mutex_;
    std::unordered_set<std::uint32_t> baselineIds_{};
    NotificationArrivedCallback arrivedCb_{};
    NotificationRemovedCallback removedCb_{};
    aura::core::ProviderHealthStatus status_{aura::core::ProviderHealthStatus::Stopped};
    std::string statusDetail_{"Stopped"};
    std::uint64_t errorCount_{0};
};

} // namespace aura::platform::windows
