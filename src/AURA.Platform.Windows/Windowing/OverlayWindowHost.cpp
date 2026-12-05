#include "OverlayWindowHost.h"
#include "../SystemEvents/OsCompatibilityProbe.h"

#ifdef _WIN32
#include <commctrl.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <windows.system.h>
#include <DispatcherQueue.h>

#include <microsoft.ui.xaml.window.h>
#include <winrt/Microsoft.UI.Composition.h>
#include <winrt/Microsoft.UI.Interop.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>

#pragma comment(lib, "CoreMessaging.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "shell32.lib")

namespace aura::platform::windows {

namespace {

constexpr UINT_PTR kOverlaySubclassId = 0xA02A1001u;
constexpr int kEmergencyHotkeyId = 0x41555241; // 'AURA'
constexpr UINT kWmTrayCallback = WM_APP + 0x41;
constexpr UINT kTrayIconId = 1;

constexpr UINT kCmdModeIsland = 1001;
constexpr UINT kCmdModeNotch = 1002;
constexpr UINT kCmdOpenSettings = 1003;
constexpr UINT kCmdEmergencyExit = 1004;

// Global pointer guarded solely for optional WH_MOUSE_LL active ONLY while panel is expanded
std::mutex g_mouseHookMutex;
HHOOK g_scopedMouseHook = nullptr;
OverlayWindowHost* g_activeHookOwner = nullptr;

winrt::Windows::System::DispatcherQueueController EnsureSystemDispatcherQueue() {
    if (winrt::Windows::System::DispatcherQueue::GetForCurrentThread() != nullptr) {
        return nullptr;
    }
    DispatcherQueueOptions options{};
    options.dwSize = sizeof(DispatcherQueueOptions);
    options.threadType = DQTYPE_THREAD_CURRENT;
    options.apartmentType = DQTAT_COM_STA;

    ABI::Windows::System::IDispatcherQueueController* rawController = nullptr;
    winrt::check_hresult(::CreateDispatcherQueueController(options, &rawController));
    return winrt::Windows::System::DispatcherQueueController{
        rawController, winrt::take_ownership_from_abi};
}

} // namespace

OverlayWindowHost::~OverlayWindowHost() {
    Shutdown();
}

bool OverlayWindowHost::AttachToWinUiWindow(
    const winrt::Microsoft::UI::Xaml::Window& window,
    const aura::core::AuraConfig& initialConfig,
    OverlayHostCallbacks callbacks) {
    if (!window) return false;
    callbacks_ = std::move(callbacks);

    auto windowNative = window.as<::IWindowNative>();
    if (!windowNative || FAILED(windowNative->get_WindowHandle(&hwnd_)) || hwnd_ == nullptr) {
        return false;
    }

    systemDispatcherController_ = EnsureSystemDispatcherQueue();

    const auto windowId = winrt::Microsoft::UI::GetWindowIdFromWindow(hwnd_);
    appWindow_ = winrt::Microsoft::UI::Windowing::AppWindow::GetFromWindowId(windowId);
    if (appWindow_) {
        appWindow_.Title(L"AURA Interaction Layer");
        appWindow_.IsShownInSwitchers(false);
        if (auto presenter = appWindow_.Presenter().try_as<winrt::Microsoft::UI::Windowing::OverlappedPresenter>()) {
            presenter.IsResizable(false);
            presenter.IsMaximizable(false);
            presenter.IsMinimizable(false);
            presenter.SetBorderAndTitleBar(false, false);
            presenter.IsAlwaysOnTop(true);
        }
    }

    // Bind per-pixel transparent composition backdrop directly via ICompositionSupportsSystemBackdrop
    // so WinUI 3 XAML never paints an opaque Light/Dark window backplate.
    if (auto backdropTarget = window.try_as<winrt::Microsoft::UI::Composition::ICompositionSupportsSystemBackdrop>()) {
        backdropCompositor_ = winrt::Windows::UI::Composition::Compositor();
        transparentBackdropBrush_ = backdropCompositor_.CreateColorBrush(winrt::Windows::UI::Color{0, 0, 0, 0});
        backdropTarget.SystemBackdrop(transparentBackdropBrush_);
    }

    ApplyTransparentFramelessStyles();

    if (::SetWindowSubclass(hwnd_, &OverlayWindowHost::SubclassWndProc, kOverlaySubclassId, reinterpret_cast<DWORD_PTR>(this))) {
        subclassInstalled_ = true;
    }

    ConfigureEmergencyHotkey(initialConfig.general.emergencyExitShortcut);
    InstallTrayIcon();
    return true;
}

void OverlayWindowHost::ApplyTransparentFramelessStyles() {
    if (hwnd_ == nullptr) return;

    LONG_PTR style = ::GetWindowLongPtrW(hwnd_, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
    style |= WS_POPUP;
    ::SetWindowLongPtrW(hwnd_, GWL_STYLE, style);

    LONG_PTR exStyle = ::GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    exStyle |= (WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
    exStyle &= ~WS_EX_APPWINDOW;
    ::SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, exStyle);

    ::SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);

    // Enable per-pixel alpha compositing on DWM redirection surface (Win10 22H2 + Win11)
    HRGN emptyBlurRgn = ::CreateRectRgn(-2, -2, -1, -1);
    DWM_BLURBEHIND bb{};
    bb.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
    bb.fEnable = TRUE;
    bb.hRgnBlur = emptyBlurRgn;
    (void)::DwmEnableBlurBehindWindow(hwnd_, &bb);
    if (emptyBlurRgn != nullptr) {
        ::DeleteObject(emptyBlurRgn);
    }

    // Suppress Windows 11 outer HWND hairline border & frame rounding (safe no-op on Win10 19045)
    if (OsCompatibilityProbe::QueryOsVersion().IsWindows11OrGreater()) {
        constexpr DWORD kDwmwcpDoNotRound = 1; // DWMWCP_DONOTROUND
        constexpr DWORD kDwmwaWindowCornerPreference = 33;
        constexpr DWORD kDwmwaBorderColor = 34;
        constexpr COLORREF kDwmwaColorNone = 0xFFFFFFFEu;
        (void)::DwmSetWindowAttribute(
            hwnd_, kDwmwaWindowCornerPreference, &kDwmwcpDoNotRound, sizeof(kDwmwcpDoNotRound));
        (void)::DwmSetWindowAttribute(
            hwnd_, kDwmwaBorderColor, &kDwmwaColorNone, sizeof(kDwmwaColorNone));
    }

    ::SetWindowPos(
        hwnd_,
        HWND_TOPMOST,
        0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void OverlayWindowHost::UpdateGeometryAndScale(
    const aura::core::SurfaceGeometryTarget& geometry,
    float monitorScaleFactor) {
    bool moveCanvas = false;
    aura::core::PhysicalRect canvas{};
    {
        std::scoped_lock lock(geometryMutex_);
        liveGeometry_ = geometry;
        monitorScale_ = monitorScaleFactor;
        if (geometry.canvasPhysicalBounds != lastAppliedCanvas_ &&
            geometry.canvasPhysicalBounds.width > 0 &&
            geometry.canvasPhysicalBounds.height > 0) {
            lastAppliedCanvas_ = geometry.canvasPhysicalBounds;
            canvas = lastAppliedCanvas_;
            moveCanvas = true;
        }
    }

    if (moveCanvas && hwnd_ != nullptr) {
        ::SetWindowPos(
            hwnd_,
            HWND_TOPMOST,
            canvas.x,
            canvas.y,
            canvas.width,
            canvas.height,
            SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
}

bool OverlayWindowHost::ConfigureEmergencyHotkey(const aura::core::HotkeyBinding& binding) {
    if (hwnd_ == nullptr) return false;
    if (hotkeyRegistered_) {
        ::UnregisterHotKey(hwnd_, kEmergencyHotkeyId);
        hotkeyRegistered_ = false;
    }

    UINT mods = MOD_NOREPEAT;
    if (binding.ctrl) mods |= MOD_CONTROL;
    if (binding.alt) mods |= MOD_ALT;
    if (binding.shift) mods |= MOD_SHIFT;

    const UINT vk = (binding.virtualKey != 0) ? binding.virtualKey : VK_F12;
    hotkeyRegistered_ = (::RegisterHotKey(hwnd_, kEmergencyHotkeyId, mods, vk) != FALSE);
    return hotkeyRegistered_;
}

void OverlayWindowHost::SetOutsideClickWatchEnabled(bool enabled) noexcept {
    std::scoped_lock lock(g_mouseHookMutex);
    if (enabled && g_scopedMouseHook == nullptr) {
        g_activeHookOwner = this;
        g_scopedMouseHook = ::SetWindowsHookExW(
            WH_MOUSE_LL, &OverlayWindowHost::ScopedMouseHookProc, ::GetModuleHandleW(nullptr), 0);
    } else if (!enabled && g_scopedMouseHook != nullptr && g_activeHookOwner == this) {
        ::UnhookWindowsHookEx(g_scopedMouseHook);
        g_scopedMouseHook = nullptr;
        g_activeHookOwner = nullptr;
    }
}

void OverlayWindowHost::InstallTrayIcon() {
    if (hwnd_ == nullptr || trayInstalled_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = kWmTrayCallback;
    nid.hIcon = ::LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(nid.szTip, L"AURA — Windows Interaction Layer");
    trayInstalled_ = (::Shell_NotifyIconW(NIM_ADD, &nid) != FALSE);
}

void OverlayWindowHost::RemoveTrayIcon() noexcept {
    if (!trayInstalled_ || hwnd_ == nullptr) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = kTrayIconId;
    (void)::Shell_NotifyIconW(NIM_DELETE, &nid);
    trayInstalled_ = false;
}

void OverlayWindowHost::ShowTrayContextMenu() {
    if (hwnd_ == nullptr) return;
    HMENU menu = ::CreatePopupMenu();
    if (!menu) return;

    ::AppendMenuW(menu, MF_STRING, kCmdModeIsland, L"Dynamic Island Mode");
    ::AppendMenuW(menu, MF_STRING, kCmdModeNotch, L"Notch Mode");
    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING, kCmdOpenSettings, L"AURA Settings...");
    ::AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    ::AppendMenuW(menu, MF_STRING, kCmdEmergencyExit, L"Exit AURA");

    POINT pt{};
    ::GetCursorPos(&pt);
    ::SetForegroundWindow(hwnd_);
    const UINT cmd = ::TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd_, nullptr);
    ::DestroyMenu(menu);

    switch (cmd) {
        case kCmdModeIsland:
            if (callbacks_.onTrayModeSwitchRequested) {
                callbacks_.onTrayModeSwitchRequested(aura::core::DisplayMode::DynamicIsland);
            }
            break;
        case kCmdModeNotch:
            if (callbacks_.onTrayModeSwitchRequested) {
                callbacks_.onTrayModeSwitchRequested(aura::core::DisplayMode::Notch);
            }
            break;
        case kCmdOpenSettings:
            if (callbacks_.onTrayOpenSettingsRequested) {
                callbacks_.onTrayOpenSettingsRequested();
            }
            break;
        case kCmdEmergencyExit:
            if (callbacks_.onEmergencyExitRequested) {
                callbacks_.onEmergencyExitRequested();
            }
            break;
        default:
            break;
    }
}

void OverlayWindowHost::Shutdown() noexcept {
    SetOutsideClickWatchEnabled(false);
    RemoveTrayIcon();

    if (hotkeyRegistered_ && hwnd_ != nullptr) {
        ::UnregisterHotKey(hwnd_, kEmergencyHotkeyId);
        hotkeyRegistered_ = false;
    }
    if (subclassInstalled_ && hwnd_ != nullptr) {
        ::RemoveWindowSubclass(hwnd_, &OverlayWindowHost::SubclassWndProc, kOverlaySubclassId);
        subclassInstalled_ = false;
    }
    transparentBackdropBrush_ = nullptr;
    backdropCompositor_ = nullptr;
    appWindow_ = nullptr;
    hwnd_ = nullptr;
}

LRESULT CALLBACK OverlayWindowHost::SubclassWndProc(
    HWND hwnd,
    UINT msg,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR /*uIdSubclass*/,
    DWORD_PTR dwRefData) noexcept {
    auto* self = reinterpret_cast<OverlayWindowHost*>(dwRefData);
    if (self == nullptr) {
        return ::DefSubclassProc(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_ERASEBKGND:
            // Prevent GDI background brush from painting white/black flash over transparent DWM buffer
            return 1;

        case WM_MOUSEACTIVATE:
            // Preserve foreground focus on user's active IDE/browser/game when clicking AURA controls
            return MA_NOACTIVATE;

        case WM_NCHITTEST: {
            const std::int32_t screenX = GET_X_LPARAM(lParam);
            const std::int32_t screenY = GET_Y_LPARAM(lParam);
            aura::core::SurfaceGeometryTarget geo{};
            float scale = 1.0f;
            {
                std::scoped_lock lock(self->geometryMutex_);
                geo = self->liveGeometry_;
                scale = self->monitorScale_;
            }
            const auto zone = aura::core::HitTestGeometry::EvaluatePhysicalPoint(
                screenX, screenY, geo, scale);
            if (zone == aura::core::HitZone::TransparentPassThrough) {
                return HTTRANSPARENT;
            }
            if (zone == aura::core::HitZone::HoverTriggerStrip && self->callbacks_.onHoverStripTriggered) {
                self->callbacks_.onHoverStripTriggered();
            }
            return HTCLIENT;
        }

        case WM_HOTKEY:
            if (static_cast<int>(wParam) == kEmergencyHotkeyId && self->callbacks_.onEmergencyExitRequested) {
                self->callbacks_.onEmergencyExitRequested();
                return 0;
            }
            break;

        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            if (self->callbacks_.onDisplayOrDpiChanged) {
                self->callbacks_.onDisplayOrDpiChanged();
            }
            break;

        case kWmTrayCallback:
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
                self->ShowTrayContextMenu();
                return 0;
            }
            if (LOWORD(lParam) == WM_LBUTTONDBLCLK && self->callbacks_.onTrayOpenSettingsRequested) {
                self->callbacks_.onTrayOpenSettingsRequested();
                return 0;
            }
            break;

        default:
            break;
    }

    return ::DefSubclassProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK OverlayWindowHost::ScopedMouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) noexcept {
    if (nCode == HC_ACTION &&
        (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN)) {
        const auto* hs = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        OverlayWindowHost* owner = nullptr;
        {
            std::scoped_lock lock(g_mouseHookMutex);
            owner = g_activeHookOwner;
        }
        if (owner != nullptr && hs != nullptr) {
            aura::core::SurfaceGeometryTarget geo{};
            float scale = 1.0f;
            {
                std::scoped_lock lock(owner->geometryMutex_);
                geo = owner->liveGeometry_;
                scale = owner->monitorScale_;
            }
            const auto zone = aura::core::HitTestGeometry::EvaluatePhysicalPoint(
                hs->pt.x, hs->pt.y, geo, scale);
            if (zone == aura::core::HitZone::TransparentPassThrough &&
                owner->callbacks_.onOutsideClickDetected) {
                owner->callbacks_.onOutsideClickDetected();
            }
        }
    }
    return ::CallNextHookEx(nullptr, nCode, wParam, lParam);
}

} // namespace aura::platform::windows
#endif
