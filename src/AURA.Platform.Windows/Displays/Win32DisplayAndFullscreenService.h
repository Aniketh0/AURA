#pragma once

#include "../../AURA.Core/Providers/ProviderContracts.h"

#include <mutex>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace aura::platform::windows {

class Win32DisplayAndFullscreenService final : public aura::core::IDisplayService {
public:
    Win32DisplayAndFullscreenService() = default;
    ~Win32DisplayAndFullscreenService() override;

    void RegisterAuraWindowHandle(void* hwnd) noexcept;

    [[nodiscard]] std::vector<aura::core::MonitorDescriptor> EnumerateMonitors() const override;
    [[nodiscard]] aura::core::ForegroundWindowObservation QueryForegroundObservation() const override;

    void StartMonitoring(
        TopologyChangedCallback onTopologyChanged,
        ForegroundChangedCallback onForegroundChanged) override;
    void StopMonitoring() noexcept override;

    // Triggered by OverlayWindowHost on WM_DISPLAYCHANGE / WM_DPICHANGED
    void NotifyDisplayTopologyChanged();

private:
#ifdef _WIN32
    static void CALLBACK WinEventProc(
        HWINEVENTHOOK hWinEventHook,
        DWORD event,
        HWND hwnd,
        LONG idObject,
        LONG idChild,
        DWORD idEventThread,
        DWORD dwmsEventTime) noexcept;

    HWINEVENTHOOK foregroundHook_{nullptr};
    HWINEVENTHOOK locationHook_{nullptr};
#endif

    mutable std::mutex mutex_;
    std::vector<void*> ownHwnds_{};
    TopologyChangedCallback topologyCb_{};
    ForegroundChangedCallback foregroundCb_{};
};

} // namespace aura::platform::windows
