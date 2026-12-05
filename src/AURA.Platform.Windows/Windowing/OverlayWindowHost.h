#pragma once

#include "../../AURA.Core/Configuration/SettingsModels.h"
#include "../../AURA.Core/Display/DisplayModels.h"

#include <cstdint>
#include <functional>
#include <mutex>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Composition.h>
#endif

namespace aura::platform::windows {

struct OverlayHostCallbacks {
    std::function<void()> onEmergencyExitRequested{};
    std::function<void()> onDisplayOrDpiChanged{};
    std::function<void()> onHoverStripTriggered{};
    std::function<void()> onOutsideClickDetected{};
    std::function<void(aura::core::DisplayMode)> onTrayModeSwitchRequested{};
    std::function<void()> onTrayOpenSettingsRequested{};
};

class OverlayWindowHost {
public:
    OverlayWindowHost() = default;
    ~OverlayWindowHost();

    OverlayWindowHost(const OverlayWindowHost&) = delete;
    OverlayWindowHost& operator=(const OverlayWindowHost&) = delete;

#ifdef _WIN32
    bool AttachToWinUiWindow(
        const winrt::Microsoft::UI::Xaml::Window& window,
        const aura::core::AuraConfig& initialConfig,
        OverlayHostCallbacks callbacks);

    [[nodiscard]] HWND NativeHandle() const noexcept { return hwnd_; }
#endif

    // Updates live geometry used by WM_NCHITTEST and repositions outer AppWindow canvas only when bounds change.
    void UpdateGeometryAndScale(
        const aura::core::SurfaceGeometryTarget& geometry,
        float monitorScaleFactor);

    // Registers or updates the emergency exit hotkey (default Ctrl + Alt + Shift + F12).
    bool ConfigureEmergencyHotkey(const aura::core::HotkeyBinding& binding);

    // Enables lightweight outside-click detection ONLY while Expanded/Interactive is open (zero hook when Idle).
    void SetOutsideClickWatchEnabled(bool enabled) noexcept;

    void Shutdown() noexcept;

private:
#ifdef _WIN32
    void ApplyTransparentFramelessStyles();
    void InstallTrayIcon();
    void RemoveTrayIcon() noexcept;
    void ShowTrayContextMenu();

    static LRESULT CALLBACK SubclassWndProc(
        HWND hwnd,
        UINT msg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR dwRefData) noexcept;

    static LRESULT CALLBACK ScopedMouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) noexcept;

    HWND hwnd_{nullptr};
    winrt::Microsoft::UI::Windowing::AppWindow appWindow_{nullptr};
    winrt::Windows::System::DispatcherQueueController systemDispatcherController_{nullptr};
    winrt::Windows::UI::Composition::Compositor backdropCompositor_{nullptr};
    winrt::Windows::UI::Composition::CompositionColorBrush transparentBackdropBrush_{nullptr};
    bool subclassInstalled_{false};
    bool hotkeyRegistered_{false};
    bool trayInstalled_{false};
#endif

    mutable std::mutex geometryMutex_;
    aura::core::SurfaceGeometryTarget liveGeometry_{};
    aura::core::PhysicalRect lastAppliedCanvas_{};
    float monitorScale_{1.0f};
    OverlayHostCallbacks callbacks_{};
};

} // namespace aura::platform::windows
